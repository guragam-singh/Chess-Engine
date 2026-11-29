#include "test_framework.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "board.h"
#include "clock.h"
#include "fen.h"
#include "movegen.h"
#include "notation.h"
#include "opponent.h"
#include "search.h"
#include "teach.h"
#include "uci.h"

using namespace chess;

namespace {

// Helper that returns true if get_ai_level(level) throws std::invalid_argument.
bool level_throws(int level) {
    try {
        (void)get_ai_level(level);
        return false;
    } catch (const std::invalid_argument&) {
        return true;
    }
}

// Helper that returns true if 'move' appears in 'legal'.
bool is_move_in_list(const std::vector<Move>& legal, const Move& move) {
    for (const Move& m : legal) {
        if (m == move) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST(clock_charge_and_increment) {
    ClockState c1 = make_clock(60000, 0);
    charge_clock(c1, Color::White, 1000);
    CHECK(c1.white_ms == 59000);
    CHECK(c1.black_ms == 60000);

    ClockState c2 = make_clock(180000, 2000);
    charge_clock(c2, Color::White, 500);
    CHECK(c2.white_ms == 181500);

    ClockState cNone = make_clock_none();
    charge_clock(cNone, Color::White, 1000);
    CHECK(!cNone.enabled);
    CHECK(cNone.white_ms == 0);
}

TEST(clock_flag) {
    ClockState c = make_clock(100, 0);
    charge_clock(c, Color::Black, 100);
    CHECK(is_flagged(c, Color::Black));
    CHECK(!is_flagged(c, Color::White));

    ClockState cNone = make_clock_none();
    charge_clock(cNone, Color::Black, 1000);
    CHECK(!is_flagged(cNone, Color::Black));
    CHECK(!is_flagged(cNone, Color::White));
}

TEST(level_table) {
    struct ExpectedRow {
        int level;
        int depth;
        int time_ms;
        double blunder_prob;
        int max_loss_cp;
    };
    const ExpectedRow expected[8] = {
        {1, 1,  200, 0.40, 300},
        {2, 2,  300, 0.30, 250},
        {3, 3,  500, 0.20, 200},
        {4, 4,  800, 0.15, 150},
        {5, 5, 1000, 0.10, 120},
        {6, 6, 1500, 0.05,  80},
        {7, 7, 2000, 0.02,  40},
        {8, 8, 3000, 0.00,   0}
    };

    for (int i = 0; i < 8; ++i) {
        AiLevel lv = get_ai_level(i + 1);
        CHECK(lv.level == expected[i].level);
        CHECK(lv.max_depth == expected[i].depth);
        CHECK(lv.time_ms == expected[i].time_ms);
        CHECK(std::abs(lv.blunder_prob - expected[i].blunder_prob) < 1e-12);
        CHECK(lv.max_loss_cp == expected[i].max_loss_cp);
    }

    CHECK(level_throws(0));
    CHECK(level_throws(9));

    for (int i = 1; i < 8; ++i) {
        AiLevel prev = get_ai_level(i);
        AiLevel curr = get_ai_level(i + 1);
        CHECK(curr.max_depth > prev.max_depth);
        CHECK(curr.blunder_prob <= prev.blunder_prob);
    }
    CHECK(std::abs(get_ai_level(8).blunder_prob) < 1e-12);
}

TEST(root_scores_match_best) {
    Board start = make_start_position();
    std::vector<RootMove> roots = score_root_moves(start, 3);
    std::vector<Move> legal = generate_legal(start);

    CHECK(roots.size() == legal.size());
    CHECK(roots.size() == 20);

    for (size_t i = 1; i < roots.size(); ++i) {
        CHECK(roots[i - 1].score_for_mover >= roots[i].score_for_mover);
    }

    SearchLimits limits;
    limits.max_depth = 3;
    limits.time_ms = 0;
    SearchResult best = find_best_move(start, limits);
    CHECK(best.has_move);

    const int bestMoverScore = (start.sideToMove == Color::White) ? best.score_cp : -best.score_cp;
    CHECK(roots[0].score_for_mover == bestMoverScore);
}

TEST(classify_thresholds) {
    CHECK(classify_move(false, 0.05) == Judgement::Good);
    CHECK(classify_move(false, 0.15) == Judgement::Inaccuracy);
    CHECK(classify_move(false, 0.25) == Judgement::Mistake);
    CHECK(classify_move(false, 0.35) == Judgement::Blunder);
    CHECK(classify_move(true, 0.35) == Judgement::Best);
}

TEST(teach_best_is_best) {
    Board start = make_start_position();
    SearchLimits limits;
    limits.max_depth = 3;
    limits.time_ms = 60000;
    SearchResult best = find_best_move(start, limits);
    CHECK(best.has_move);

    TeachResult res = analyze_move(start, best.best_move, 3, 60000);
    CHECK(res.judgement == Judgement::Best);
}

TEST(teach_hanging_queen_blunder) {
    Board b = parse_fen("4k3/3r4/8/8/8/8/8/3QK3 w - - 0 1");
    Move blunder = parse_uci_move(b, "d1d2");
    TeachResult res = analyze_move(b, blunder, 3, 5000);
    CHECK(res.judgement == Judgement::Blunder);
    CHECK(res.best_move != blunder);
}

TEST(ai_level8_mate_in_one) {
    Board b = parse_fen("6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1");
    AiLevel cfg = get_ai_level(8);
    cfg.time_ms = 60000;
    Move m = choose_ai_move_custom(b, cfg, 1, 1000000000LL);
    CHECK(move_to_uci(m) == "a1a8");
}

TEST(ai_levels_return_legal) {
    Board start = make_start_position();
    std::vector<Move> legal = generate_legal(start);

    for (int lv = 1; lv <= 8; ++lv) {
        AiLevel cfg = get_ai_level(lv);
        cfg.time_ms = 2000;
        Move m = choose_ai_move_custom(start, cfg, 100 + static_cast<unsigned int>(lv), 1000000000LL);
        CHECK(is_move_in_list(legal, m));
    }

    AiLevel lv1 = get_ai_level(1);
    lv1.time_ms = 2000;
    for (unsigned int seed = 1; seed <= 5; ++seed) {
        Move m = choose_ai_move_custom(start, lv1, seed, 1000000000LL);
        CHECK(is_move_in_list(legal, m));
    }
}

TEST(ai_seed_reproducible) {
    Board start = make_start_position();
    AiLevel cfg{3, 3, 60000, 0.5, 200};
    Move m1 = choose_ai_move_custom(start, cfg, 42, 1000000000LL);
    Move m2 = choose_ai_move_custom(start, cfg, 42, 1000000000LL);
    CHECK(m1 == m2);
}

TEST(uci_handshake) {
    std::istringstream in("uci\nisready\nquit\n");
    std::ostringstream out;
    int rc = run_uci(in, out);
    CHECK(rc == 0);

    const std::string output = out.str();
    const size_t posUciok = output.find("uciok");
    const size_t posReadyok = output.find("readyok");
    CHECK(posUciok != std::string::npos);
    CHECK(posReadyok != std::string::npos);
    CHECK(posUciok < posReadyok);
}

TEST(uci_mate_in_one) {
    std::istringstream in("position fen 6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1\ngo depth 2\nquit\n");
    std::ostringstream out;
    int rc = run_uci(in, out);
    CHECK(rc == 0);

    const std::string output = out.str();
    CHECK(output.find("score mate 1") != std::string::npos);
    CHECK(output.find("bestmove a1a8") != std::string::npos);
}

TEST(uci_startpos_moves) {
    std::istringstream in("position startpos moves e2e4 e7e5\ngo depth 1\nquit\n");
    std::ostringstream out;
    int rc = run_uci(in, out);
    CHECK(rc == 0);

    Board b = make_start_position();
    b = make_move(b, parse_uci_move(b, "e2e4"));
    b = make_move(b, parse_uci_move(b, "e7e5"));
    std::vector<Move> legal = generate_legal(b);

    std::istringstream outLines(out.str());
    std::string line;
    std::string bestUci;
    while (std::getline(outLines, line)) {
        if (line.rfind("bestmove ", 0) == 0) {
            bestUci = line.substr(9);
        }
    }
    CHECK(!bestUci.empty());
    if (!bestUci.empty()) {
        Move parsed = parse_uci_move(b, bestUci);
        CHECK(is_move_in_list(legal, parsed));
    }
}
