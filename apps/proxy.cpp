#include <print>
#include <string>
#include <thread>
#include <utility>

#include "CLI/CLI.hpp"
#include "proxy/forward.hpp"
#include "proxy/socket.hpp"
#include "proxy/utils/endpoint.hpp"

namespace {
void handle_connection(proxy::Socket client, proxy::Endpoint ep) {
    auto backend = proxy::Socket::connect(ep.host, ep.port);
    if (!backend) {
        std::println(stderr, "connect: {}", backend.error().message());
        return;
    }

    std::println("connected to backend");

    {
        std::jthread upstream([&] {
            auto result = proxy::pump(client, *backend);
            if (!result) {
                std::println(stderr, "client -> backend: {}", result.error().message());
            }
        });

        std::jthread downstream([&] {
            auto result = proxy::pump(*backend, client);
            if (!result) {
                std::println(stderr, "backend -> client: {}", result.error().message());
            }
        });
    }

    std::println("connection closed");
}
}  // namespace

int main(int argc, char** argv) {
    CLI::App app{"L4 TCP proxy"};

    std::string listen_text = ":8000";
    std::string backend_text;
    app.add_option("--listen", listen_text, "Address to listen on (host:port)");
    app.add_option("--backend", backend_text, "Backend address (host:port)")->required();

    CLI11_PARSE(app, argc, argv);

    auto listen_ep = proxy::Endpoint::parse(listen_text);
    if (!listen_ep) {
        std::println(stderr, "invalid --listen \"{}\"", listen_text);
        return 1;
    }
    auto backend_ep = proxy::Endpoint::parse(backend_text);
    if (!backend_ep) {
        std::println(stderr, "invalid --backend \"{}\"", backend_text);
        return 1;
    }

    auto listener = proxy::Socket::listen(listen_ep->host, listen_ep->port);
    if (!listener) {
        std::println(stderr, "listen: {}", listener.error().message());
        return 1;
    }
    std::println("listening on {}, forwarding to {}", listen_text, backend_text);

    while (true) {
        auto client = listener->accept();
        if (!client) {
            std::println(stderr, "accept: {}", client.error().message());
            continue;
        }
        std::thread(handle_connection, std::move(*client), *backend_ep).detach();
    }
}
