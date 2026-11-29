#ifndef CHESS_PERFT_H
#define CHESS_PERFT_H

#include <string>
#include <utility>
#include <vector>

#include "board.h"

namespace chess {

// Counts the total number of legal leaf positions at the given search depth.
unsigned long long perft(const Board& board, int depth);

// Returns the perft node count at (depth - 1) for each legal first move, sorted by UCI move string.
std::vector<std::pair<std::string, unsigned long long>> divide(const Board& board, int depth);

}  // namespace chess

#endif  // CHESS_PERFT_H
