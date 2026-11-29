#include "clock.h"

#include <algorithm>

namespace chess {

// Returns a disabled ClockState (no time control).
ClockState make_clock_none() {
    return ClockState{false, 0, 0, 0};
}

// Returns an enabled ClockState initialized with base_ms for both sides and increment_ms per move.
ClockState make_clock(long long base_ms, long long increment_ms) {
    return ClockState{true, base_ms, base_ms, increment_ms};
}

// Subtracts elapsed_ms from the mover's clock and adds increment_ms if remaining time stays above 0.
void charge_clock(ClockState& clock, Color mover, long long elapsed_ms) {
    if (!clock.enabled) {
        return;
    }
    const long long spent = std::max(0LL, elapsed_ms);
    long long& remaining = (mover == Color::White) ? clock.white_ms : clock.black_ms;
    remaining -= spent;
    if (remaining > 0) {
        remaining += clock.increment_ms;
    }
}

// Returns true if the clock is enabled and the given color has 0 ms or less remaining.
bool is_flagged(const ClockState& clock, Color color) {
    if (!clock.enabled) {
        return false;
    }
    const long long remaining = (color == Color::White) ? clock.white_ms : clock.black_ms;
    return remaining <= 0;
}

}  // namespace chess
