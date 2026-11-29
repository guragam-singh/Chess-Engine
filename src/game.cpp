#include "game.h"

#include <vector>

#include "movegen.h"

namespace chess {

// Creates a new Game starting from the given initial Board.
Game make_game(const Board& start) {
    Game game;
    game.boards.push_back(start);
    game.current = 0;
    return game;
}

// Returns a reference to the currently active Board in the game.
const Board& current_board(const Game& game) {
    return game.boards[game.current];
}

// Returns true if there is at least one move that can be undone.
bool can_undo(const Game& game) {
    return game.current > 0;
}

// Returns true if there is at least one undone move that can be reapplied.
bool can_redo(const Game& game) {
    return game.current + 1 < game.boards.size();
}

// Steps one move backward in history if possible.
void undo(Game& game) {
    if (can_undo(game)) {
        game.current -= 1;
    }
}

// Steps one move forward in history if possible.
void redo(Game& game) {
    if (can_redo(game)) {
        game.current += 1;
    }
}

// Validates and plays a move from the current board, discarding any future redo branch.
// Returns false without modifying the game if the move is illegal.
bool play_move(Game& game, const Move& move) {
    const Board& active = current_board(game);
    std::vector<Move> legal = generate_legal(active);

    bool found = false;
    Move matched{};
    for (const Move& m : legal) {
        if (m == move) {
            found = true;
            matched = m;
            break;
        }
    }

    if (!found) {
        return false;
    }

    // Discard any undone future moves before appending the new move.
    if (game.current + 1 < game.boards.size()) {
        game.boards.resize(game.current + 1);
        game.moves.resize(game.current);
    }

    Board next = make_move(active, matched);
    game.boards.push_back(next);
    game.moves.push_back(matched);
    game.current += 1;
    return true;
}

}  // namespace chess
