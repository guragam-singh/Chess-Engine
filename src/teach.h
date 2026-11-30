#ifndef CHESS_TEACH_H
#define CHESS_TEACH_H

#include <atomic>
#include <string>
#include <vector>

#include "board.h"
#include "evaluator.h"

namespace chess {

// Classification labels for a human move in teaching mode.
enum class Judgement {
    Best,
    Good,
    Inaccuracy,
    Mistake,
    Blunder
};

// Holds the teaching analysis for a single played move.
struct TeachResult {
    Judgement judgement = Judgement::Good;
    Move played{};
    Move best_move{};
    int best_cp_for_mover = 0;    // Best line score from the mover's point of view.
    int played_cp_for_mover = 0;  // Resulting score after 'played' from the mover's point of view.
    double drop = 0.0;            // Win-expectancy drop (>= 0.0).
    std::vector<Move> best_pv;    // Up to the first 3 moves of the engine's best line.
};

// Converts a centipawn score (clamped to [-2000, 2000]) into win expectancy in [-1, 1].
double winx(int cp);

// Returns the human-readable name for a Judgement value.
std::string judgement_name(Judgement j);

// Classifies a move based on whether it matched the engine's best move and its winx drop.
Judgement classify_move(bool is_best_move, double drop);

// Analyzes 'played' on 'before' at the given depth/time budget and returns a TeachResult.
// Throws std::invalid_argument if 'played' is not a legal move in 'before'.
TeachResult analyze_move(const Board& before,
                         const Move& played,
                         int depth,
                         int time_ms,
                         const std::atomic<bool>* stop = nullptr,
                         const Evaluator* evaluator = nullptr);

}  // namespace chess

#endif  // CHESS_TEACH_H
