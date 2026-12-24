// Author: Mashhood Ali
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <mutex>
#include <stdexcept>
#include <unordered_map>
namespace rl {
using Clock = std::chrono::steady_clock;
// Per-key token bucket. O(1) amortised per request, one mutex per limiter.
// Refill is lazy (computed on access) so there is no background thread,
// no timer drift, and idle keys cost nothing until evicted by prune().
class RateLimiter {
 public:
  RateLimiter(double capacity, double refill_per_sec)
      : capacity_(capacity), refill_(refill_per_sec) {
    if (!(capacity > 0) || !(refill_per_sec > 0))
      throw std::invalid_argument("capacity and refill must be positive");
  }
  bool allow(const std::string& key, double cost = 1.0,
             Clock::time_point now = Clock::now()) {
    if (!(cost > 0) || cost > capacity_)
      throw std::invalid_argument("cost out of range");
    std::lock_guard<std::mutex> lock(mu_);
    Bucket& b = buckets_.try_emplace(key, Bucket{capacity_, now}).first->second;
    refill(b, now);
    if (b.tokens < cost) return false;
    b.tokens -= cost;
    return true;
  }
  double retry_after_seconds(const std::string& key, double cost = 1.0,
                             Clock::time_point now = Clock::now()) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = buckets_.find(key);
    if (it == buckets_.end()) return 0.0;
    refill(it->second, now);
    double deficit = cost - it->second.tokens;
    return deficit <= 0 ? 0.0 : deficit / refill_;
  }
  std::size_t prune(Clock::time_point now = Clock::now()) {
    std::lock_guard<std::mutex> lock(mu_);
    std::size_t removed = 0;
    for (auto it = buckets_.begin(); it != buckets_.end();) {
      refill(it->second, now);
      if (it->second.tokens >= capacity_) { it = buckets_.erase(it); ++removed; }
      else ++it;
    }
    return removed;
  }
 private:
  struct Bucket { double tokens; Clock::time_point last; };
  void refill(Bucket& b, Clock::time_point now) {
    double elapsed = std::chrono::duration<double>(now - b.last).count();
    if (elapsed > 0) {
      b.tokens = std::min(capacity_, b.tokens + elapsed * refill_);
      b.last = now;
    }
  }
  double capacity_, refill_;
  std::mutex mu_;
  std::unordered_map<std::string, Bucket> buckets_;
};
}  // namespace rl
