#include "perft.h"

#include <algorithm>

#include "movegen.h"
#include "notation.h"

namespace chess {

// Counts the total number of legal leaf positions at the given search depth.
unsigned long long perft(const Board& board, int depth) {
    if (depth <= 0) {
        return 1ULL;
    }
    std::vector<Move> legal = generate_legal(board);
    if (depth == 1) {
        return static_cast<unsigned long long>(legal.size());
    }

    unsigned long long nodes = 0;
    for (const Move& m : legal) {
        Board next = make_move(board, m);
        nodes += perft(next, depth - 1);
    }
    return nodes;
}

// Returns the perft node count at (depth - 1) for each legal first move, sorted by UCI move string.
std::vector<std::pair<std::string, unsigned long long>> divide(const Board& board, int depth) {
    std::vector<std::pair<std::string, unsigned long long>> results;
    if (depth <= 0) {
        return results;
    }

    std::vector<Move> legal = generate_legal(board);
    results.reserve(legal.size());

    for (const Move& m : legal) {
        Board next = make_move(board, m);
        unsigned long long count = perft(next, depth - 1);
        results.emplace_back(move_to_uci(m), count);
    }

    std::sort(results.begin(), results.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    return results;
}

}  // namespace chess
