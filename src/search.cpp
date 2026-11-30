// Initial alpha-beta + quiescence search implementation.
#include "search.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <memory>

#include "attacks.h"
#include "eval.h"
#include "movegen.h"
#include "notation.h"

namespace chess {

namespace {

constexpr int kMaxPly = 128;
constexpr int kMaxQuiescenceDepth = 8;
constexpr int kMateThreshold = kMateScore - 1000;

int mvv_lva_piece_rank(PieceType pt) {
    switch (pt) {
        case PieceType::Pawn:   return 1;
        case PieceType::Knight: return 2;
        case PieceType::Bishop: return 3;
        case PieceType::Rook:   return 4;
        case PieceType::Queen:  return 5;
        case PieceType::King:   return 6;
        default:                return 0;
    }
}

int promotion_rank(Piece promo) {
    switch (piece_type(promo)) {
        case PieceType::Queen:  return 4;
        case PieceType::Rook:   return 3;
        case PieceType::Bishop: return 2;
        case PieceType::Knight: return 1;
        default:                return 0;
    }
}

// Computes an ordering score for a move at an ordinary node (PV > captures > promotions > quiet).
int score_move(const Board& board, const Move& m, const Move* pvMove) {
    if (pvMove != nullptr && m == *pvMove) {
        return 1000000;
    }

    const bool isCap = (m.flags & (kCapture | kEnPassant)) != 0;
    if (isCap) {
        const PieceType attacker = piece_type(board.squares[m.from]);
        const PieceType victim = ((m.flags & kEnPassant) != 0)
                                     ? PieceType::Pawn
                                     : piece_type(board.squares[m.to]);
        int score = 100000 + mvv_lva_piece_rank(victim) * 16 - mvv_lva_piece_rank(attacker);
        if ((m.flags & kPromotion) != 0) {
            score += promotion_rank(m.promotion);
        }
        return score;
    }

    if ((m.flags & kPromotion) != 0) {
        return 50000 + promotion_rank(m.promotion);
    }

    return 0;
}

// Returns static evaluation from the side to move's point of view.
int evaluate_stm(const Board& board, const Evaluator* evaluator) {
    const int whiteCp = (evaluator != nullptr) ? evaluator->evaluate_cp(board) : evaluate(board);
    return (board.sideToMove == Color::White) ? whiteCp : -whiteCp;
}

// Encapsulates per-search state so concurrent searches never share mutable globals.
class Searcher {
public:
    // Constructs a searcher bound to the given limits and root start timestamp.
    explicit Searcher(const SearchLimits& limits)
        : limits_(limits),
          startTime_(std::chrono::steady_clock::now()) {}

    // Executes iterative deepening from depth 1 up to limits_.max_depth.
    SearchResult run(const Board& root) {
        SearchResult finalResult;
        std::vector<Move> rootMoves = generate_legal(root);

        if (rootMoves.empty()) {
            finalResult.has_move = false;
            if (is_in_check(root, root.sideToMove)) {
                finalResult.score_cp = (root.sideToMove == Color::White) ? -kMateScore : kMateScore;
                finalResult.is_mate = true;
                finalResult.mate_in = 0;
            } else {
                finalResult.score_cp = 0;
                finalResult.is_mate = false;
                finalResult.mate_in = 0;
            }
            return finalResult;
        }

        finalResult.has_move = true;
        finalResult.best_move = rootMoves[0];

        const int maxDepth = std::max(1, limits_.max_depth);
        for (int depth = 1; depth <= maxDepth; ++depth) {
            currentIterDepth_ = depth;
            aborted_ = false;

            // If depth >= 2 and stop was already signaled before starting, stop immediately.
            if (depth >= 2 && limits_.stop != nullptr &&
                limits_.stop->load(std::memory_order_relaxed)) {
                break;
            }

            const int scoreStm = negamax(root, depth, 0, -kMateScore - 1000, kMateScore + 1000, true);
            if (aborted_ && depth >= 2) {
                break;
            }

            if (pvLength_[0] <= 0) {
                break;
            }

            // Iteration completed cleanly: save best move, score, PV, and mate info.
            finalResult.depth_reached = depth;
            finalResult.best_move = pvTable_[0][0];
            finalResult.score_cp = (root.sideToMove == Color::White) ? scoreStm : -scoreStm;

            finalResult.pv.clear();
            for (int i = 0; i < pvLength_[0]; ++i) {
                finalResult.pv.push_back(pvTable_[0][i]);
            }
            prevPv_ = finalResult.pv;

            const int absScore = std::abs(finalResult.score_cp);
            if (absScore > kMateThreshold) {
                finalResult.is_mate = true;
                finalResult.mate_in = (kMateScore - absScore + 1) / 2;
            } else {
                finalResult.is_mate = false;
                finalResult.mate_in = 0;
            }

            // If a forced mate has already been found at or below this depth, no need to search deeper.
            if (finalResult.is_mate && finalResult.mate_in * 2 <= depth) {
                break;
            }
        }

        finalResult.nodes = nodes_;
        return finalResult;
    }

    // Scores every legal move at the root using a full-window negamax search to 'depth'.
    std::vector<RootMove> score_all_root_moves(const Board& root, int depth) {
        std::vector<Move> legal = generate_legal(root);
        std::vector<RootMove> scored;
        if (legal.empty()) {
            return scored;
        }
        scored.reserve(legal.size());

        currentIterDepth_ = 1;  // Never abort on time or stop flag inside score_root_moves.
        aborted_ = false;
        const int childDepth = std::max(0, depth - 1);

        for (const Move& m : legal) {
            const Board next = make_move(root, m);
            const int score = -negamax(next, childDepth, 1, -kMateScore - 1000, kMateScore + 1000, false);
            scored.push_back(RootMove{m, score});
        }

        std::sort(scored.begin(), scored.end(), [](const RootMove& a, const RootMove& b) {
            if (a.score_for_mover != b.score_for_mover) {
                return a.score_for_mover > b.score_for_mover;
            }
            return move_to_uci(a.move) < move_to_uci(b.move);
        });

        return scored;
    }

private:
    // Checks elapsed time and external stop flag every 2048 nodes (never on depth 1).
    void check_limits() {
        if (currentIterDepth_ <= 1 || aborted_) {
            return;
        }
        if ((nodes_ & 2047ULL) != 0ULL) {
            return;
        }
        if (limits_.stop != nullptr && limits_.stop->load(std::memory_order_relaxed)) {
            aborted_ = true;
            return;
        }
        if (limits_.time_ms > 0) {
            const auto now = std::chrono::steady_clock::now();
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime_).count();
            if (elapsed >= limits_.time_ms) {
                aborted_ = true;
            }
        }
    }

    // Negamax alpha-beta search returning the score from the side to move's perspective.
    int negamax(const Board& board, int depth, int ply, int alpha, int beta, bool followPv) {
        check_limits();
        if (aborted_) {
            return 0;
        }
        nodes_ += 1ULL;
        pvLength_[ply] = ply;

        if (ply >= kMaxPly - 1) {
            return evaluate_stm(board, limits_.evaluator);
        }

        std::vector<Move> moves = generate_legal(board);
        if (moves.empty()) {
            if (is_in_check(board, board.sideToMove)) {
                return -(kMateScore - ply);
            }
            return 0;
        }

        // Check 50-move draw after checkmate so mate takes priority.
        if (ply > 0 && board.halfmoveClock >= 100) {
            return 0;
        }

        if (depth <= 0) {
            return quiescence(board, ply, alpha, beta, 0);
        }

        const Move* pvMove = (followPv && static_cast<size_t>(ply) < prevPv_.size())
                                 ? &prevPv_[static_cast<size_t>(ply)]
                                 : nullptr;

        std::stable_sort(moves.begin(), moves.end(), [&](const Move& a, const Move& b) {
            return score_move(board, a, pvMove) > score_move(board, b, pvMove);
        });

        for (const Move& m : moves) {
            const bool childFollowPv = (pvMove != nullptr && m == *pvMove);
            const Board next = make_move(board, m);
            const int score = -negamax(next, depth - 1, ply + 1, -beta, -alpha, childFollowPv);
            if (aborted_) {
                return 0;
            }

            if (score >= beta) {
                return beta;
            }
            if (score > alpha) {
                alpha = score;
                pvTable_[ply][ply] = m;
                for (int nextPly = ply + 1; nextPly < pvLength_[ply + 1]; ++nextPly) {
                    pvTable_[ply][nextPly] = pvTable_[ply + 1][nextPly];
                }
                pvLength_[ply] = pvLength_[ply + 1];
            }
        }

        return alpha;
    }

    // Quiescence search over captures and promotions up to kMaxQuiescenceDepth plies.
    int quiescence(const Board& board, int ply, int alpha, int beta, int qPly) {
        check_limits();
        if (aborted_) {
            return 0;
        }
        nodes_ += 1ULL;

        if (ply > 0 && board.halfmoveClock >= 100) {
            return 0;
        }

        const bool inCheck = is_in_check(board, board.sideToMove);
        if (inCheck) {
            std::vector<Move> legal = generate_legal(board);
            if (legal.empty()) {
                return -(kMateScore - ply);
            }
        }

        const int standPat = evaluate_stm(board, limits_.evaluator);
        if (qPly >= kMaxQuiescenceDepth || ply >= kMaxPly - 1) {
            return standPat;
        }

        if (standPat >= beta) {
            return beta;
        }
        if (standPat > alpha) {
            alpha = standPat;
        }

        // Generate pseudo-legal moves and filter to captures (including en passant) and promotions,
        // checking legality only for those tactical moves.
        std::vector<Move> pseudo = generate_pseudo_legal(board);
        std::vector<Move> tactical;
        tactical.reserve(pseudo.size());
        for (const Move& m : pseudo) {
            if ((m.flags & (kCapture | kEnPassant | kPromotion)) != 0) {
                tactical.push_back(m);
            }
        }

        std::stable_sort(tactical.begin(), tactical.end(), [&](const Move& a, const Move& b) {
            return score_move(board, a, nullptr) > score_move(board, b, nullptr);
        });

        for (const Move& m : tactical) {
            const Board next = make_move(board, m);
            if (is_in_check(next, board.sideToMove)) {
                continue;
            }
            const int score = -quiescence(next, ply + 1, -beta, -alpha, qPly + 1);
            if (aborted_) {
                return 0;
            }

            if (score >= beta) {
                return beta;
            }
            if (score > alpha) {
                alpha = score;
            }
        }

        return alpha;
    }

    const SearchLimits& limits_;
    std::chrono::steady_clock::time_point startTime_;
    int currentIterDepth_ = 1;
    bool aborted_ = false;
    unsigned long long nodes_ = 0;

    Move pvTable_[kMaxPly][kMaxPly]{};
    int pvLength_[kMaxPly]{};
    std::vector<Move> prevPv_;
};

}  // namespace

// Runs iterative-deepening alpha-beta search with quiescence search and returns the best move.
SearchResult find_best_move(const Board& board, const SearchLimits& limits) {
    auto searcher = std::make_unique<Searcher>(limits);
    return searcher->run(board);
}

// Scores every legal root move with a full-window negamax search to 'depth', sorted best first.
std::vector<RootMove> score_root_moves(const Board& board,
                                       int depth,
                                       const Evaluator* evaluator) {
    SearchLimits unlimited;
    unlimited.max_depth = depth;
    unlimited.time_ms = 0;
    unlimited.stop = nullptr;
    unlimited.evaluator = evaluator;
    Searcher searcher(unlimited);
    return searcher.score_all_root_moves(board, depth);
}

}  // namespace chess
