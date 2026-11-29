#ifndef CHESS_GAME_H
#define CHESS_GAME_H

#include <cstddef>
#include <vector>

#include "board.h"

namespace chess {

// Tracks a chess game's move history, supporting undo and redo navigation.
struct Game {
    std::vector<Board> boards;  // boards[0] is the start; boards[i] is the position after i moves.
    std::vector<Move> moves;    // moves[i] led from boards[i] to boards[i + 1].
    size_t current = 0;         // Index into boards of the currently displayed position.
};

// Creates a new Game starting from the given initial Board.
Game make_game(const Board& start);

// Returns a reference to the currently active Board in the game.
const Board& current_board(const Game& game);

// Returns true if there is at least one move that can be undone.
bool can_undo(const Game& game);

// Returns true if there is at least one undone move that can be reapplied.
bool can_redo(const Game& game);

// Steps one move backward in history if possible.
void undo(Game& game);

// Steps one move forward in history if possible.
void redo(Game& game);

// Validates and plays a move from the current board, discarding any future redo branch.
// Returns false without modifying the game if the move is illegal.
bool play_move(Game& game, const Move& move);

}  // namespace chess

#endif  // CHESS_GAME_H
