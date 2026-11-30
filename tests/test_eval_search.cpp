#include "test_framework.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

#include "board.h"
#include "eval.h"
#include "fen.h"
#include "movegen.h"
#include "notation.h"
#include "search.h"

using namespace chess;

namespace {

// Returns a vertically mirrored copy of 'board' with all piece colors, castling rights,
// en passant square, and sideToMove swapped between White and Black.
Board mirror_board(const Board& board) {
    Board m;
    for (int sq = 0; sq < 64; ++sq) {
        const Piece p = board.squares[sq];
        if (is_empty(p)) {
            m.squares[sq ^ 56] = Piece::None;
        } else {
            const Color swapped = opposite_color(piece_color(p));
            m.squares[sq ^ 56] = make_piece(swapped, piece_type(p));
        }
    }

    m.sideToMove = opposite_color(board.sideToMove);

    uint8_t castling = 0;
    if ((board.castling & WhiteKingside) != 0)  castling |= BlackKingside;
    if ((board.castling & WhiteQueenside) != 0) castling |= BlackQueenside;
    if ((board.castling & BlackKingside) != 0)  castling |= WhiteKingside;
    if ((board.castling & BlackQueenside) != 0) castling |= WhiteQueenside;
    m.castling = castling;

    m.enPassantSquare = (board.enPassantSquare == kNoSquare)
                            ? kNoSquare
                            : (board.enPassantSquare ^ 56);
    m.halfmoveClock = board.halfmoveClock;
    m.fullmoveNumber = board.fullmoveNumber;
    return m;
}

}  // namespace

TEST(eval_start_is_zero) {
    Board start = make_start_position();
    CHECK(evaluate(start) == 0);
}

TEST(eval_mirror_symmetry) {
    const std::vector<std::string> fens = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
        "r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3"
    };

    for (const std::string& fen : fens) {
        Board b = parse_fen(fen);
        Board mb = mirror_board(b);
        CHECK(evaluate(b) == -evaluate(mb));
    }
}

TEST(eval_queen_up) {
    Board b = parse_fen("4k3/8/8/8/8/8/8/3QK3 w - - 0 1");
    const int score = evaluate(b);
    CHECK(score >= 800 && score <= 1000);
}

TEST(win_percent_values) {
    CHECK(std::abs(win_percent(0) - 50.0) < 1e-9);
    CHECK(std::abs(win_percent(100) - 59.10) < 0.01);
}

TEST(search_mate_in_one) {
    Board b = parse_fen("6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1");
    SearchLimits limits;
    limits.max_depth = 4;
    limits.time_ms = 2000;
    SearchResult res = find_best_move(b, limits);

    CHECK(res.has_move);
    CHECK(move_to_uci(res.best_move) == "a1a8");
    CHECK(res.is_mate);
    CHECK(res.mate_in == 1);
}

TEST(search_takes_queen) {
    Board b = parse_fen("4k3/8/8/3q4/8/8/8/3QK3 w - - 0 1");
    SearchLimits limits;
    limits.max_depth = 3;
    limits.time_ms = 2000;
    SearchResult res = find_best_move(b, limits);

    CHECK(res.has_move);
    CHECK(move_to_uci(res.best_move) == "d1d5");
    CHECK(res.score_cp > 500);
}

TEST(search_no_moves) {
    Board b = make_start_position();
    b = make_move(b, parse_uci_move(b, "f2f3"));
    b = make_move(b, parse_uci_move(b, "e7e5"));
    b = make_move(b, parse_uci_move(b, "g2g4"));
    b = make_move(b, parse_uci_move(b, "d8h4"));

    SearchLimits limits;
    limits.max_depth = 3;
    SearchResult res = find_best_move(b, limits);
    CHECK(!res.has_move);
}

TEST(search_depth1_with_stop) {
    Board b = make_start_position();
    std::atomic<bool> stopFlag{true};
    SearchLimits limits;
    limits.max_depth = 6;
    limits.time_ms = 5000;
    limits.stop = &stopFlag;

    SearchResult res = find_best_move(b, limits);
    CHECK(res.has_move);
    CHECK(res.depth_reached == 1);

    std::vector<Move> legal = generate_legal(b);
    bool isLegal = false;
    for (const Move& m : legal) {
        if (m == res.best_move) {
            isLegal = true;
            break;
        }
    }
    CHECK(isLegal);
}

TEST(search_respects_time) {
    Board b = make_start_position();
    SearchLimits limits;
    limits.max_depth = 64;
    limits.time_ms = 300;

    auto t0 = std::chrono::steady_clock::now();
    SearchResult res = find_best_move(b, limits);
    auto t1 = std::chrono::steady_clock::now();
    auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();

    CHECK(res.has_move);
    CHECK(elapsedMs < 1000);
}

TEST(search_is_deterministic) {
    Board b = make_start_position();
    SearchLimits limits;
    limits.max_depth = 3;
    limits.time_ms = 0;

    SearchResult r1 = find_best_move(b, limits);
    SearchResult r2 = find_best_move(b, limits);

    CHECK(r1.has_move);
    CHECK(r2.has_move);
    CHECK(r1.best_move == r2.best_move);
    CHECK(r1.score_cp == r2.score_cp);
}
