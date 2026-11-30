#ifndef CHESS_OPPONENT_H
#define CHESS_OPPONENT_H

#include <atomic>

#include "board.h"
#include "evaluator.h"

namespace chess {

// Defines search and blunder settings for one AI difficulty level (1 to 8).
struct AiLevel {
    int level = 1;            // Difficulty level 1..8.
    int max_depth = 1;        // Maximum search depth.
    int time_ms = 200;        // Maximum thinking time per move in milliseconds.
    double blunder_prob = 0;  // Probability (0.0 to 1.0) of deliberately picking a weaker move.
    int max_loss_cp = 0;      // Maximum centipawn drop allowed when choosing a weaker move.
};

// Returns the preset configuration for AI level 1..8. Throws std::invalid_argument otherwise.
AiLevel get_ai_level(int level);

// Chooses a legal move for 'board' using preset 'level' (1..8), RNG seed, and clock budget.
Move choose_ai_move(const Board& board, int level, unsigned int seed, long long clock_budget_ms);

// Chooses a legal move using custom AiLevel settings, RNG seed, clock budget, and optional stop flag.
Move choose_ai_move_custom(const Board& board,
                           const AiLevel& level,
                           unsigned int seed,
                           long long clock_budget_ms,
                           const std::atomic<bool>* stop = nullptr,
                           const Evaluator* evaluator = nullptr);

}  // namespace chess

#endif  // CHESS_OPPONENT_H
