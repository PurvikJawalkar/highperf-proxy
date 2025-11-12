// src/lru_cache.h
#pragma once
#include <unordered_map>
#include <list>
#include <string>
#include <mutex>
#include <chrono>
#include <map>
#include <memory>

struct CachedResponse {
    int status;
    std::string reason;
    std::map<std::string, std::string> headers;
    std::string body;
    std::chrono::steady_clock::time_point expiry;
};

class LRUCache {
public:
    LRUCache(size_t maxEntries = 100, int defaultTtlSeconds = 60)
        : maxEntries_(maxEntries), defaultTtlSeconds_(defaultTtlSeconds) {}

    // Try to get cached response. Returns nullptr if not found or expired.
    std::shared_ptr<CachedResponse> get(const std::string& key) {
        std::lock_guard<std::mutex> lg(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return nullptr;
        auto listIt = it->second;
        auto resp = listIt->second;
        if (std::chrono::steady_clock::now() > resp->expiry) {
            // expired
            list_.erase(listIt);
            map_.erase(it);
            return nullptr;
        }
        // move to front (most recently used)
        list_.splice(list_.begin(), list_, listIt);
        return resp;
    }

    // Put a response into cache. Optional ttlSeconds overrides default.
    void put(const std::string& key, std::shared_ptr<CachedResponse> resp, int ttlSeconds = -1) {
        std::lock_guard<std::mutex> lg(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            // replace existing
            list_.erase(it->second);
            map_.erase(it);
        }
        if (ttlSeconds < 0) ttlSeconds = defaultTtlSeconds_;
        resp->expiry = std::chrono::steady_clock::now() + std::chrono::seconds(ttlSeconds);

        list_.emplace_front(key, resp);
        map_[key] = list_.begin();

        // evict if over limit
        while (map_.size() > maxEntries_) {
            auto last = list_.end(); --last;
            map_.erase(last->first);
            list_.erase(last);
        }
    }

    // Remove key if exists
    void remove(const std::string& key) {
        std::lock_guard<std::mutex> lg(mu_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            list_.erase(it->second);
            map_.erase(it);
        }
    }

    void clear() {
        std::lock_guard<std::mutex> lg(mu_);
        map_.clear();
        list_.clear();
    }

    size_t size() {
        std::lock_guard<std::mutex> lg(mu_);
        return map_.size();
    }

private:
    // list of (key, CachedResponse) most-recent at front
    std::list<std::pair<std::string, std::shared_ptr<CachedResponse>>> list_;
    std::unordered_map<std::string, decltype(list_)::iterator> map_;
    size_t maxEntries_;
    int defaultTtlSeconds_;
    std::mutex mu_;
};
