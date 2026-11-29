#ifndef CHESS_FEN_H
#define CHESS_FEN_H

#include <string>

#include "board.h"

namespace chess {

// Parses a FEN string into a Board. Throws std::invalid_argument if the FEN is invalid.
Board parse_fen(const std::string& fen);

// Converts a Board into its standard 6-field FEN string.
std::string to_fen(const Board& board);

}  // namespace chess

#endif  // CHESS_FEN_H
