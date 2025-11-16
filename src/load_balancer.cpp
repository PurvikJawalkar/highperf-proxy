// src/load_balancer.cpp
#include "load_balancer.h"

RoundRobinLoadBalancer::RoundRobinLoadBalancer() : idx_(0) {}

void RoundRobinLoadBalancer::setBackends(const std::vector<Backend>& b) {
    std::lock_guard<std::mutex> lg(mtx_);
    backends_ = b;
    idx_.store(0);
}

Backend RoundRobinLoadBalancer::next() {
    std::lock_guard<std::mutex> lg(mtx_);
    if (backends_.empty()) return Backend();
    size_t i = idx_.fetch_add(1);
    return backends_[i % backends_.size()];
}

size_t RoundRobinLoadBalancer::size() {
    std::lock_guard<std::mutex> lg(mtx_);
    return backends_.size();
}
