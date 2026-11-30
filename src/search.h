#ifndef CHESS_SEARCH_H
#define CHESS_SEARCH_H

#include <atomic>
#include <vector>

#include "board.h"
#include "evaluator.h"

namespace chess {

// Score constant used for forced checkmate (adjusted by ply so shorter mates score higher).
constexpr int kMateScore = 100000;

// Controls when a search should stop (depth cap, time cap, or external stop signal).
struct SearchLimits {
    int max_depth = 64;                       // Deepest iterative-deepening iteration allowed.
    int time_ms = 1000;                       // Time limit in milliseconds (<= 0 means unlimited).
    const std::atomic<bool>* stop = nullptr;  // External cancellation flag checked periodically.
    const Evaluator* evaluator = nullptr;     // Static evaluator (nullptr uses hand-written evaluate()).
};

// Holds the best move, evaluation, mate info, search statistics, and principal variation.
struct SearchResult {
    bool has_move = false;          // False if the side to move has no legal moves.
    Move best_move{};               // Best move found (valid only if has_move is true).
    int score_cp = 0;               // Evaluation in centipawns from White's point of view.
    bool is_mate = false;           // True if a forced checkmate was found.
    int mate_in = 0;                // Moves to mate for the mating side (valid if is_mate is true).
    int depth_reached = 0;          // Last fully completed iterative-deepening depth.
    unsigned long long nodes = 0;   // Total nodes visited across all iterations.
    std::vector<Move> pv;           // Principal variation starting with best_move.
};

// Holds a root move and its negamax evaluation from the mover's point of view.
struct RootMove {
    Move move{};
    int score_for_mover = 0;
};

// Runs iterative-deepening alpha-beta search with quiescence search and returns the best move.
SearchResult find_best_move(const Board& board, const SearchLimits& limits);

// Scores every legal root move with a full-window negamax search to 'depth', sorted best first.
std::vector<RootMove> score_root_moves(const Board& board,
                                       int depth,
                                       const Evaluator* evaluator = nullptr);

}  // namespace chess

#endif  // CHESS_SEARCH_H
