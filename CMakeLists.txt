cmake_minimum_required(VERSION 3.28)
project(proxy LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(PROXY_SANITIZE "Build with AddressSanitizer + UBSan" OFF)
if(PROXY_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()


find_package(Threads REQUIRED)

include(FetchContent)
FetchContent_Declare(
  CLI11
  GIT_REPOSITORY https://github.com/CLIUtils/CLI11.git
  GIT_TAG v2.4.2
  SYSTEM
)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(CLI11)

FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.15.2
  SYSTEM
)
FetchContent_MakeAvailable(googletest)

add_compile_options(-Wall -Wextra -Wpedantic -Werror)

add_library(proxy_core src/utils/endpoint.cpp
                       src/file_descriptor.cpp
                       src/socket.cpp
                       src/forward.cpp
                       src/handlers.cpp
                       src/event_loop.cpp
)


target_include_directories(proxy_core PUBLIC include)

add_executable(echo_server examples/echo_server.cpp)
target_link_libraries(echo_server PRIVATE proxy_core)

add_executable(epoll_echo examples/epoll_echo.cpp)
target_link_libraries(epoll_echo PRIVATE proxy_core)


add_executable(proxy_threaded apps/proxy_threaded.cpp)
target_link_libraries(proxy PRIVATE proxy_core Threads::Threads CLI11::CLI11)

enable_testing()
add_executable(proxy_tests tests/endpoint_test.cpp)
target_link_libraries(proxy_tests PRIVATE proxy_core GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(proxy_tests)
