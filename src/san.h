#ifndef CHESS_SAN_H
#define CHESS_SAN_H

#include <string>

#include "board.h"

namespace chess {

// Converts a legal move on the given board to Standard Algebraic Notation (e.g. "Nf3", "O-O", "Qh4#").
std::string move_to_san(const Board& board, const Move& move);

// Finds the legal move on the given board matching a SAN string (ignoring trailing '+' or '#').
// Throws std::invalid_argument if no legal move matches.
Move parse_san(const Board& board, const std::string& san);

}  // namespace chess

#endif  // CHESS_SAN_H
