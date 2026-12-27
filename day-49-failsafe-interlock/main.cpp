#include "interlock.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using safety::Interlock2oo3;
using safety::State;
using safety::TripReason;

static void feed(Interlock2oo3& il, double a, double b, double c, std::int64_t t) {
    il.sample(0, a, t); il.sample(1, b, t); il.sample(2, c, t);
}

int main() {
    // Trip at 100, reset below 90, readings stale after 500 ms, debounce 3.
    Interlock2oo3 il(100.0, 90.0, 500, 3);
    feed(il, 50, 52, 51, 0);
    assert(il.evaluate(0) == State::kNormal);

    // One faulty-high channel must not trip a 2oo3 system.
    feed(il, 150, 52, 51, 100);
    for (int i = 0; i < 5; ++i) assert(il.evaluate(100 + i) == State::kNormal);

    // Two channels over the limit: debounce rejects the first two scans.
    feed(il, 150, 140, 51, 200);
    assert(il.evaluate(200) == State::kNormal);
    assert(il.evaluate(201) == State::kNormal);
    assert(il.evaluate(202) == State::kTripped);
    assert(il.reason() == TripReason::kOverLimit);

    // Latched: values falling does not clear the trip by itself.
    feed(il, 50, 52, 51, 300);
    assert(il.evaluate(300) == State::kTripped);
    // Reset refused while any channel is inside the hysteresis band.
    feed(il, 95, 52, 51, 310);
    assert(!il.reset(310));
    assert(il.state() == State::kTripped);
    // Reset accepted once all channels are fresh and below 90.
    feed(il, 50, 52, 51, 320);
    assert(il.reset(320));
    assert(il.state() == State::kNormal);

    // Fail-safe on stale data: only one fresh channel -> trip after debounce.
    il.sample(0, 50, 2000);  // channels 1 and 2 last sampled at 320: stale
    assert(il.evaluate(2000) == State::kNormal);
    assert(il.evaluate(2001) == State::kNormal);
    assert(il.evaluate(2002) == State::kTripped);
    assert(il.reason() == TripReason::kInsufficientChannels);
    // Reset refused while channels are stale, even with safe values.
    assert(!il.reset(2003));

    // A single-sample spike is debounced away.
    Interlock2oo3 il2(100.0, 90.0, 500, 3);
    feed(il2, 150, 140, 51, 0);
    assert(il2.evaluate(0) == State::kNormal);
    feed(il2, 50, 52, 51, 10);
    assert(il2.evaluate(10) == State::kNormal);
    feed(il2, 150, 140, 51, 20);
    assert(il2.evaluate(20) == State::kNormal);  // counter restarted

    // Validation: bad config, bad channel, NaN reading all rejected.
    bool threw = false;
    try { Interlock2oo3 bad(90.0, 100.0, 500, 3); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw); threw = false;
    try { il2.sample(3, 1.0, 0); } catch (const std::out_of_range&) { threw = true; }
    assert(threw); threw = false;
    try { il2.sample(0, std::numeric_limits<double>::quiet_NaN(), 0); }
    catch (const std::invalid_argument&) { threw = true; }
    assert(threw);

    std::printf("failsafe-interlock: all tests passed (2oo3 voting, single-fault tolerance, debounce, latched trip, hysteresis reset, stale-channel fail-safe, validation)\n");
    return 0;
}
