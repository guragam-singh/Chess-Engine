#include "test_framework.h"

#include <iostream>
#include <string>
#include <vector>

#include "fen.h"
#include "perft.h"

using namespace chess;

namespace {

// Stores a perft benchmark position and expected node counts for depths 1 to 4.
struct PerftCase {
    std::string name;
    std::string fen;
    unsigned long long expected[4];
};

}  // namespace

TEST(perft_table) {
    const std::vector<PerftCase> cases = {
        {
            "Start",
            "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
            {20ULL, 400ULL, 8902ULL, 197281ULL}
        },
        {
            "Kiwipete",
            "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
            {48ULL, 2039ULL, 97862ULL, 4085603ULL}
        },
        {
            "Position 3",
            "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
            {14ULL, 191ULL, 2812ULL, 43238ULL}
        },
        {
            "Position 4",
            "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
            {6ULL, 264ULL, 9467ULL, 422333ULL}
        },
        {
            "Position 5",
            "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
            {44ULL, 1486ULL, 62379ULL, 2103487ULL}
        },
        {
            "Position 6",
            "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
            {46ULL, 2079ULL, 89890ULL, 3894594ULL}
        }
    };

    const int maxDepth = chess_test::deep_mode() ? 4 : 3;

    for (const PerftCase& pc : cases) {
        Board board = parse_fen(pc.fen);
        for (int depth = 1; depth <= maxDepth; ++depth) {
            unsigned long long actual = perft(board, depth);
            unsigned long long expected = pc.expected[depth - 1];
            if (actual != expected) {
                std::cerr << "  Perft mismatch in " << pc.name << " depth " << depth
                          << ": got " << actual << ", expected " << expected << '\n';
            }
            CHECK(actual == expected);
        }
    }
}
