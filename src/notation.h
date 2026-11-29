#ifndef CHESS_NOTATION_H
#define CHESS_NOTATION_H

#include <string>

#include "board.h"

namespace chess {

// Converts a square index (0..63) to algebraic notation such as "e1".
std::string square_to_string(int square);

// Converts an algebraic square string such as "e1" to a square index (0..63).
// Throws std::invalid_argument if the string is not a valid square.
int string_to_square(const std::string& text);

// Converts a Move to UCI notation (e.g. "e2e4" or "e7e8q").
std::string move_to_uci(const Move& move);

// Parses a UCI move string and returns the matching legal Move on the given board.
// Throws std::invalid_argument if no legal move matches.
Move parse_uci_move(const Board& board, const std::string& text);

}  // namespace chess

#endif  // CHESS_NOTATION_H
