#pragma once

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <system_error>

namespace  proxy {

    struct Endpoint{

        std::string host;
        std::uint16_t port  = 0 ;

        [[nodiscard]] static std::expected<Endpoint, std::error_code>parse(std::string_view text);
    };
}
