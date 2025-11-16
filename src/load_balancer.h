#pragma once


#include <vector>
#include <string>
#include <atomic>
#include <mutex>


struct Backend {
std::string host;
uint16_t port;
Backend() : host(""), port(0) {}
Backend(const std::string& h, uint16_t p) : host(h), port(p) {}
};


class RoundRobinLoadBalancer {
public:
RoundRobinLoadBalancer();
void setBackends(const std::vector<Backend>& b);
Backend next();
size_t size();
private:
std::vector<Backend> backends_;
std::atomic<size_t> idx_;
std::mutex mtx_;
};