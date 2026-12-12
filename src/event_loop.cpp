#include "proxy/event_loop.hpp"
#include <sys/epoll.h>
#include <array>
#include <cstdint>
#include <utility>
#include <cerrno>
#include <expected>
#include <memory>
#include <system_error>
#include "proxy/file_descriptor.hpp"

namespace proxy {

    EventLoop::EventLoop(FileDescriptor epoll_fd) noexcept : epoll_fd_{std::move(epoll_fd)} {}


    std::expected<std::unique_ptr<EventLoop>, std::error_code>EventLoop::create(){
        proxy::FileDescriptor epoll_fd{::epoll_create1(0)};
        if (!epoll_fd.valid()) {
            return std::unexpected(std::error_code{errno, std::system_category()});
        }

        return std::unique_ptr<EventLoop>(new EventLoop(std::move(epoll_fd)));

    }

    std::expected<void, std::error_code> EventLoop::add(int fd, std::uint32_t events, EventHandler* handler){

        epoll_event ev{};
        ev.events = events;
        ev.data.ptr = handler;

        if(::epoll_ctl(epoll_fd_.get(), EPOLL_CTL_ADD, fd, &ev) == -1){
            return std::unexpected(std::error_code{errno, std::system_category()});
        }

        return {};
    }

    std::expected<void, std::error_code> EventLoop::modify(int fd, std::uint32_t events, EventHandler* handler){

        epoll_event ev{};
        ev.events = events;
        ev.data.ptr = handler;

        if(::epoll_ctl(epoll_fd_.get(), EPOLL_CTL_MOD, fd, &ev) == -1){
            return std::unexpected(std::error_code{errno, std::system_category()});
        }

        return {};
    }

    std::expected<void, std::error_code> EventLoop::remove(int fd){
        if(::epoll_ctl(epoll_fd_.get(), EPOLL_CTL_DEL, fd, nullptr) == -1){
            return std::unexpected(std::error_code{errno, std::system_category()});
        }
        return {};
    }
    std::expected<void, std::error_code> EventLoop::run(){
        running_ = true;

        std::array<epoll_event, 64> events{};

        while(running_){
            int n = ::epoll_wait(epoll_fd_.get(), events.data(), events.size(), -1);
            if(n == -1){
                if(errno == EINTR){
                    continue;
                }
                return std::unexpected(std::error_code{errno,std::system_category()});
            }
            for(int i = 0; i < n ; i++){
                auto* handler = static_cast<EventHandler*>(events[i].data.ptr);
                handler->on_event(events[i].events);
            }
        }
        return {};
    }

    void EventLoop::stop(){ running_ = false; }


}
