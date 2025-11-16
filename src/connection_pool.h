#pragma once
// connection_pool.h
// Simple per-backend connection pool for Poco::Net::HTTPClientSession
// API:
//   ConnectionPool pool(maxPerBackend, waitMsForAvailable)
//   PooledSession ps = pool.acquire(const Backend& b);
//   // use ps.session->sendRequest(...) / receiveResponse(...)
//   pool.release(std::move(ps));

#include <Poco/Net/HTTPClientSession.h>
#include <mutex>
#include <unordered_map>
#include <vector>
#include <string>
#include <memory>

#include "load_balancer.h" // defines Backend (must have host, port)

struct PooledSession {
    std::unique_ptr<Poco::Net::HTTPClientSession> session;
    std::string backendKey; // internal key (host:port)
};

class ConnectionPool {
public:
    // maxPerBackend: maximum number of live sessions kept for each backend
    // waitMs: how long (ms) acquire will wait in total before returning a new session or throwing
    ConnectionPool(size_t maxPerBackend = 8, int waitMs = 100);

    // Acquire a session for the given backend (creates if needed)
    // Throws std::runtime_error on timeout / failure to get/create a session
    PooledSession acquire(const Backend& backend);

    // Release returns the session to the pool (or destroys it if pool is full)
    void release(PooledSession ps);

private:
    std::string keyFor(const Backend& b) const;

    const size_t maxPerBackend_;
    const int waitMs_; // milliseconds
    std::mutex mu_;
    // map backendKey -> vector of available sessions (LIFO)
    std::unordered_map<std::string, std::vector<std::unique_ptr<Poco::Net::HTTPClientSession>>> pools_;
};
