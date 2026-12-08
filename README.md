# proxy

A fast, lightweight L4 TCP proxy for Linux, written in modern C++23.

> **Status:** early development. Not ready for production use.

## Features

- Event-driven core built on `epoll`, scaling across cores
- Load balancing with round robin and least-connections strategies
- Active health checks with automatic backend failover
- Backpressure handling for slow clients and backends
- Correct TCP semantics: half-close, idle and connect timeouts
- Zero-copy forwarding via `splice`, with an experimental `io_uring` backend
- PROXY protocol v1/v2 to preserve client addresses
- TLS SNI-based routing without terminating TLS
- Graceful shutdown and live config reload
- Metrics endpoint

## Roadmap

- [x] Build system with sanitizer support
- [x] Socket primitives and RAII resource management
- [x] Blocking forwarder (thread per connection, half-close aware)
- [x] Command-line configuration (`--listen`, `--backend`)
- [x] Unit tests with GoogleTest
- [ ] `epoll` event loop *(in progress: epoll echo server example)*
- [ ] Backpressure, half-close and timeouts
- [ ] Multi-core scaling
- [ ] Load balancing and health checks
- [ ] Zero-copy forwarding
- [ ] PROXY protocol and SNI routing
- [ ] Config reload, metrics, graceful shutdown
- [ ] Benchmarks

## Requirements

- Linux
- clang 17+ or GCC 14+ with C++23 support
- CMake 3.28+
- Ninja

Dependencies (CLI11, GoogleTest) are downloaded automatically at configure time.

## Building

```bash
git clone https://github.com/Tweedle2Dum/proxy.git
cd proxy
cmake --preset debug
cmake --build --preset debug
```

Available presets:

| Preset | Description |
|---|---|
| `debug` | Debug build with full debug info |
| `asan` | Debug build with AddressSanitizer and UndefinedBehaviorSanitizer |

## Usage

```bash
./build/debug/proxy --listen :8000 --backend localhost:9000
```

| Flag | Default | Description |
|---|---|---|
| `--listen` | `:8000` | Address to listen on, as `host:port`. An empty host listens on all interfaces. |
| `--backend` | *(required)* | Backend to forward connections to, as `host:port`. |

IPv6 addresses go in brackets, e.g. `--backend [::1]:9000`. Run `--help` for all options.

### Trying it out

The repository includes a small echo server to use as a backend:

```bash
./build/debug/echo_server                                  # backend on :9000
./build/debug/proxy --listen :8000 --backend localhost:9000
nc localhost 8000                                          # type a line; it comes back
```

## Testing

```bash
cmake --build --preset debug
ctest --test-dir build/debug --output-on-failure
```

Run the tests under the `asan` preset as well to catch memory errors:

```bash
cmake --build --preset asan
ctest --test-dir build/asan --output-on-failure
```

## Project layout

```
include/proxy/   public headers
src/             library code
apps/            the proxy executable
examples/        echo servers (blocking and epoll-based)
tests/           unit tests
scripts/         development helpers (formatting)
```

## Design

- **No hidden allocations on the hot path.** Buffers are sized up front and reused.
- **RAII for every resource.** File descriptors, buffers and connections clean up after themselves.
- **Errors are values.** System call failures are returned as `std::expected`, not thrown.
- **Linux-first.** Uses Linux-specific APIs where they offer real performance benefits.

## Contributing

Issues and pull requests are welcome. Please run the `asan` build and the test suite before submitting changes.

## License

MIT
