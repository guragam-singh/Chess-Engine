#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "attacks.h"
#include "board.h"
#include "eval.h"
#include "evaluator.h"
#include "fen.h"
#include "game.h"
#include "movegen.h"
#include "nn_eval.h"
#include "notation.h"
#include "opponent.h"
#include "perft.h"
#include "pgn.h"
#include "search.h"
#include "teach.h"
#include "uci.h"

namespace {

// Converts a Piece into its single-character representation for printing ('.' for empty).
char piece_display_char(chess::Piece p) {
    switch (p) {
        case chess::Piece::WP: return 'P';
        case chess::Piece::WN: return 'N';
        case chess::Piece::WB: return 'B';
        case chess::Piece::WR: return 'R';
        case chess::Piece::WQ: return 'Q';
        case chess::Piece::WK: return 'K';
        case chess::Piece::BP: return 'p';
        case chess::Piece::BN: return 'n';
        case chess::Piece::BB: return 'b';
        case chess::Piece::BR: return 'r';
        case chess::Piece::BQ: return 'q';
        case chess::Piece::BK: return 'k';
        default:               return '.';
    }
}

// Formats the castling rights bitmask as a string (e.g., "KQkq" or "-").
std::string format_castling(uint8_t castling) {
    if (castling == 0) {
        return "-";
    }
    std::string out;
    if ((castling & chess::WhiteKingside) != 0)  out += 'K';
    if ((castling & chess::WhiteQueenside) != 0) out += 'Q';
    if ((castling & chess::BlackKingside) != 0)  out += 'k';
    if ((castling & chess::BlackQueenside) != 0) out += 'q';
    return out;
}

// Prints a short command-line usage guide to stderr.
void print_usage() {
    std::cerr << "Usage:\n"
              << "  chess_engine print \"<FEN>\"\n"
              << "  chess_engine moves \"<FEN>\"\n"
              << "  chess_engine perft <depth> \"<FEN>\"\n"
              << "  chess_engine divide <depth> \"<FEN>\"\n"
              << "  chess_engine status \"<FEN>\"\n"
              << "  chess_engine play-moves \"<FEN>\" <move1> <move2> ...\n"
              << "  chess_engine eval \"<FEN>\" [--eval network|handwritten]\n"
              << "  chess_engine eval-compare \"<FEN>\"\n"
              << "  chess_engine bestmove \"<FEN>\" <milliseconds> [--eval network|handwritten]\n"
              << "  chess_engine eval-batch [--eval network|handwritten]\n"
              << "  chess_engine search-batch <depth> [--eval network|handwritten]\n"
              << "  chess_engine ai-move \"<FEN>\" <level> <seed> [--eval network|handwritten]\n"
              << "  chess_engine teach \"<FEN>\" <uci_move> <level> [--eval network|handwritten]\n"
              << "  chess_engine match <levelA> <levelB> <games> <seed> [--eval network|handwritten]\n"
              << "  chess_engine uci\n";
}

constexpr bool kDefaultToNetwork = true;

// Locates assets/nets/nnue_v1.bin in the current working directory or next to the executable.
std::string resolve_net_path(const char* argv0) {
    namespace fs = std::filesystem;
    const fs::path relPath = fs::path("assets") / "nets" / "nnue_v1.bin";
    if (fs::exists(relPath)) {
        return relPath.string();
    }
    if (argv0 != nullptr) {
        const fs::path exePath(argv0);
        if (exePath.has_parent_path()) {
            const fs::path siblingPath = exePath.parent_path() / relPath;
            if (fs::exists(siblingPath)) {
                return siblingPath.string();
            }
        }
    }
    return "";
}

struct EvalContext {
    chess::HandwrittenEvaluator handwritten;
    std::unique_ptr<chess::NetEvaluator> network;
    const chess::Evaluator* active = &handwritten;
};

// Loads the requested evaluator ("auto", "network", or "handwritten"), falling back when allowed.
EvalContext load_eval_context(const std::string& mode, const char* argv0) {
    EvalContext ctx;
    const std::string netPath = resolve_net_path(argv0);

    if (mode == "handwritten") {
        ctx.active = &ctx.handwritten;
        return ctx;
    }

    if (mode == "network") {
        if (netPath.empty()) {
            throw std::runtime_error("network file assets/nets/nnue_v1.bin not found");
        }
        ctx.network = std::make_unique<chess::NetEvaluator>(netPath);
        ctx.active = ctx.network.get();
        return ctx;
    }

    // Auto mode: try loading network if available, and use default preference.
    if (!netPath.empty()) {
        try {
            ctx.network = std::make_unique<chess::NetEvaluator>(netPath);
        } catch (const std::exception&) {
            ctx.network.reset();
        }
    }
    if (kDefaultToNetwork) {
        if (ctx.network) {
            ctx.active = ctx.network.get();
        } else {
            std::cerr << "info string network not found, using hand-written evaluation\n";
            ctx.active = &ctx.handwritten;
        }
    } else {
        ctx.active = &ctx.handwritten;
    }
    return ctx;
}

// Parses a non-negative integer depth argument, throwing std::invalid_argument on failure.
int parse_depth(const std::string& text) {
    size_t pos = 0;
    int depth = std::stoi(text, &pos);
    if (pos != text.size() || depth < 0) {
        throw std::invalid_argument("Invalid depth: '" + text + "'");
    }
    return depth;
}

// Handles the "print" command: displays the 8x8 board and position metadata.
int cmd_print(const std::string& fen) {
    chess::Board board = chess::parse_fen(fen);
    for (int rank = 7; rank >= 0; --rank) {
        std::cout << (rank + 1) << "  ";
        for (int file = 0; file < 8; ++file) {
            chess::Piece p = board.squares[chess::make_square(file, rank)];
            std::cout << piece_display_char(p);
            if (file < 7) {
                std::cout << ' ';
            }
        }
        std::cout << '\n';
    }
    std::cout << "   a b c d e f g h\n";
    std::cout << "Side to move: " << (board.sideToMove == chess::Color::White ? "white" : "black") << '\n';
    std::cout << "Castling: " << format_castling(board.castling) << '\n';
    std::cout << "En passant: "
              << (board.enPassantSquare == chess::kNoSquare
                      ? "-"
                      : chess::square_to_string(board.enPassantSquare))
              << '\n';
    std::cout << "Halfmove clock: " << board.halfmoveClock << '\n';
    std::cout << "Fullmove number: " << board.fullmoveNumber << '\n';
    return 0;
}

// Handles the "moves" command: lists all legal moves in UCI notation and their total count.
int cmd_moves(const std::string& fen) {
    chess::Board board = chess::parse_fen(fen);
    std::vector<chess::Move> legal = chess::generate_legal(board);
    for (const chess::Move& m : legal) {
        std::cout << chess::move_to_uci(m) << '\n';
    }
    std::cout << "Total: " << legal.size() << '\n';
    return 0;
}

// Handles the "perft" command: counts leaf nodes at the given depth and prints elapsed time.
int cmd_perft(int depth, const std::string& fen) {
    chess::Board board = chess::parse_fen(fen);
    auto start = std::chrono::steady_clock::now();
    unsigned long long nodes = chess::perft(board, depth);
    auto end = std::chrono::steady_clock::now();
    auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    std::cout << "Nodes: " << nodes << '\n';
    std::cout << "Time: " << elapsedMs << " ms\n";
    return 0;
}

// Handles the "divide" command: prints perft counts for each legal first move.
int cmd_divide(int depth, const std::string& fen) {
    chess::Board board = chess::parse_fen(fen);
    auto entries = chess::divide(board, depth);
    unsigned long long total = 0;
    for (const auto& entry : entries) {
        std::cout << entry.first << ": " << entry.second << '\n';
        total += entry.second;
    }
    std::cout << "Total: " << total << '\n';
    return 0;
}

// Handles the "status" command: prints game status and whether the side to move is in check.
int cmd_status(const std::string& fen) {
    chess::Board board = chess::parse_fen(fen);
    chess::GameStatus status = chess::get_status(board);
    switch (status) {
        case chess::GameStatus::Ongoing:       std::cout << "Ongoing\n"; break;
        case chess::GameStatus::Checkmate:     std::cout << "Checkmate\n"; break;
        case chess::GameStatus::Stalemate:     std::cout << "Stalemate\n"; break;
        case chess::GameStatus::FiftyMoveDraw: std::cout << "FiftyMoveDraw\n"; break;
    }
    bool inCheck = chess::is_in_check(board, board.sideToMove);
    std::cout << "In check: " << (inCheck ? "yes" : "no") << '\n';
    return 0;
}

// Handles the "play-moves" command: applies each UCI move in sequence and prints the new FEN.
int cmd_play_moves(const std::string& fen, int argc, char* argv[], int firstMoveIdx) {
    chess::Board board = chess::parse_fen(fen);
    for (int i = firstMoveIdx; i < argc; ++i) {
        chess::Move move = chess::parse_uci_move(board, argv[i]);
        board = chess::make_move(board, move);
        std::cout << chess::to_fen(board) << '\n';
    }
    return 0;
}

// Handles the "eval" command: prints static score and White win percentage.
int cmd_eval(const std::string& fen, const chess::Evaluator& eval) {
    chess::Board board = chess::parse_fen(fen);
    const int cp = eval.evaluate_cp(board);
    const double wp = chess::win_percent(cp);
    std::cout << "Score: " << cp << " cp (White's view)\n";
    std::cout << std::fixed << std::setprecision(2)
              << "White win chance: " << wp << "%\n";
    return 0;
}

// Handles the "eval-compare" command: prints both hand-written and network scores side by side.
int cmd_eval_compare(const std::string& fen, const char* argv0) {
    chess::Board board = chess::parse_fen(fen);
    chess::HandwrittenEvaluator hw;
    const int hwCp = hw.evaluate_cp(board);
    const double hwWp = chess::win_percent(hwCp);

    const std::string netPath = resolve_net_path(argv0);
    if (netPath.empty()) {
        std::cout << "Handwritten: " << hwCp << " cp (White win "
                  << std::fixed << std::setprecision(2) << hwWp << "%)\n";
        std::cout << "Network:     unavailable (assets/nets/nnue_v1.bin not found)\n";
        return 1;
    }

    chess::NetEvaluator net(netPath);
    const int netCp = net.evaluate_cp(board);
    const double netWp = chess::win_percent(netCp);
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Handwritten: " << hwCp << " cp (White win " << hwWp << "%)\n";
    std::cout << "Network:     " << netCp << " cp (White win " << netWp << "%)\n";
    std::cout << "Diff (Net - Hand): " << (netCp - hwCp) << " cp\n";
    return 0;
}

// Handles the "bestmove" command: searches up to the given time limit and prints search info.
int cmd_bestmove(const std::string& fen, int timeMs, const chess::Evaluator* eval) {
    chess::Board board = chess::parse_fen(fen);
    chess::SearchLimits limits;
    limits.time_ms = timeMs;
    limits.evaluator = eval;
    chess::SearchResult res = chess::find_best_move(board, limits);

    if (!res.has_move) {
        std::cout << "No legal moves\n";
        return 1;
    }

    std::cout << "Best move: " << chess::move_to_uci(res.best_move) << '\n';
    std::cout << "Score: " << res.score_cp << " cp (White's view)\n";
    if (res.is_mate) {
        std::cout << "Mate: yes " << res.mate_in << '\n';
    } else {
        std::cout << "Mate: no\n";
    }
    std::cout << "Depth: " << res.depth_reached << '\n';
    std::cout << "Nodes: " << res.nodes << '\n';
    std::cout << "PV:";
    for (const chess::Move& m : res.pv) {
        std::cout << ' ' << chess::move_to_uci(m);
    }
    std::cout << '\n';
    return 0;
}

// Handles the "eval-batch" command: reads FEN lines from stdin and prints static centipawn scores.
int cmd_eval_batch(const chess::Evaluator& eval) {
    std::string line;
    while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        bool allSpace = true;
        for (char c : line) {
            if (c != ' ' && c != '\t') {
                allSpace = false;
                break;
            }
        }
        if (allSpace) {
            continue;
        }
        try {
            chess::Board board = chess::parse_fen(line);
            std::cout << eval.evaluate_cp(board) << '\n';
        } catch (const std::exception&) {
            std::cout << "ERROR\n";
        }
    }
    return 0;
}

// Handles the "search-batch" command: reads FEN lines from stdin and prints depth-limited scores.
int cmd_search_batch(int depth, const chess::Evaluator* eval) {
    std::string line;
    while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        bool allSpace = true;
        for (char c : line) {
            if (c != ' ' && c != '\t') {
                allSpace = false;
                break;
            }
        }
        if (allSpace) {
            continue;
        }
        try {
            chess::Board board = chess::parse_fen(line);
            chess::SearchLimits limits;
            limits.max_depth = depth;
            limits.time_ms = 60000;
            limits.evaluator = eval;
            chess::SearchResult res = chess::find_best_move(board, limits);
            if (!res.has_move) {
                std::cout << "NOMOVE\n";
            } else {
                std::cout << res.score_cp << '\n';
            }
        } catch (const std::exception&) {
            std::cout << "ERROR\n";
        }
    }
    return 0;
}

// Parses a non-negative unsigned int seed argument.
unsigned int parse_seed(const std::string& text) {
    size_t pos = 0;
    unsigned long val = std::stoul(text, &pos);
    if (pos != text.size()) {
        throw std::invalid_argument("Invalid seed: '" + text + "'");
    }
    return static_cast<unsigned int>(val);
}

// Handles the "ai-move" command: picks an AI move at the given level and seed.
int cmd_ai_move(const std::string& fen, int level, unsigned int seed, const chess::Evaluator* eval) {
    chess::Board board = chess::parse_fen(fen);
    chess::AiLevel cfg = chess::get_ai_level(level);
    chess::Move move = chess::choose_ai_move_custom(board, cfg, seed, 1000000000LL, nullptr, eval);
    std::cout << "Move: " << chess::move_to_uci(move) << '\n';
    return 0;
}

// Handles the "teach" command: analyzes a played move using the given AI level's settings.
int cmd_teach(const std::string& fen, const std::string& uciMove, int level, const chess::Evaluator* eval) {
    chess::Board board = chess::parse_fen(fen);
    chess::Move played = chess::parse_uci_move(board, uciMove);
    chess::AiLevel cfg = chess::get_ai_level(level);
    chess::TeachResult res = chess::analyze_move(board, played, cfg.max_depth, cfg.time_ms, nullptr, eval);

    std::cout << "Judgement: " << chess::judgement_name(res.judgement) << '\n';
    std::cout << "Played: " << chess::move_to_uci(res.played) << '\n';
    std::cout << "Best move: " << chess::move_to_uci(res.best_move) << '\n';
    std::cout << "Played score (mover's view): " << res.played_cp_for_mover << '\n';
    std::cout << "Best score (mover's view): " << res.best_cp_for_mover << '\n';
    std::cout << std::fixed << std::setprecision(3)
              << "Win chance drop: " << res.drop << '\n';
    std::cout << "Best line:";
    for (const chess::Move& m : res.best_pv) {
        std::cout << ' ' << chess::move_to_uci(m);
    }
    std::cout << '\n';
    return 0;
}

// Handles the "match" command: plays self-play games between two AI levels with alternating colors.
int cmd_match(int levelA, int levelB, int games, unsigned int baseSeed, const chess::Evaluator* eval) {
    namespace fs = std::filesystem;
    chess::AiLevel cfgA = chess::get_ai_level(levelA);
    chess::AiLevel cfgB = chess::get_ai_level(levelB);
    if (games < 1) {
        throw std::invalid_argument("Match games count must be at least 1");
    }

    fs::create_directories("saves");
    const fs::path pgnPath =
        fs::path("saves") / ("match_" + std::to_string(levelA) + "_" + std::to_string(levelB) + ".pgn");
    std::error_code ec;
    fs::remove(pgnPath, ec);

    int winsA = 0;
    int drawsA = 0;
    int lossesA = 0;

    for (int i = 0; i < games; ++i) {
        const bool aIsWhite = (i % 2 == 0);
        const int whiteLevel = aIsWhite ? levelA : levelB;
        const int blackLevel = aIsWhite ? levelB : levelA;
        const chess::AiLevel& whiteCfg = aIsWhite ? cfgA : cfgB;
        const chess::AiLevel& blackCfg = aIsWhite ? cfgB : cfgA;

        chess::Game game = chess::make_game(chess::make_start_position());
        std::string resultStr = "1/2-1/2";

        for (int ply = 0; ply < 120; ++ply) {
            const chess::Board& board = chess::current_board(game);
            const chess::GameStatus st = chess::get_status(board);
            if (st != chess::GameStatus::Ongoing) {
                if (st == chess::GameStatus::Checkmate) {
                    resultStr = (board.sideToMove == chess::Color::White) ? "0-1" : "1-0";
                } else {
                    resultStr = "1/2-1/2";
                }
                break;
            }

            const chess::AiLevel& activeCfg =
                (board.sideToMove == chess::Color::White) ? whiteCfg : blackCfg;
            const chess::Move chosen = chess::choose_ai_move_custom(
                board, activeCfg, baseSeed + static_cast<unsigned int>(ply), 1000000000LL, nullptr, eval);
            chess::play_move(game, chosen);
        }

        // Check final board status if the 120th ply ended in checkmate/draw.
        const chess::Board& endBoard = chess::current_board(game);
        const chess::GameStatus finalSt = chess::get_status(endBoard);
        if (finalSt == chess::GameStatus::Checkmate) {
            resultStr = (endBoard.sideToMove == chess::Color::White) ? "0-1" : "1-0";
        }

        if (resultStr == "1-0") {
            if (aIsWhite) ++winsA; else ++lossesA;
        } else if (resultStr == "0-1") {
            if (aIsWhite) ++lossesA; else ++winsA;
        } else {
            ++drawsA;
        }

        const std::string pgn = chess::game_to_pgn(
            game,
            resultStr,
            "Engine match",
            "EnboliK AI Level " + std::to_string(whiteLevel),
            "EnboliK AI Level " + std::to_string(blackLevel),
            "local",
            std::to_string(i + 1));
        std::ofstream out(pgnPath, std::ios::app | std::ios::binary);
        if (out) {
            out << pgn << '\n';
        }

        std::cout << "Game " << i << ": White=" << whiteLevel
                  << " Black=" << blackLevel
                  << " Result=" << resultStr << '\n' << std::flush;
    }

    const int winsB = lossesA;
    const int drawsB = drawsA;
    const int lossesB = winsA;
    const double scoreA = static_cast<double>(winsA) + 0.5 * static_cast<double>(drawsA);
    const double scoreB = static_cast<double>(winsB) + 0.5 * static_cast<double>(drawsB);

    std::cout << std::fixed << std::setprecision(1);
    std::cout << "Level " << levelA << ": wins " << winsA << ", draws " << drawsA
              << ", losses " << lossesA << ", score " << scoreA << '\n';
    std::cout << "Level " << levelB << ": wins " << winsB << ", draws " << drawsB
              << ", losses " << lossesB << ", score " << scoreB << '\n';
    return 0;
}

}  // namespace

// Entry point for the chess_engine command-line tool.
int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage();
        return 1;
    }

    const std::string command = argv[1];

    try {
        if (command == "print") {
            if (argc != 3) {
                print_usage();
                return 1;
            }
            return cmd_print(argv[2]);
        }
        if (command == "moves") {
            if (argc != 3) {
                print_usage();
                return 1;
            }
            return cmd_moves(argv[2]);
        }
        if (command == "perft") {
            if (argc != 4) {
                print_usage();
                return 1;
            }
            return cmd_perft(parse_depth(argv[2]), argv[3]);
        }
        if (command == "divide") {
            if (argc != 4) {
                print_usage();
                return 1;
            }
            return cmd_divide(parse_depth(argv[2]), argv[3]);
        }
        if (command == "status") {
            if (argc != 3) {
                print_usage();
                return 1;
            }
            return cmd_status(argv[2]);
        }
        if (command == "play-moves") {
            if (argc < 3) {
                print_usage();
                return 1;
            }
            return cmd_play_moves(argv[2], argc, argv, 3);
        }
        if (command == "eval-compare") {
            if (argc != 3) {
                print_usage();
                return 1;
            }
            return cmd_eval_compare(argv[2], argv[0]);
        }

        // Commands that accept optional trailing "--eval network|handwritten".
        std::string evalMode = "auto";
        int effectiveArgc = argc;
        if (argc >= 4 && std::string(argv[argc - 2]) == "--eval") {
            evalMode = argv[argc - 1];
            if (evalMode != "network" && evalMode != "handwritten") {
                print_usage();
                return 1;
            }
            effectiveArgc = argc - 2;
        }

        if (command == "eval") {
            if (effectiveArgc != 3) {
                print_usage();
                return 1;
            }
            EvalContext ctx = load_eval_context(evalMode, argv[0]);
            return cmd_eval(argv[2], *ctx.active);
        }
        if (command == "bestmove") {
            if (effectiveArgc != 4) {
                print_usage();
                return 1;
            }
            EvalContext ctx = load_eval_context(evalMode, argv[0]);
            return cmd_bestmove(argv[2], parse_depth(argv[3]), ctx.active);
        }
        if (command == "eval-batch") {
            if (effectiveArgc != 2) {
                print_usage();
                return 1;
            }
            EvalContext ctx = load_eval_context(evalMode, argv[0]);
            return cmd_eval_batch(*ctx.active);
        }
        if (command == "search-batch") {
            if (effectiveArgc != 3) {
                print_usage();
                return 1;
            }
            EvalContext ctx = load_eval_context(evalMode, argv[0]);
            return cmd_search_batch(parse_depth(argv[2]), ctx.active);
        }
        if (command == "ai-move") {
            if (effectiveArgc != 5) {
                print_usage();
                return 1;
            }
            EvalContext ctx = load_eval_context(evalMode, argv[0]);
            return cmd_ai_move(argv[2], parse_depth(argv[3]), parse_seed(argv[4]), ctx.active);
        }
        if (command == "teach") {
            if (effectiveArgc != 5) {
                print_usage();
                return 1;
            }
            EvalContext ctx = load_eval_context(evalMode, argv[0]);
            return cmd_teach(argv[2], argv[3], parse_depth(argv[4]), ctx.active);
        }
        if (command == "match") {
            if (effectiveArgc != 6) {
                print_usage();
                return 1;
            }
            EvalContext ctx = load_eval_context(evalMode, argv[0]);
            return cmd_match(parse_depth(argv[2]), parse_depth(argv[3]),
                             parse_depth(argv[4]), parse_seed(argv[5]), ctx.active);
        }
        if (command == "uci") {
            if (argc != 2) {
                print_usage();
                return 1;
            }
            chess::HandwrittenEvaluator hw;
            std::unique_ptr<chess::NetEvaluator> net;
            const std::string netPath = resolve_net_path(argv[0]);
            if (!netPath.empty()) {
                try {
                    net = std::make_unique<chess::NetEvaluator>(netPath);
                } catch (const std::exception&) {
                    net.reset();
                }
            }
            return chess::run_uci(std::cin, std::cout, net.get(), &hw, kDefaultToNetwork);
        }

        print_usage();
        return 1;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << '\n';
        return 1;
    }
}
