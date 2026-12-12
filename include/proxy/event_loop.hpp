#pragma once

#include <cstdint>
#include <expected>
#include <memory>
#include <system_error>
#include "proxy/file_descriptor.hpp"

namespace proxy {

    class EventHandler{
          public:
           virtual ~EventHandler() = default;
           virtual void on_event(std::uint32_t events) = 0;
    };

    class EventLoop {
    public:
        [[nodiscard]]static std::expected<std::unique_ptr<EventLoop>, std::error_code> create();

        EventLoop(const EventLoop&) = delete;
        EventLoop& operator=(const EventLoop&) = delete;
        EventLoop(EventLoop&&) = delete;
        EventLoop& operator=(EventLoop&&) = delete;

        [[nodiscard]] std::expected<void, std::error_code> add(int fd, std::uint32_t events, EventHandler* handler);
        [[nodiscard]] std::expected<void, std::error_code> modify(int fd, std::uint32_t events, EventHandler* handler);
        [[nodiscard]] std::expected<void, std::error_code> remove(int fd);

        [[nodiscard]] std::expected<void, std::error_code> run();
        void stop();

    private:
        explicit EventLoop(FileDescriptor epoll_fd) noexcept;
        proxy::FileDescriptor epoll_fd_;
        bool running_ = false;
    };
}
