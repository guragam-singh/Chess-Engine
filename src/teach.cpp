#include "teach.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "movegen.h"
#include "search.h"

namespace chess {

// Converts a centipawn score (clamped to [-2000, 2000]) into win expectancy in [-1, 1].
double winx(int cp) {
    const int clamped = std::clamp(cp, -2000, 2000);
    return 2.0 / (1.0 + std::exp(-0.00368208 * static_cast<double>(clamped))) - 1.0;
}

std::string judgement_name(Judgement j) {
    switch (j) {
        case Judgement::Best:       return "Best";
        case Judgement::Good:       return "Good";
        case Judgement::Inaccuracy: return "Inaccuracy";
        case Judgement::Mistake:    return "Mistake";
        case Judgement::Blunder:    return "Blunder";
    }
    return "Good";
}

// Classifies a move based on whether it matched the engine's best move and its winx drop.
Judgement classify_move(bool is_best_move, double drop) {
    if (is_best_move || drop <= 0.0) {
        return Judgement::Best;
    }
    if (drop < 0.10) {
        return Judgement::Good;
    }
    if (drop < 0.20) {
        return Judgement::Inaccuracy;
    }
    if (drop < 0.30) {
        return Judgement::Mistake;
    }
    return Judgement::Blunder;
}

// Analyzes 'played' on 'before' at the given depth/time budget and returns a TeachResult.
TeachResult analyze_move(const Board& before,
                         const Move& played,
                         int depth,
                         int time_ms,
                         const std::atomic<bool>* stop,
                         const Evaluator* evaluator) {
    std::vector<Move> legal = generate_legal(before);
    bool isLegal = false;
    for (const Move& m : legal) {
        if (m == played) {
            isLegal = true;
            break;
        }
    }
    if (!isLegal) {
        throw std::invalid_argument("Cannot analyze illegal move");
    }

    SearchLimits limits;
    limits.max_depth = depth;
    limits.time_ms = time_ms;
    limits.stop = stop;
    limits.evaluator = evaluator;

    // 1. Search the position before the move to find the best move and best score.
    SearchResult bestRes = find_best_move(before, limits);
    const Color mover = before.sideToMove;
    const int bestCpForMover = (mover == Color::White) ? bestRes.score_cp : -bestRes.score_cp;

    // 2. Apply the played move and search the resulting position at depth - 1
    //    so both the best line and played line span 'depth' plies in total.
    const Board after = make_move(before, played);
    SearchLimits afterLimits = limits;
    afterLimits.max_depth = std::max(1, depth - 1);
    SearchResult afterRes = find_best_move(after, afterLimits);
    // Convert afterRes.score_cp (White's view) to the mover's (opposite of after.sideToMove) view.
    const Color prevMover = opposite_color(after.sideToMove);
    const int playedCpForMover = (prevMover == Color::White) ? afterRes.score_cp : -afterRes.score_cp;

    const double drop = std::max(0.0, winx(bestCpForMover) - winx(playedCpForMover));
    const bool isBest = bestRes.has_move && (played == bestRes.best_move);

    TeachResult out;
    out.judgement = classify_move(isBest, drop);
    out.played = played;
    out.best_move = bestRes.best_move;
    out.best_cp_for_mover = bestCpForMover;
    out.played_cp_for_mover = playedCpForMover;
    out.drop = drop;

    const size_t pvCount = std::min<size_t>(3, bestRes.pv.size());
    for (size_t i = 0; i < pvCount; ++i) {
        out.best_pv.push_back(bestRes.pv[i]);
    }
    return out;
}

}  // namespace chess
