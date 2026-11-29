#include "test_framework.h"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include "attacks.h"
#include "board.h"
#include "fen.h"
#include "movegen.h"
#include "notation.h"

using namespace chess;

namespace {

// Helper that returns true if a move list contains a move matching the given UCI string.
bool has_uci_move(const std::vector<Move>& moves, const std::string& uci) {
    for (const Move& m : moves) {
        if (move_to_uci(m) == uci) {
            return true;
        }
    }
    return false;
}

// Helper that returns true if parsing the given FEN throws std::invalid_argument.
bool fen_throws(const std::string& fen) {
    try {
        (void)parse_fen(fen);
        return false;
    } catch (const std::invalid_argument&) {
        return true;
    }
}

}  // namespace

TEST(fen_roundtrip_starting_position) {
    const std::string startFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    Board b = make_start_position();
    CHECK(to_fen(b) == startFen);
    CHECK(to_fen(parse_fen(startFen)) == startFen);
}

TEST(fen_roundtrip_all_perft_positions) {
    const std::vector<std::string> fens = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10"
    };
    for (const std::string& fen : fens) {
        CHECK(to_fen(parse_fen(fen)) == fen);
    }
}

TEST(fen_rejects_malformed) {
    // 1. A rank with 9 squares.
    CHECK(fen_throws("rnbqkbnr/ppppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"));
    // 2. Only 7 ranks.
    CHECK(fen_throws("rnbqkbnr/pppppppp/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"));
    // 3. Missing black king.
    CHECK(fen_throws("rnbq1bnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"));
    // 4. Invalid side character 'x'.
    CHECK(fen_throws("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR x KQkq - 0 1"));
    // 5. Invalid castling character.
    CHECK(fen_throws("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQx - 0 1"));
    // 6. Invalid en passant square 'e9'.
    CHECK(fen_throws("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq e9 0 1"));
    // 7. Missing field.
    CHECK(fen_throws("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0"));
}

TEST(starting_position_has_20_moves) {
    Board b = make_start_position();
    std::vector<Move> moves = generate_legal(b);
    CHECK(moves.size() == 20);
}

TEST(knight_moves_from_start) {
    Board b = make_start_position();
    std::vector<Move> moves = generate_legal(b);
    const int g1 = string_to_square("g1");

    std::vector<std::string> g1Moves;
    for (const Move& m : moves) {
        if (m.from == g1) {
            g1Moves.push_back(move_to_uci(m));
        }
    }
    std::sort(g1Moves.begin(), g1Moves.end());
    CHECK(g1Moves.size() == 2);
    if (g1Moves.size() == 2) {
        CHECK(g1Moves[0] == "g1f3");
        CHECK(g1Moves[1] == "g1h3");
    }
}

TEST(pawn_double_push_only_from_start) {
    Board b = make_start_position();
    Move e2e4 = parse_uci_move(b, "e2e4");
    CHECK((e2e4.flags & kDoublePawn) != 0);

    Board b2 = make_move(b, e2e4);
    Move e7e5 = parse_uci_move(b2, "e7e5");
    Board b3 = make_move(b2, e7e5);

    // Also test a pawn on e3 (not on starting rank 2) cannot double push to e5.
    Board pawnOnE3 = parse_fen("4k3/8/8/8/8/4P3/8/4K3 w - - 0 1");
    std::vector<Move> moves = generate_legal(pawnOnE3);
    CHECK(has_uci_move(moves, "e3e4"));
    CHECK(!has_uci_move(moves, "e3e5"));
    (void)b3;
}

TEST(en_passant_capture_generated) {
    Board b = parse_fen("rnbqkbnr/ppp1pppp/8/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3");
    std::vector<Move> moves = generate_legal(b);
    bool found = false;
    for (const Move& m : moves) {
        if (move_to_uci(m) == "e5d6") {
            found = true;
            CHECK((m.flags & kEnPassant) != 0);
            CHECK((m.flags & kCapture) != 0);
        }
    }
    CHECK(found);
}

TEST(en_passant_removes_captured_pawn) {
    Board b = parse_fen("rnbqkbnr/ppp1pppp/8/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3");
    Move ep = parse_uci_move(b, "e5d6");
    Board after = make_move(b, ep);
    CHECK(after.squares[string_to_square("d5")] == Piece::None);
    CHECK(after.squares[string_to_square("d6")] == Piece::WP);
}

TEST(promotion_generates_four_moves) {
    Board b = parse_fen("8/P7/8/8/8/8/8/k6K w - - 0 1");
    std::vector<Move> moves = generate_legal(b);
    const int a7 = string_to_square("a7");
    const int a8 = string_to_square("a8");

    std::vector<std::string> promoMoves;
    for (const Move& m : moves) {
        if (m.from == a7 && m.to == a8) {
            promoMoves.push_back(move_to_uci(m));
            CHECK((m.flags & kPromotion) != 0);
        }
    }
    std::sort(promoMoves.begin(), promoMoves.end());
    CHECK(promoMoves.size() == 4);
    if (promoMoves.size() == 4) {
        CHECK(promoMoves[0] == "a7a8b");
        CHECK(promoMoves[1] == "a7a8n");
        CHECK(promoMoves[2] == "a7a8q");
        CHECK(promoMoves[3] == "a7a8r");
    }
}

TEST(castling_both_sides_available) {
    Board b = parse_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    std::vector<Move> moves = generate_legal(b);
    CHECK(has_uci_move(moves, "e1g1"));
    CHECK(has_uci_move(moves, "e1c1"));
}

TEST(castling_blocked_through_attacked_square) {
    Board b = parse_fen("r3k2r/8/8/8/8/8/5r2/R3K2R w KQkq - 0 1");
    std::vector<Move> moves = generate_legal(b);
    CHECK(!has_uci_move(moves, "e1g1"));
    CHECK(has_uci_move(moves, "e1c1"));
}

TEST(castling_right_removed_after_king_move) {
    Board b = parse_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    Board afterWhite = make_move(b, parse_uci_move(b, "e1e2"));
    Board afterBlack = make_move(afterWhite, parse_uci_move(afterWhite, "a8a7"));
    CHECK((afterBlack.castling & (WhiteKingside | WhiteQueenside)) == 0);
}

TEST(castling_right_removed_after_rook_move) {
    Board b = parse_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    Board after = make_move(b, parse_uci_move(b, "h1h2"));
    CHECK((after.castling & WhiteKingside) == 0);
    CHECK((after.castling & WhiteQueenside) != 0);
}

TEST(pinned_piece_cannot_leave_pin) {
    Board b = parse_fen("k3r3/8/8/8/8/8/4R3/4K3 w - - 0 1");
    std::vector<Move> moves = generate_legal(b);
    CHECK(moves.size() == 10);
}

TEST(checkmate_detected) {
    Board b = parse_fen("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3");
    CHECK(get_status(b) == GameStatus::Checkmate);
}

TEST(stalemate_detected) {
    Board b = parse_fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
    CHECK(get_status(b) == GameStatus::Stalemate);
}

TEST(fifty_move_flag) {
    Board b = parse_fen("4k3/8/8/8/8/8/8/4K3 w - - 100 80");
    CHECK(get_status(b) == GameStatus::FiftyMoveDraw);
}

TEST(make_move_does_not_change_original) {
    Board original = make_start_position();
    Move m = parse_uci_move(original, "e2e4");
    Board next = make_move(original, m);

    CHECK(original.squares[string_to_square("e2")] == Piece::WP);
    CHECK(original.squares[string_to_square("e4")] == Piece::None);
    CHECK(original.sideToMove == Color::White);
    CHECK(next.sideToMove == Color::Black);
}

TEST(uci_roundtrip) {
    Board b = make_start_position();
    std::vector<Move> legal = generate_legal(b);
    for (const Move& m : legal) {
        std::string uci = move_to_uci(m);
        Move parsed = parse_uci_move(b, uci);
        CHECK(parsed == m);
    }
}

// Entry point for the automated test suite.
int main(int argc, char* argv[]) {
    return chess_test::run_all_tests(argc, argv);
}
