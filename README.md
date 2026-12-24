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
