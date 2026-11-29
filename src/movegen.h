#ifndef CHESS_MOVEGEN_H
#define CHESS_MOVEGEN_H

#include <vector>

#include "board.h"

namespace chess {

// Describes the current status of the game.
enum class GameStatus {
    Ongoing,
    Checkmate,
    Stalemate,
    FiftyMoveDraw
};

// Generates all moves that follow piece movement rules without checking if the king is left in check.
std::vector<Move> generate_pseudo_legal(const Board& board);

// Generates all strictly legal moves for the side to move.
std::vector<Move> generate_legal(const Board& board);

// Returns the current game status (Ongoing, Checkmate, Stalemate, or FiftyMoveDraw).
GameStatus get_status(const Board& board);

}  // namespace chess

#endif  // CHESS_MOVEGEN_H
