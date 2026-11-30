#include "test_framework.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "board.h"
#include "eval.h"
#include "evaluator.h"
#include "fen.h"
#include "nn_eval.h"
#include "notation.h"
#include "search.h"
#include "teach.h"

using namespace chess;

namespace {

std::string find_asset_file(const std::string& rel) {
    namespace fs = std::filesystem;
    if (fs::exists(rel)) {
        return rel;
    }
    const fs::path parent = fs::path("..") / rel;
    if (fs::exists(parent)) {
        return parent.string();
    }
    return rel;
}

}  // namespace

TEST(teach_consistency) {
    Board start = make_start_position();
    Move g1f3 = parse_uci_move(start, "g1f3");
    TeachResult res = analyze_move(start, g1f3, 4, 5000);

    if (res.played_cp_for_mover >= res.best_cp_for_mover) {
        CHECK(res.judgement == Judgement::Best);
    } else {
        CHECK(res.judgement == Judgement::Good ||
              res.judgement == Judgement::Inaccuracy ||
              res.judgement == Judgement::Mistake ||
              res.judgement == Judgement::Blunder);
    }
}

TEST(classify_zero_drop_is_best) {
    CHECK(classify_move(false, 0.0) == Judgement::Best);
    CHECK(classify_move(false, -0.05) == Judgement::Best);
}

TEST(net_loads) {
    const std::string path = find_asset_file("assets/nets/nnue_v1.bin");
    CHECK(std::filesystem::exists(path));
    NetEvaluator net(path);
    const Board start = make_start_position();
    const int score = net.evaluate_cp(start);
    CHECK(score >= -2000 && score <= 2000);
}

TEST(net_matches_reference) {
    const std::string netPath = find_asset_file("assets/nets/nnue_v1.bin");
    const std::string refPath = find_asset_file("assets/nets/reference_vectors.txt");
    NetEvaluator net(netPath);

    std::ifstream in(refPath);
    CHECK(static_cast<bool>(in));

    int count = 0;
    double maxDiff = 0.0;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        const size_t sepPos = line.find('|');
        CHECK(sepPos != std::string::npos);
        const std::string fen = line.substr(0, sepPos);
        const double expectedLogit = std::stod(line.substr(sepPos + 1));

        const Board b = parse_fen(fen);
        const double actualLogit = static_cast<double>(net.logit(b));
        const double diff = std::abs(actualLogit - expectedLogit);
        if (diff > maxDiff) {
            maxDiff = diff;
        }
        CHECK(diff < 1e-4);
        ++count;
    }
    CHECK(count == 1000);
    std::cout << "  [net_matches_reference] checked " << count
              << " vectors, max |diff| = " << maxDiff << '\n';
}

TEST(net_queen_up_is_positive) {
    NetEvaluator net(find_asset_file("assets/nets/nnue_v1.bin"));
    const std::string fen = "4k3/8/8/8/8/8/8/3QK3 w - - 0 1";
    Board b = parse_fen(fen);
    const int score = net.evaluate_cp(b);
    std::cout << "  [net_queen_up_is_positive] FEN=\"" << fen
              << "\" evaluate_cp=" << score << '\n';
    CHECK(score > 300);
}

TEST(net_start_is_small) {
    NetEvaluator net(find_asset_file("assets/nets/nnue_v1.bin"));
    Board start = make_start_position();
    const int score = net.evaluate_cp(start);
    CHECK(std::abs(score) <= 150);
}

TEST(search_mate_with_network) {
    NetEvaluator net(find_asset_file("assets/nets/nnue_v1.bin"));
    Board b = parse_fen("6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1");
    SearchLimits limits;
    limits.max_depth = 4;
    limits.time_ms = 2000;
    limits.evaluator = &net;
    SearchResult res = find_best_move(b, limits);

    CHECK(res.has_move);
    CHECK(move_to_uci(res.best_move) == "a1a8");
    CHECK(res.is_mate);
    CHECK(res.mate_in == 1);
}

TEST(handwritten_default_unchanged) {
    HandwrittenEvaluator hw;
    Board start = make_start_position();
    CHECK(hw.evaluate_cp(start) == evaluate(start));

    SearchLimits l1;
    l1.max_depth = 3;
    l1.time_ms = 0;
    SearchResult r1 = find_best_move(start, l1);

    SearchLimits l2;
    l2.max_depth = 3;
    l2.time_ms = 0;
    l2.evaluator = &hw;
    SearchResult r2 = find_best_move(start, l2);

    CHECK(r1.has_move);
    CHECK(r2.has_move);
    CHECK(r1.best_move == r2.best_move);
    CHECK(r1.score_cp == r2.score_cp);
}
