# C++ Days 46-50

Daily engineering programs by **Mashhood Ali**. One real, tested program per day, industrial patterns, no toy examples.

## Programs

| Day | Program | What it does |
|---|---|---|
| 46 | [Thread-Safe Token-Bucket Rate Limiter](day-46-rate-limiter/) | Per-key rate limiter with lazy refill, retry-after calculation and idle-key pruning. O(1) amortised per request, no background thread. |

## Day 46 design notes

Per-key rate limiter with lazy refill, retry-after calculation and idle-key pruning. O(1) amortised per request, no background thread.

**Verified run:**

```text
rate-limiter: all tests passed (burst, refill, isolation, retry-after, validation, 8-thread contention=50/800, prune)
```

![Day 46 actual test output](docs/screenshots/day-46-output.svg)

Run it:

```bash
cd day-46-rate-limiter
g++ -std=c++17 -Wall -Wextra -Werror -O2 -pthread main.cpp -o rate_limiter && ./rate_limiter
```

## Day 47: Thread-Safe TTL + LRU Cache

[`day-47-ttl-lru-cache/`](day-47-ttl-lru-cache/) - bounded cache combining
least-recently-used eviction with per-entry time-to-live. One mutex guards the
hash index and recency list so eviction order stays exact; expiry is lazy plus
an explicit purge sweep, so no background thread exists to own. The clock is
injectable, making TTL tests deterministic instead of sleep-based.
`get`/`put`/`erase` are O(1) average.

![Day 47 actual test output](docs/screenshots/day-47-output.svg)

```bash
cd day-47-ttl-lru-cache
g++ -std=c++17 -Wall -Wextra -Werror -O2 -pthread main.cpp -o ttl_lru && ./ttl_lru
```
