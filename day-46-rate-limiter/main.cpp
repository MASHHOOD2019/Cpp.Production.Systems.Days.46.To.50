// Author: Mashhood Ali
#include "rate_limiter.hpp"
#include <atomic>
#include <cassert>
#include <iostream>
#include <thread>
#include <vector>
int main() {
  using namespace std::chrono_literals;
  auto t0 = rl::Clock::now();
  rl::RateLimiter lim(5, 1.0);  // burst 5, refill 1/s
  for (int i = 0; i < 5; ++i) assert(lim.allow("user-a", 1, t0));
  assert(!lim.allow("user-a", 1, t0));                 // burst exhausted
  assert(lim.allow("user-b", 1, t0));                  // keys are isolated
  assert(!lim.allow("user-a", 1, t0 + 500ms));         // half token is not enough
  assert(lim.allow("user-a", 1, t0 + 1s));             // one token refilled
  double wait = lim.retry_after_seconds("user-a", 3, t0 + 1s);
  assert(wait > 2.9 && wait < 3.1);
  bool threw = false;
  try { lim.allow("x", 99, t0); } catch (const std::invalid_argument&) { threw = true; }
  assert(threw);
  // Concurrency: 8 threads x 100 attempts against capacity 50 -> exactly 50 pass.
  rl::RateLimiter hot(50, 0.001);
  std::atomic<int> passed{0};
  std::vector<std::thread> pool;
  for (int i = 0; i < 8; ++i)
    pool.emplace_back([&] { for (int j = 0; j < 100; ++j) if (hot.allow("k")) ++passed; });
  for (auto& t : pool) t.join();
  assert(passed == 50);
  assert(lim.prune(t0 + 60s) >= 1);                    // full buckets evicted
  std::cout << "rate-limiter: all tests passed (burst, refill, isolation, "
               "retry-after, validation, 8-thread contention=50/800, prune)\n";
}
