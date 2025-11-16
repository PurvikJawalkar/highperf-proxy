cmake_minimum_required(VERSION 3.10)
project(highperf_proxy)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Poco REQUIRED Foundation Net Util)

# HTTP proxy (with connection_pool implementation)
add_executable(http_proxy
    src/http_proxy.cpp
    src/connection_pool.cpp
    src/load_balancer.cpp
)

target_link_libraries(http_proxy
    PRIVATE
    Poco::Foundation
    Poco::Net
    Poco::Util
)

# Tunnel server (for HTTPS CONNECT requests)
add_executable(tunnel_server
    src/tunnel_server.cpp
    src/connection_pool.cpp
)

target_link_libraries(tunnel_server
    PRIVATE
    Poco::Foundation
    Poco::Net
)

# Small test binary to verify Poco installation
add_executable(test_poco
    src/test_poco.cpp
)

target_link_libraries(test_poco
    PRIVATE
    Poco::Foundation
    Poco::Net
    Poco::Util
)

# New standalone simple HTTP proxy (separate binary)
add_executable(simple_http_proxy
    src/simple_http_proxy.cpp
)

target_link_libraries(simple_http_proxy
    PRIVATE
    Poco::Foundation
    Poco::Net
    Poco::Util
)
