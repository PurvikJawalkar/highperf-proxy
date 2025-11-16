// connection_pool.cpp
#include "connection_pool.h"

#include <chrono>
#include <thread>
#include <iostream>
#include <sstream>

using namespace Poco::Net;
using namespace std::chrono_literals;

ConnectionPool::ConnectionPool(size_t maxPerBackend, int waitMs)
    : maxPerBackend_(maxPerBackend), waitMs_(waitMs) {}

std::string ConnectionPool::keyFor(const Backend& b) const {
    std::ostringstream oss;
    oss << b.host << ":" << b.port;
    return oss.str();
}

PooledSession ConnectionPool::acquire(const Backend& backend) {
    const std::string key = keyFor(backend);

    // Total wait loop: try repeatedly until waitMs_ elapsed
    auto start = std::chrono::steady_clock::now();
    while (true) {
        {
            std::lock_guard<std::mutex> lock(mu_);
            auto &vec = pools_[key];

            if (!vec.empty()) {
                // reuse an existing session
                std::unique_ptr<HTTPClientSession> sess = std::move(vec.back());
                vec.pop_back();
                std::cout << "[POOL] REUSED session " << key << " (remaining " << vec.size() << ")\n";
                PooledSession ps;
                ps.session = std::move(sess);
                ps.backendKey = key;
                return ps;
            }

            // no free session in pool, can we create a new one (pool size < maxPerBackend_)?
            size_t currentPoolSize = vec.size(); // available sessions count
            // To estimate created sessions we only know available count. If you want strict total
            // tracking you'd need an extra map counting active+available; keep simple: allow creation.
            if (currentPoolSize < maxPerBackend_) {
                // create a new session
                auto newSess = std::make_unique<HTTPClientSession>(backend.host, backend.port);
                // optional: set some timeouts on the session if desired, e.g.
                // newSess->setTimeout(Poco::Timespan(10,0)); // 10s - adjust as needed
                std::cout << "[POOL] CREATED session " << key << "\n";
                PooledSession ps;
                ps.session = std::move(newSess);
                ps.backendKey = key;
                return ps;
            }

            // else pool is at capacity and no available sessions -> will wait below
        } // unlock mutex before sleeping/waiting

        // check timeout
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count();
        if (elapsed >= waitMs_) {
            throw std::runtime_error("ConnectionPool: timeout waiting for session for " + key);
        }

        // small sleep then retry
        std::this_thread::sleep_for(10ms);
    }
}

void ConnectionPool::release(PooledSession ps) {
    if (!ps.session) return; // nothing to return

    const std::string key = ps.backendKey;
    std::lock_guard<std::mutex> lock(mu_);
    auto &vec = pools_[key];

    if (vec.size() < maxPerBackend_) {
        // push back into pool for reuse
        vec.push_back(std::move(ps.session));
        std::cout << "[POOL] RELEASED session " << key << " (pool size " << vec.size() << ")\n";
    } else {
        // pool is full -> destroy session (unique_ptr will free)
        std::cout << "[POOL] DROPPED session " << key << " (pool full)\n";
    }
}
