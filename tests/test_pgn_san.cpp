#include "test_framework.h"

#include <stdexcept>
#include <string>
#include <vector>

#include "board.h"
#include "fen.h"
#include "game.h"
#include "movegen.h"
#include "notation.h"
#include "pgn.h"
#include "san.h"

using namespace chess;

namespace {

// Helper that returns true if parse_san throws std::invalid_argument on the given input.
bool san_throws(const Board& board, const std::string& san) {
    try {
        (void)parse_san(board, san);
        return false;
    } catch (const std::invalid_argument&) {
        return true;
    }
}

}  // namespace

TEST(san_basic_and_disambiguation) {
    Board start = make_start_position();
    CHECK(move_to_san(start, parse_uci_move(start, "g1f3")) == "Nf3");
    CHECK(move_to_san(start, parse_uci_move(start, "e2e4")) == "e4");

    Board knights = parse_fen("4k3/8/8/8/8/5N2/8/1N2K3 w - - 0 1");
    CHECK(move_to_san(knights, parse_uci_move(knights, "b1d2")) == "Nbd2");
    CHECK(move_to_san(knights, parse_uci_move(knights, "f3d2")) == "Nfd2");
}

TEST(san_castling_and_promotion_check) {
    Board castleBoard = parse_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    CHECK(move_to_san(castleBoard, parse_uci_move(castleBoard, "e1g1")) == "O-O");
    CHECK(move_to_san(castleBoard, parse_uci_move(castleBoard, "e1c1")) == "O-O-O");

    Board promoBoard = parse_fen("8/P7/8/8/8/8/8/k6K w - - 0 1");
    CHECK(move_to_san(promoBoard, parse_uci_move(promoBoard, "a7a8q")) == "a8=Q+");
}

TEST(san_fools_mate_and_parse) {
    Board b = make_start_position();
    b = make_move(b, parse_uci_move(b, "f2f3"));
    b = make_move(b, parse_uci_move(b, "e7e5"));
    b = make_move(b, parse_uci_move(b, "g2g4"));

    Move mateMove = parse_uci_move(b, "d8h4");
    CHECK(move_to_san(b, mateMove) == "Qh4#");
    CHECK(parse_san(b, "Qh4") == mateMove);
    CHECK(parse_san(b, "Qh4#") == mateMove);
    CHECK(san_throws(b, "Qh5"));
    CHECK(san_throws(b, "e5"));
}

TEST(game_undo_redo_and_branch) {
    Game g = make_game(make_start_position());

    CHECK(play_move(g, parse_uci_move(current_board(g), "e2e4")));
    const std::string fenAfterE4 = to_fen(current_board(g));

    CHECK(play_move(g, parse_uci_move(current_board(g), "e7e5")));
    const std::string fenAfterE5 = to_fen(current_board(g));

    CHECK(play_move(g, parse_uci_move(current_board(g), "g1f3")));

    undo(g);
    undo(g);
    CHECK(to_fen(current_board(g)) == fenAfterE4);

    redo(g);
    CHECK(to_fen(current_board(g)) == fenAfterE5);

    // At current == 2 (after e7e5), g1f3 is in the redo branch; playing d2d4 discards it.
    CHECK(play_move(g, parse_uci_move(current_board(g), "d2d4")));
    CHECK(g.moves.size() == 3);
    CHECK(g.current == 3);
    CHECK(move_to_uci(g.moves.back()) == "d2d4");

    // Also verify undoing back to move 1 and playing a Black alternative gives size 2, current 2.
    undo(g);
    undo(g);
    CHECK(play_move(g, parse_uci_move(current_board(g), "d7d5")));
    CHECK(g.moves.size() == 2);
    CHECK(g.current == 2);
}

TEST(pgn_roundtrip) {
    Game g = make_game(make_start_position());
    const std::vector<std::string> uciMoves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5"};
    for (const std::string& uci : uciMoves) {
        CHECK(play_move(g, parse_uci_move(current_board(g), uci)));
    }

    const std::string expectedFen = to_fen(current_board(g));
    const std::string pgn = game_to_pgn(g, "*");
    Game parsed = pgn_to_game(pgn);

    CHECK(parsed.moves.size() == g.moves.size());
    for (size_t i = 0; i < g.moves.size() && i < parsed.moves.size(); ++i) {
        CHECK(parsed.moves[i] == g.moves[i]);
    }
    CHECK(to_fen(current_board(parsed)) == expectedFen);
}

TEST(pgn_fools_mate_and_comments) {
    const std::string foolsPgn =
        "[Event \"Test\"]\n"
        "[Result \"0-1\"]\n"
        "\n"
        "1. f3 e5 2. g4 Qh4# 0-1\n";
    Game fools = pgn_to_game(foolsPgn);
    CHECK(fools.moves.size() == 4);
    CHECK(get_status(current_board(fools)) == GameStatus::Checkmate);

    const std::string annotatedPgn =
        "1. e4 {good move} e5 $1 2. Nf3 (2. Bc4) Nc6 *\n";
    Game annotated = pgn_to_game(annotatedPgn);
    CHECK(annotated.moves.size() == 4);
}
