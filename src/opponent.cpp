#include "opponent.h"

#include <algorithm>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

#include "movegen.h"
#include "search.h"

namespace chess {

namespace {

constexpr AiLevel kLevels[8] = {
    {1, 1,  200, 0.40, 300},
    {2, 2,  300, 0.30, 250},
    {3, 3,  500, 0.20, 200},
    {4, 4,  800, 0.15, 150},
    {5, 5, 1000, 0.10, 120},
    {6, 6, 1500, 0.05,  80},
    {7, 7, 2000, 0.02,  40},
    {8, 8, 3000, 0.00,   0}
};

}  // namespace

// Returns the preset configuration for AI level 1..8. Throws std::invalid_argument otherwise.
AiLevel get_ai_level(int level) {
    if (level < 1 || level > 8) {
        throw std::invalid_argument("AI level must be between 1 and 8");
    }
    return kLevels[level - 1];
}

// Chooses a legal move for 'board' using preset 'level' (1..8), RNG seed, and clock budget.
Move choose_ai_move(const Board& board, int level, unsigned int seed, long long clock_budget_ms) {
    return choose_ai_move_custom(board, get_ai_level(level), seed, clock_budget_ms, nullptr, nullptr);
}

// Chooses a legal move using custom AiLevel settings, RNG seed, clock budget, and optional stop flag.
Move choose_ai_move_custom(const Board& board,
                           const AiLevel& level,
                           unsigned int seed,
                           long long clock_budget_ms,
                           const std::atomic<bool>* stop,
                           const Evaluator* evaluator) {
    std::vector<Move> legal = generate_legal(board);
    if (legal.empty()) {
        throw std::invalid_argument("Cannot choose AI move: no legal moves");
    }

    std::mt19937 rng(seed);
    const long long rawBudget = std::min<long long>(level.time_ms, clock_budget_ms);
    const long long clampedBudget = std::max(50LL, rawBudget);
    const int budgetMs = static_cast<int>(
        std::min<long long>(clampedBudget, std::numeric_limits<int>::max()));

    std::uniform_real_distribution<double> rollDist(0.0, 1.0);
    if (level.blunder_prob > 0.0 && rollDist(rng) < level.blunder_prob) {
        std::vector<RootMove> scored = score_root_moves(board, level.max_depth, evaluator);
        if (!scored.empty()) {
            const int bestScore = scored[0].score_for_mover;
            std::vector<Move> candidates;
            for (const RootMove& rm : scored) {
                if (rm.score_for_mover >= bestScore - level.max_loss_cp) {
                    candidates.push_back(rm.move);
                }
            }
            if (!candidates.empty()) {
                std::uniform_int_distribution<size_t> pickDist(0, candidates.size() - 1);
                return candidates[pickDist(rng)];
            }
        }
    }

    SearchLimits limits;
    limits.max_depth = level.max_depth;
    limits.time_ms = budgetMs;
    limits.stop = stop;
    limits.evaluator = evaluator;

    SearchResult res = find_best_move(board, limits);
    if (!res.has_move) {
        throw std::invalid_argument("Cannot choose AI move: search found no legal move");
    }
    return res.best_move;
}

}  // namespace chess
