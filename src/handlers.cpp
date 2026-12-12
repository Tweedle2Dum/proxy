#include <array>
#include <cstddef>
#include <print>
#include <span>
#include <system_error>
#include <utility>
#include <cstdint>
#include <fcntl.h>
#include <sys/epoll.h>
#include "proxy/event_loop.hpp"
#include "proxy/file_descriptor.hpp"
#include "proxy/socket.hpp"
#include "proxy/handlers.hpp"

namespace proxy {

    namespace {
        bool would_block(const std::error_code& ec) {
            return ec == std::errc::resource_unavailable_try_again;
        }

        proxy::FileDescriptor open_spare(){
            return proxy::FileDescriptor{::open("/dev/null", O_RDONLY | O_CLOEXEC)};
        }

        bool out_of_fds(const std::error_code& ec) {
            return ec == std::errc::too_many_files_open                 // EMFILE: this process
                || ec == std::errc::too_many_files_open_in_system;      // ENFILE: the whole system
        }
    }

    ListenerHandler::ListenerHandler(proxy::Socket listener, OnAccept on_accept)
    : listener_{std::move(listener)}, on_accept_{std::move(on_accept)}, spare_{open_spare()} {}

    int ListenerHandler::fd() const { return listener_.fd(); }

    bool ListenerHandler::shed_one_client() {
        if (!spare_.valid()) {
            return false;
        }
        spare_.reset();
        {
            auto dropped = listener_.accept();
        }
        spare_ = open_spare();
        return true;
    }


    void ListenerHandler::on_event(std::uint32_t) {
        while (true) {
            auto client = listener_.accept();
            if (client) {
                on_accept_(std::move(*client));
                continue;
            }

            const auto& ec = client.error();
            if (would_block(ec)) {
                return;  // backlog empty: done
            }

            if (ec == std::errc::connection_aborted) {
                continue;  // that client already left; accept the next one
            }

            if (out_of_fds(ec)) {
                    if (!shed_one_client()) {
                    std::println(stderr, "accept: out of fds and no spare fd left");
                    return;
                }
                continue;  // keep draining: shed the next one too if needed
            }
            std::println(stderr, "accept: {}", ec.message());
            return;
        }
    }

    ClientHandler::ClientHandler(proxy::Socket socket, proxy::EventLoop& loop, OnClose on_close) : socket_(std::move(socket)), loop_(loop), on_close_(on_close){}

    int ClientHandler::fd() const {
        return socket_.fd();
    }


    void ClientHandler::on_event(std::uint32_t events) {
        if (events & (EPOLLERR | EPOLLHUP)) {
            close();
            return;
        }
        if (events & EPOLLOUT) {
            handle_writable();
        } else if (events & EPOLLIN) {
            handle_readable();
        }
    }

    void ClientHandler::handle_readable() {
        std::array<std::byte, 16 * 1024> buffer{};
        while (true) {
            auto received = socket_.recv(buffer);
            if (!received) {
                if (!would_block(received.error())) {
                    close();
                }
                return;
            }
            if (*received == 0) {
                close();
                return;
            }

            auto data = std::span<const std::byte>{buffer}.first(*received);
            auto sent = socket_.send(data);
            if (!sent && !would_block(sent.error())) {
                close();
                return;
            }

            std::size_t n = sent ? *sent : 0;
            if (n < data.size()) {
                auto rest = data.subspan(n);
                pending_.assign(rest.begin(), rest.end());
                if (!loop_.modify(fd(), EPOLLOUT, this)) {
                    close();
                }
                return;
            }
        }
    }

    void ClientHandler::handle_writable() {
        while (!pending_.empty()) {
            auto sent = socket_.send(pending_);
            if (!sent) {
                if (!would_block(sent.error())) {
                    close();
                }
                return;
            }
            pending_.erase(pending_.begin(), pending_.begin() + (*sent));
        }
        if (!loop_.modify(fd(), EPOLLIN, this)) {
            close();
        }
    }

    void ClientHandler::close() {
        auto callback = on_close_;
        int fd = socket_.fd();
        callback(fd);   // the owner destroys *this here: no member access after this line
    }


}
