#ifndef CHESS_ATTACKS_H
#define CHESS_ATTACKS_H

#include "board.h"

namespace chess {

// Returns true if any piece belonging to 'byColor' attacks the given square (0..63).
bool is_square_attacked(const Board& board, int square, Color byColor);

// Returns true if the king of the given color is currently under attack.
bool is_in_check(const Board& board, Color color);

}  // namespace chess

#endif  // CHESS_ATTACKS_H
