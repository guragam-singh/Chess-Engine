#ifndef CHESS_CLOCK_H
#define CHESS_CLOCK_H

#include "types.h"

namespace chess {

// Tracks remaining time and per-move increment for a two-player chess clock.
struct ClockState {
    bool enabled = false;
    long long white_ms = 0;      // Remaining time for White in milliseconds.
    long long black_ms = 0;      // Remaining time for Black in milliseconds.
    long long increment_ms = 0;  // Milliseconds added after each move if time stays above 0.
};

// Returns a disabled ClockState (no time control).
ClockState make_clock_none();

// Returns an enabled ClockState initialized with base_ms for both sides and increment_ms per move.
ClockState make_clock(long long base_ms, long long increment_ms);

// Subtracts elapsed_ms from the mover's clock and adds increment_ms if remaining time stays above 0.
void charge_clock(ClockState& clock, Color mover, long long elapsed_ms);

// Returns true if the clock is enabled and the given color has 0 ms or less remaining.
bool is_flagged(const ClockState& clock, Color color);

}  // namespace chess

#endif  // CHESS_CLOCK_H
