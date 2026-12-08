#include "proxy/socket.hpp"

#include <fcntl.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/types.h>

#include <cerrno>
#include <expected>
#include <memory>
#include <string>
#include <system_error>
#include <utility>

#include "proxy/file_descriptor.hpp"

namespace proxy {

namespace {
using AddrInfoList = std::unique_ptr<addrinfo, decltype(&freeaddrinfo)>;

class GaiCategory : public std::error_category {
   public:
    const char* name() const noexcept override { return "getaddrinfo"; }
    std::string message(int code) const override { return gai_strerror(code); }
};

const std::error_category& gai_category() {
    static GaiCategory instance;
    return instance;
}

enum class ResolveFor { Listen, Connect };

std::expected<AddrInfoList, std::error_code> resolve(std::string_view host, std::uint16_t port,
                                                     ResolveFor purpose) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = (purpose == ResolveFor::Listen) ? AI_PASSIVE : 0;

    std::string host_str{host};
    std::string port_str = std::to_string(port);
    const char* host_ptr = host.empty() ? nullptr : host_str.c_str();
    addrinfo* raw = nullptr;
    int rc = getaddrinfo(host_ptr, port_str.c_str(), &hints, &raw);

    if (rc == EAI_SYSTEM) {
        return std::unexpected(std::error_code{errno, std::system_category()});
    }

    if (rc != 0) {
        return std::unexpected(std::error_code{rc, gai_category()});
    }

    return AddrInfoList{raw, &freeaddrinfo};
}

}  // namespace

Socket::Socket(FileDescriptor fd) noexcept : fd_{std::move(fd)} {}

int Socket::fd() const noexcept { return this->fd_.get(); }

std::expected<Socket, std::error_code> Socket::accept() const {
    int raw_fd;
    do {
        raw_fd = ::accept(fd(), nullptr, nullptr);
    } while (raw_fd == -1 && errno == EINTR);
    FileDescriptor client_fd{raw_fd};
    if (!client_fd.valid()) {
        return std::unexpected(std::error_code{errno, std::system_category()});
    }

    return Socket{std::move(client_fd)};
}

std::expected<std::size_t, std::error_code> Socket::recv(std::span<std::byte> buffer) const {
    if (buffer.empty()) {
        return std::unexpected(std::make_error_code(std::errc::invalid_argument));
    }
    ssize_t received;
    do {
        received = ::recv(fd(), buffer.data(), buffer.size(), 0);

    } while (received == -1 && errno == EINTR);

    if (received == -1) {
        return std::unexpected(std::error_code{errno, std::system_category()});
    }
    return static_cast<std::size_t>(received);
}

std::expected<std::size_t, std::error_code> Socket::send(std::span<const std::byte> buffer) const {
    if (buffer.empty()) {
        return std::unexpected(std::make_error_code(std::errc::invalid_argument));
    }
    ssize_t sent;
    do {
        sent = ::send(fd(), buffer.data(), buffer.size(), MSG_NOSIGNAL);
    } while (sent == -1 && errno == EINTR);

    if (sent == -1) {
        return std::unexpected(std::error_code{errno, std::system_category()});
    }
    return static_cast<std::size_t>(sent);
}

std::expected<void, std::error_code> Socket::send_all(std::span<const std::byte> data) const {
    while (!data.empty()) {
        auto sent = send(data);
        if (!sent) {
            return std::unexpected(sent.error());
        }
        data = data.subspan(*sent);
    }
    return {};
}

std::expected<Socket, std::error_code> Socket::listen(std::string_view host, std::uint16_t port) {
    auto addresses = resolve(host, port, ResolveFor::Listen);
    if (!addresses) {
        return std::unexpected(addresses.error());
    }

    std::error_code last_error = std::make_error_code(std::errc::address_not_available);

    for (addrinfo* ai = addresses->get(); ai != nullptr; ai = ai->ai_next) {
        FileDescriptor fd{::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol)};
        if (!fd.valid()) {
            last_error = std::error_code{errno, std::system_category()};
            continue;
        }

        int yes = 1;
        if (::setsockopt(fd.get(), SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) == -1) {
            last_error = std::error_code{errno, std::system_category()};
            continue;
        }
        if (::bind(fd.get(), ai->ai_addr, ai->ai_addrlen) == -1) {
            last_error = std::error_code{errno, std::system_category()};
            continue;
        }
        if (::listen(fd.get(), SOMAXCONN) == -1) {
            last_error = std::error_code{errno, std::system_category()};
            continue;
        }

        return Socket{std::move(fd)};
    }

    return std::unexpected(last_error);
}

std::expected<Socket, std::error_code> Socket::connect(std::string_view host, std::uint16_t port) {
    auto addresses = resolve(host, port, ResolveFor::Connect);
    if (!addresses) {
        return std::unexpected(addresses.error());
    }
    std::error_code last_error = std::make_error_code(std::errc::host_unreachable);

    for (addrinfo* ai = addresses->get(); ai != nullptr; ai = ai->ai_next) {
        FileDescriptor fd{::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol)};
        if (!fd.valid()) {
            last_error = std::error_code{errno, std::system_category()};
            continue;
        }
        if (::connect(fd.get(), ai->ai_addr, ai->ai_addrlen) == -1) {
            last_error = std::error_code{errno, std::system_category()};
            continue;
        }
        return Socket{std::move(fd)};
    }
    return std::unexpected(last_error);
}

std::expected<void, std::error_code> Socket::shutdown_write() const {
    if (::shutdown(fd(), SHUT_WR) == -1) {
        return std::unexpected(std::error_code{errno, std::system_category()});
    }

    return {};
}

std::expected<void, std::error_code> Socket::set_nonblocking() const noexcept {
    int raw_fd = fd();
    int flags = ::fcntl(raw_fd, F_GETFL, 0);
    if (flags == -1){
        return std::unexpected(std::error_code{errno, std::system_category()});
    }

    if(::fcntl(raw_fd, F_SETFL, flags | O_NONBLOCK) == -1){
        return std::unexpected(std::error_code{errno, std::system_category()});
    }

    return {};
}

}  // namespace proxy
