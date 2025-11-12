cmake_minimum_required(VERSION 3.10)
project(highperf_proxy)

set(CMAKE_CXX_STANDARD 17)

find_package(Poco REQUIRED Foundation Net Util)

# HTTP proxy
add_executable(http_proxy src/http_proxy.cpp)
target_link_libraries(http_proxy PRIVATE Poco::Foundation Poco::Net Poco::Util)

# Tunnel server (for HTTPS CONNECT requests)
add_executable(tunnel_server src/tunnel_server.cpp)
target_link_libraries(tunnel_server PRIVATE Poco::Foundation Poco::Net)


