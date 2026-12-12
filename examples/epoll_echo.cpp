#include <sys/epoll.h>

#include <memory>
#include <print>
#include <unordered_map>
#include <utility>

#include "proxy/event_loop.hpp"
#include "proxy/handlers.hpp"
#include "proxy/socket.hpp"

int main() {
    // 1. The event loop.
    auto loop_result = proxy::EventLoop::create();
    if (!loop_result) {
        std::println(stderr, "event loop: {}", loop_result.error().message());
        return 1;
    }
    proxy::EventLoop& loop = **loop_result;

    // 2. The listening socket.
    auto listener = proxy::Socket::listen("", 9000);
    if (!listener) {
        std::println(stderr, "listen: {}", listener.error().message());
        return 1;
    }
    if (auto r = listener->set_nonblocking(); !r) {
        std::println(stderr, "set_nonblocking: {}", r.error().message());
        return 1;
    }

    // 3. main owns every client handler. unique_ptr keeps each one at a fixed
    //    address, since epoll holds a pointer to it.
    std::unordered_map<int, std::unique_ptr<proxy::ClientHandler>> clients;

    // Called by a ClientHandler when its client is done.
    auto on_close = [&clients](int fd) {
        std::println("client fd {} disconnected", fd);
        clients.erase(fd);  // destroys the handler → closes the socket → epoll stops watching it
    };

    // Called by the ListenerHandler for every accepted client.
    auto on_accept = [&loop, &clients, &on_close](proxy::Socket client) {
        if (!client.set_nonblocking()) {
            return;  // drop it: `client` closes the socket
        }
        auto handler = std::make_unique<proxy::ClientHandler>(std::move(client), loop, on_close);
        int fd = handler->fd();
        if (!loop.add(fd, EPOLLIN, handler.get())) {
            return;  // drop it: `handler` closes the socket
        }
        std::println("client connected, fd {}", fd);
        clients.emplace(fd, std::move(handler));
    };

    // 4. Register the listener with the loop.
    proxy::ListenerHandler acceptor{std::move(*listener), on_accept};
    if (auto r = loop.add(acceptor.fd(), EPOLLIN, &acceptor); !r) {
        std::println(stderr, "register listener: {}", r.error().message());
        return 1;
    }

    // 5. Run. From here on, everything happens inside the handlers.
    std::println("listening on port 9000, fd {}", acceptor.fd());
    if (auto r = loop.run(); !r) {
        std::println(stderr, "event loop: {}", r.error().message());
        return 1;
    }
}
