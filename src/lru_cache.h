// src/lru_cache.h
// Simple header-only thread-safe LRU cache for CachedResponse objects.
// Usage:
//   static LRUCache globalCache(200, 60); // capacity, default TTL seconds
//   globalCache.put(key, cachedResp);
//   auto v = globalCache.get(key); // returns std::shared_ptr<CachedResponse> or nullptr

#ifndef HIGHERF_PROXY_LRU_CACHE_H
#define HIGHERF_PROXY_LRU_CACHE_H

#include <string>
#include <unordered_map>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <chrono>

struct CachedResponse {
    int status = 200;
    std::string reason;
    std::map<std::string, std::string> headers;
    std::string body;
    // expiry time used by LRUCache
    std::chrono::steady_clock::time_point expiry;
};

class LRUCache {
public:
    // capacity: max number of entries
    // defaultTTLSeconds: default time-to-live in seconds for each entry
    LRUCache(size_t capacity = 100, int defaultTTLSeconds = 60)
        : capacity_(capacity), defaultTTL_(std::chrono::seconds(defaultTTLSeconds)) {}

    // Return shared_ptr<CachedResponse> if found and not expired, else nullptr
    std::shared_ptr<CachedResponse> get(const std::string& key) {
        std::lock_guard<std::mutex> lg(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return nullptr;

        auto nodeIt = it->second; // iterator into order_
        auto respPtr = nodeIt->second;
        if (!respPtr) {
            // unusual; treat as miss
            order_.erase(nodeIt);
            map_.erase(it);
            return nullptr;
        }
        // expired?
        if (std::chrono::steady_clock::now() >= respPtr->expiry) {
            // remove expired entry
            order_.erase(nodeIt);
            map_.erase(it);
            return nullptr;
        }
        // move to front (most-recently-used)
        order_.splice(order_.begin(), order_, nodeIt);
        return respPtr;
    }

    // Put (or update) an entry. ttlSeconds optional - if 0 use defaultTTL_
    void put(const std::string& key, const std::shared_ptr<CachedResponse>& value, int ttlSeconds = 0) {
        std::lock_guard<std::mutex> lg(mtx_);
        // compute expiry
        std::chrono::steady_clock::time_point expiryTime;
        if (ttlSeconds > 0) expiryTime = std::chrono::steady_clock::now() + std::chrono::seconds(ttlSeconds);
        else expiryTime = std::chrono::steady_clock::now() + defaultTTL_;

        // set expiry inside value
        value->expiry = expiryTime;

        auto it = map_.find(key);
        if (it != map_.end()) {
            // update existing: replace stored shared_ptr and move to front
            it->second->second = value;
            order_.splice(order_.begin(), order_, it->second);
            return;
        }

        // new entry
        order_.emplace_front(key, value);
        map_[key] = order_.begin();

        // evict if over capacity
        if (map_.size() > capacity_) {
            auto last = order_.end();
            --last;
            map_.erase(last->first);
            order_.pop_back();
        }
    }

    // Optional: remove a key
    void remove(const std::string& key) {
        std::lock_guard<std::mutex> lg(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return;
        order_.erase(it->second);
        map_.erase(it);
    }

    // Optional: clear cache
    void clear() {
        std::lock_guard<std::mutex> lg(mtx_);
        map_.clear();
        order_.clear();
    }

    size_t size() const {
        std::lock_guard<std::mutex> lg(mtx_);
        return map_.size();
    }

private:
    // front() = most recently used; back() = least recently used
    using ListType = std::list<std::pair<std::string, std::shared_ptr<CachedResponse>>>;
    ListType order_;
    std::unordered_map<std::string, typename ListType::iterator> map_;
    size_t capacity_;
    std::chrono::seconds defaultTTL_;
    mutable std::mutex mtx_;
};

#endif // HIGHERF_PROXY_LRU_CACHE_H
