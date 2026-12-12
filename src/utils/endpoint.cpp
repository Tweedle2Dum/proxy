#include "proxy/utils/endpoint.hpp"
#include <charconv>
#include <expected>
#include <string>
#include <string_view>
#include <system_error>



namespace proxy {

    namespace {
        constexpr char COLON = ':';
    }

    std::expected<Endpoint, std::error_code> Endpoint::parse(std::string_view text) {
        const auto invalid = std::make_error_code(std::errc::invalid_argument);

        auto last_pos = text.rfind(COLON);
        if (last_pos == std::string_view::npos) {
            return std::unexpected(invalid);   // no colon: no port
        }

        std::string_view host = text.substr(0, last_pos);
        std::string_view port_text = text.substr(last_pos + 1);

        // [ipv6] → ipv6
        if (host.starts_with('[') || host.ends_with(']')) {
            if (host.size() < 2 || !host.starts_with('[') || !host.ends_with(']')) {
                return std::unexpected(invalid);   // unbalanced brackets
            }
            host = host.substr(1, host.size() - 2);
        } else if (host.find(COLON) != std::string_view::npos) {
            return std::unexpected(invalid);   // IPv6 without brackets
        }

        Endpoint result{};
        const char* begin = port_text.data();
        const char* end = begin + port_text.size();
        auto [stopped_at, error] = std::from_chars(begin, end, result.port);
        if (port_text.empty() || error != std::errc{} || stopped_at != end) {
            return std::unexpected(invalid);   // empty, not a number, out of range, or junk
        }

        result.host = std::string{host};       // empty host stays empty: resolve handles it
        return result;
    }
}
