#include <gtest/gtest.h>

#include "proxy/utils/endpoint.hpp"

TEST(EndpointParse, HostAndPort) {
    auto ep = proxy::Endpoint::parse("localhost:9000");
    ASSERT_TRUE(ep.has_value());
    EXPECT_EQ(ep->host, "localhost");
    EXPECT_EQ(ep->port, 9000);
}

TEST(EndpointParse, BracketedIpv6) {
    auto ep = proxy::Endpoint::parse("[::1]:8000");
    ASSERT_TRUE(ep.has_value());
    EXPECT_EQ(ep->host, "::1");
    EXPECT_EQ(ep->port, 8000);
}

TEST(EndpointParse, EmptyHost) {
    auto ep = proxy::Endpoint::parse(":8000");
    ASSERT_TRUE(ep.has_value());
    EXPECT_EQ(ep->host, "");
    EXPECT_EQ(ep->port, 8000);
}

TEST(EndpointParse, RejectsMissingPort) {
    EXPECT_FALSE(proxy::Endpoint::parse("localhost").has_value());
    EXPECT_FALSE(proxy::Endpoint::parse("localhost:").has_value());
}

TEST(EndpointParse, RejectsBadPort) {
    EXPECT_FALSE(proxy::Endpoint::parse("localhost:abc").has_value());
    EXPECT_FALSE(proxy::Endpoint::parse("localhost:9x").has_value());
    EXPECT_FALSE(proxy::Endpoint::parse("localhost:70000").has_value());
}

TEST(EndpointParse, RejectsUnbracketedIpv6) {
    EXPECT_FALSE(proxy::Endpoint::parse("::1:9000").has_value());
}
