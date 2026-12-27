#pragma once
// Fail-safe 2-out-of-3 sensor interlock for safety-critical plant protection.
//
// Design rules, taken from real protection-system practice:
//  * Trip needs agreement: at least 2 of 3 channels above the trip threshold,
//    so one faulty-high sensor cannot shut the plant down on its own.
//  * Stale data is failed data: a channel whose reading is older than
//    max_age_ms does not vote. If fewer than 2 channels are fresh, the
//    interlock trips (fail-safe: loss of information means stop).
//  * Debounce: the trip condition must hold for `debounce` consecutive
//    evaluations, rejecting single-sample spikes.
//  * Latched trip: once tripped it stays tripped until an operator reset,
//    and reset is refused unless every channel is fresh and below the
//    (lower) reset threshold - hysteresis prevents chatter at the limit.
// Time is injected (milliseconds) so every test is deterministic; no threads,
// no sleeping, no undefined behaviour. evaluate() is O(1).
#include <array>
#include <cstdint>
#include <stdexcept>

namespace safety {

struct Channel {
    double value = 0.0;
    std::int64_t sampled_at_ms = -1;  // -1 = never sampled
};

enum class State { kNormal, kTripped };
enum class TripReason { kNone, kOverLimit, kInsufficientChannels };

class Interlock2oo3 {
  public:
    Interlock2oo3(double trip_threshold, double reset_threshold,
                  std::int64_t max_age_ms, int debounce)
        : trip_(trip_threshold), reset_(reset_threshold),
          max_age_(max_age_ms), debounce_(debounce) {
        if (!(reset_threshold < trip_threshold))
            throw std::invalid_argument("reset threshold must be below trip threshold");
        if (max_age_ms <= 0) throw std::invalid_argument("max_age_ms must be positive");
        if (debounce < 1) throw std::invalid_argument("debounce must be at least 1");
    }

    void sample(int channel, double value, std::int64_t now_ms) {
        if (channel < 0 || channel > 2) throw std::out_of_range("channel must be 0..2");
        if (value != value) throw std::invalid_argument("NaN reading rejected");
        channels_[static_cast<std::size_t>(channel)] = {value, now_ms};
    }

    State evaluate(std::int64_t now_ms) {
        if (state_ == State::kTripped) return state_;  // latched
        int fresh = 0, over = 0;
        for (const auto& c : channels_) {
            if (c.sampled_at_ms < 0 || now_ms - c.sampled_at_ms > max_age_) continue;
            ++fresh;
            if (c.value >= trip_) ++over;
        }
        TripReason condition = TripReason::kNone;
        if (fresh < 2) condition = TripReason::kInsufficientChannels;
        else if (over >= 2) condition = TripReason::kOverLimit;

        if (condition == TripReason::kNone) { consecutive_ = 0; return state_; }
        if (++consecutive_ >= debounce_) {
            state_ = State::kTripped;
            reason_ = condition;
        }
        return state_;
    }

    // Operator reset. Refused (returns false, stays tripped) unless every
    // channel is fresh and below the reset threshold.
    bool reset(std::int64_t now_ms) {
        if (state_ == State::kNormal) return true;
        for (const auto& c : channels_) {
            if (c.sampled_at_ms < 0 || now_ms - c.sampled_at_ms > max_age_) return false;
            if (c.value >= reset_) return false;
        }
        state_ = State::kNormal;
        reason_ = TripReason::kNone;
        consecutive_ = 0;
        return true;
    }

    State state() const { return state_; }
    TripReason reason() const { return reason_; }

  private:
    double trip_, reset_;
    std::int64_t max_age_;
    int debounce_;
    std::array<Channel, 3> channels_{};
    State state_ = State::kNormal;
    TripReason reason_ = TripReason::kNone;
    int consecutive_ = 0;
};

}  // namespace safety
