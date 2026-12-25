#pragma once
// Thread-safe TTL + LRU cache.
//
// Design decisions:
//  * One mutex guards both the hash index and the recency list. Sharding
//    would raise throughput but breaks exact global LRU order; correctness
//    of eviction order matters more here than lock contention.
//  * Expiry is lazy (checked on access) plus an explicit purgeExpired()
//    sweep, so there is no background thread to own or join.
//  * The clock is injectable, which makes TTL behaviour deterministic in
//    tests instead of sleep-based and flaky.
// Complexity: get/put/erase are O(1) average; purgeExpired is O(n).
#include <chrono>
#include <cstddef>
#include <functional>
#include <list>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace cache {

template <typename Key, typename Value>
class TtlLruCache {
 public:
  using Clock = std::function<std::chrono::steady_clock::time_point()>;
  struct Stats {
    std::size_t hits = 0, misses = 0, evictions = 0, expirations = 0;
  };

  explicit TtlLruCache(std::size_t capacity,
                       std::chrono::milliseconds default_ttl,
                       Clock clock = [] { return std::chrono::steady_clock::now(); })
      : capacity_(capacity), default_ttl_(default_ttl), clock_(std::move(clock)) {
    if (capacity_ == 0) throw std::invalid_argument("capacity must be > 0");
    if (default_ttl_.count() <= 0) throw std::invalid_argument("ttl must be > 0");
    index_.reserve(capacity_ * 2);
  }

  TtlLruCache(const TtlLruCache&) = delete;
  TtlLruCache& operator=(const TtlLruCache&) = delete;

  void put(const Key& key, Value value) { put(key, std::move(value), default_ttl_); }

  void put(const Key& key, Value value, std::chrono::milliseconds ttl) {
    if (ttl.count() <= 0) throw std::invalid_argument("ttl must be > 0");
    std::lock_guard<std::mutex> lock(mutex_);
    const auto expiry = clock_() + ttl;
    auto it = index_.find(key);
    if (it != index_.end()) {
      it->second->value = std::move(value);
      it->second->expiry = expiry;
      touch(it->second);
      return;
    }
    if (order_.size() >= capacity_) evictLru();
    order_.push_front(Entry{key, std::move(value), expiry});
    index_.emplace(key, order_.begin());
  }

  std::optional<Value> get(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) { ++stats_.misses; return std::nullopt; }
    if (clock_() >= it->second->expiry) {
      order_.erase(it->second);
      index_.erase(it);
      ++stats_.expirations;
      ++stats_.misses;
      return std::nullopt;
    }
    touch(it->second);
    ++stats_.hits;
    return it->second->value;
  }

  bool erase(const Key& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;
    order_.erase(it->second);
    index_.erase(it);
    return true;
  }

  std::size_t purgeExpired() {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto now = clock_();
    std::size_t removed = 0;
    for (auto it = order_.begin(); it != order_.end();) {
      if (now >= it->expiry) {
        index_.erase(it->key);
        it = order_.erase(it);
        ++removed;
      } else {
        ++it;
      }
    }
    stats_.expirations += removed;
    return removed;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return order_.size();
  }
  Stats stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return stats_;
  }

 private:
  struct Entry {
    Key key;
    Value value;
    std::chrono::steady_clock::time_point expiry;
  };
  using ListIt = typename std::list<Entry>::iterator;

  void touch(ListIt it) { order_.splice(order_.begin(), order_, it); }
  void evictLru() {
    index_.erase(order_.back().key);
    order_.pop_back();
    ++stats_.evictions;
  }

  const std::size_t capacity_;
  const std::chrono::milliseconds default_ttl_;
  Clock clock_;
  mutable std::mutex mutex_;
  std::list<Entry> order_;  // front = most recently used
  std::unordered_map<Key, ListIt> index_;
  Stats stats_;
};

}  // namespace cache
