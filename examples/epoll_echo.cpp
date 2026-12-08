#include <sys/epoll.h>

#include <array>
#include <cerrno>
#include <cstddef>
#include <print>
#include <span>
#include <system_error>
#include <unordered_map>
#include <utility>

#include "proxy/file_descriptor.hpp"
#include "proxy/socket.hpp"

int main() {
    proxy::FileDescriptor epoll_fd{::epoll_create1(0)};
    if (!epoll_fd.valid()) {
        std::println(stderr, "epoll_create1: {}",
                     std::error_code{errno, std::system_category()}.message());
        return 1;
    }

    auto listener = proxy::Socket::listen("", 9000);
    if (!listener) {
        std::println(stderr, "listen: {}", listener.error().message());
        return 1;
    }
    if (auto r = listener->set_nonblocking(); !r) {
        std::println(stderr, "set_nonblocking: {}", r.error().message());
        return 1;
    }

    epoll_event listener_config{};
    listener_config.events = EPOLLIN;
    listener_config.data.fd = listener->fd();
    if (::epoll_ctl(epoll_fd.get(), EPOLL_CTL_ADD, listener->fd(), &listener_config) == -1) {
        std::println(stderr, "epoll_ctl: {}",
                     std::error_code{errno, std::system_category()}.message());
        return 1;
    }

    std::println("listening on port 9000, fd {}", listener->fd());

    std::array<epoll_event, 64> events{};
    std::unordered_map<int, proxy::Socket> clients;

    while (true) {
        int n = ::epoll_wait(epoll_fd.get(), events.data(), static_cast<int>(events.size()), -1);
        if (n == -1) {
            if (errno == EINTR) {
                continue;
            }
            std::println(stderr, "epoll_wait: {}",
                         std::error_code{errno, std::system_category()}.message());
            return 1;
        }

        for (int i = 0; i < n; i++) {
            int fd = events[i].data.fd;

            // accept every waiting client
            if (fd == listener->fd()) {
                while (true) {
                    auto client = listener->accept();
                    if (!client) {
                        if (client.error() != std::errc::resource_unavailable_try_again) {
                            std::println(stderr, "accept: {}", client.error().message());
                        }
                        break;  // backlog empty, or a real error: back to epoll_wait
                    }

                    auto r = client->set_nonblocking();
                    if (!r) {
                        continue;  // drop this client
                    }

                    int cfd = client->fd();  // read the fd BEFORE moving the Socket away teheh

                    epoll_event client_config{};
                    client_config.events = EPOLLIN;
                    client_config.data.fd = cfd;
                    if (::epoll_ctl(epoll_fd.get(), EPOLL_CTL_ADD, cfd, &client_config) == -1) {
                        continue;  // drop this client
                    }

                    clients.emplace(cfd, std::move(*client));  // the map owns it from now on so that socket does not go out of scope
                    std::println("client connected, fd {}", cfd);
                }
                continue;
            }

            // client
            auto it = clients.find(fd);
            if (it == clients.end()) {
                continue;
            }
            proxy::Socket& client = it->second;  // borrow it; the map still owns it

            std::array<std::byte, 1024> buffer{};
            bool close_client = false;
            while (true) {
                auto received = client.recv(buffer);
                if (!received) {
                    if (received.error() != std::errc::resource_unavailable_try_again) {
                        close_client = true;  // real error
                    }
                    break;  // EAGAIN: everything read for now
                }
                if (*received == 0) {
                    close_client = true;  // client sent FIN
                    break;
                }
                auto sent = client.send(std::span{buffer}.first(*received));
                if (!sent) {
                    close_client = true;
                    break;
                }
            }

            if (close_client) {
                std::println("client fd {} disconnected", fd);
                clients.erase(it);  // closes the fd, which also removes it from epoll
            }
        }
    }
}
