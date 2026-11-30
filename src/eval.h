#ifndef CHESS_EVAL_H
#define CHESS_EVAL_H

#include "board.h"

namespace chess {

// Evaluates the board statically in centipawns from White's point of view.
// Positive scores favor White and negative scores favor Black, independent of sideToMove.
int evaluate(const Board& board);

// Converts a centipawn evaluation (White's point of view) into White's win percentage (0 to 100)
// using the Lichess accuracy formula.
double win_percent(int centipawns);

}  // namespace chess

#endif  // CHESS_EVAL_H
