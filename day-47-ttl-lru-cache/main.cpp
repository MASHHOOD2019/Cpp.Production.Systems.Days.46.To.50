#include <cassert>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "ttl_lru_cache.hpp"

using namespace std::chrono_literals;

int main() {
  auto now = std::chrono::steady_clock::time_point{} + 1000s;
  auto clock = [&] { return now; };

  cache::TtlLruCache<std::string, int> c(3, 60s, clock);
  c.put("a", 1); c.put("b", 2); c.put("c", 3);
  assert(c.get("a") == 1);          // a now most-recent; b is LRU
  c.put("d", 4);                    // evicts b, not a
  assert(!c.get("b").has_value());
  assert(c.get("a") == 1 && c.get("c") == 3 && c.get("d") == 4);
  assert(c.stats().evictions == 1);

  c.put("a", 10);                   // update in place, no eviction
  assert(c.size() == 3 && c.get("a") == 10);

  c.put("short", 9, 5s);            // per-entry TTL override
  now += 6s;
  assert(!c.get("short").has_value());
  assert(c.stats().expirations == 1);

  now += 61s;                       // remaining entries expire
  assert(c.purgeExpired() == 2);    // short already removed; one was evicted
  assert(c.size() == 0);

  bool threw = false;
  try { cache::TtlLruCache<int, int> bad(0, 1s); }
  catch (const std::invalid_argument&) { threw = true; }
  assert(threw);
  threw = false;
  try { c.put("x", 1, 0s); } catch (const std::invalid_argument&) { threw = true; }
  assert(threw);

  // Concurrency smoke: 8 threads hammering one cache must not corrupt it.
  cache::TtlLruCache<int, int> shared(128, 60s);
  std::vector<std::thread> threads;
  for (int t = 0; t < 8; ++t) {
    threads.emplace_back([&shared, t] {
      for (int i = 0; i < 5000; ++i) {
        shared.put((t * 5000 + i) % 512, i);
        (void)shared.get((t * 5000 + i) % 512);
      }
    });
  }
  for (auto& th : threads) th.join();
  assert(shared.size() <= 128);
  const auto s = shared.stats();
  assert(s.hits + s.misses == 8u * 5000u);

  std::cout << "ttl-lru-cache: all tests passed (lru order, update, ttl expiry, "
               "purge, validation, 8-thread contention hits+misses="
            << (s.hits + s.misses) << ")\n";
  return 0;
}
