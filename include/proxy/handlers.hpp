#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>
#include "proxy/event_loop.hpp"
#include "proxy/file_descriptor.hpp"
#include "proxy/socket.hpp"

namespace proxy{



    class ListenerHandler : public proxy::EventHandler {
    public:
        using OnAccept = std::function<void(proxy::Socket)>;

        ListenerHandler(proxy::Socket listener, OnAccept on_accept);
        int fd() const;
        void on_event(std::uint32_t events) override;

    private:
        bool shed_one_client();

        proxy::Socket listener_;
        OnAccept on_accept_;
        proxy::FileDescriptor spare_;
    };

    class ClientHandler : public proxy::EventHandler {
    public:
        using OnClose = std::function<void(int fd)>;

        ClientHandler(proxy::Socket socket, proxy::EventLoop& loop, OnClose on_close);
        int fd() const;
        void on_event(std::uint32_t events) override;

    private:
        void handle_readable();
        void handle_writable();
        void close();

        proxy::Socket socket_;
        proxy::EventLoop& loop_;
        OnClose on_close_;
        std::vector<std::byte> pending_;
    };
}
