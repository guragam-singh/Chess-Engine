#include "uci.h"

#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "board.h"
#include "fen.h"
#include "notation.h"
#include "search.h"

namespace chess {

namespace {

// Splits a line into whitespace-separated tokens.
std::vector<std::string> split_tokens(const std::string& line) {
    std::istringstream iss(line);
    std::vector<std::string> tokens;
    std::string tok;
    while (iss >> tok) {
        tokens.push_back(tok);
    }
    return tokens;
}

// Parses a UCI "position" command and updates 'board' accordingly.
void handle_position(const std::vector<std::string>& tokens, Board& board, std::ostream& out) {
    if (tokens.size() < 2) {
        out << "info string invalid position command\n" << std::flush;
        return;
    }

    size_t idx = 1;
    Board nextBoard;

    if (tokens[idx] == "startpos") {
        nextBoard = make_start_position();
        ++idx;
    } else if (tokens[idx] == "fen") {
        ++idx;
        if (idx + 6 > tokens.size()) {
            out << "info string invalid fen in position command\n" << std::flush;
            return;
        }
        std::string fen = tokens[idx];
        for (size_t j = 1; j < 6; ++j) {
            fen += ' ';
            fen += tokens[idx + j];
        }
        idx += 6;
        try {
            nextBoard = parse_fen(fen);
        } catch (const std::exception& ex) {
            out << "info string " << ex.what() << "\n" << std::flush;
            return;
        }
    } else {
        out << "info string unknown position target: " << tokens[idx] << "\n" << std::flush;
        return;
    }

    board = nextBoard;
    if (idx < tokens.size() && tokens[idx] == "moves") {
        ++idx;
        for (; idx < tokens.size(); ++idx) {
            try {
                Move m = parse_uci_move(board, tokens[idx]);
                board = make_move(board, m);
            } catch (const std::exception&) {
                out << "info string illegal move " << tokens[idx] << "\n" << std::flush;
                break;
            }
        }
    }
}

// Parses a UCI "go" command, runs synchronous search, and writes info + bestmove.
void handle_go(const std::vector<std::string>& tokens,
               const Board& board,
               const Evaluator* activeEval,
               std::ostream& out) {
    SearchLimits limits;
    limits.max_depth = 64;
    limits.time_ms = 1000;
    limits.stop = nullptr;
    limits.evaluator = activeEval;

    bool hasWtime = false;
    bool hasBtime = false;
    int wtime = 0;
    int btime = 0;
    int winc = 0;
    int binc = 0;

    for (size_t i = 1; i < tokens.size(); ++i) {
        const std::string& t = tokens[i];
        if (t == "depth" && i + 1 < tokens.size()) {
            limits.max_depth = std::max(1, std::stoi(tokens[++i]));
            limits.time_ms = 600000;
        } else if (t == "movetime" && i + 1 < tokens.size()) {
            limits.max_depth = 64;
            limits.time_ms = std::max(1, std::stoi(tokens[++i]));
        } else if (t == "infinite") {
            limits.max_depth = 8;
            limits.time_ms = 5000;
        } else if (t == "wtime" && i + 1 < tokens.size()) {
            wtime = std::stoi(tokens[++i]);
            hasWtime = true;
        } else if (t == "btime" && i + 1 < tokens.size()) {
            btime = std::stoi(tokens[++i]);
            hasBtime = true;
        } else if (t == "winc" && i + 1 < tokens.size()) {
            winc = std::stoi(tokens[++i]);
        } else if (t == "binc" && i + 1 < tokens.size()) {
            binc = std::stoi(tokens[++i]);
        }
    }

    if (hasWtime || hasBtime) {
        const int sideTime = (board.sideToMove == Color::White) ? wtime : btime;
        const int sideInc = (board.sideToMove == Color::White) ? winc : binc;
        const int computed = sideTime / 30 + sideInc;
        limits.time_ms = std::max(50, std::min(computed, 60000));
        limits.max_depth = 64;
    }

    SearchResult res = find_best_move(board, limits);
    if (!res.has_move) {
        out << "bestmove 0000\n" << std::flush;
        return;
    }

    const int stmScore = (board.sideToMove == Color::White) ? res.score_cp : -res.score_cp;
    out << "info depth " << res.depth_reached;
    if (res.is_mate) {
        const int mateVal = (stmScore >= 0) ? res.mate_in : -res.mate_in;
        out << " score mate " << mateVal;
    } else {
        out << " score cp " << stmScore;
    }
    out << " nodes " << res.nodes << " pv";
    for (const Move& m : res.pv) {
        out << ' ' << move_to_uci(m);
    }
    out << "\n" << std::flush;

    out << "bestmove " << move_to_uci(res.best_move) << "\n" << std::flush;
}

}  // namespace

// Runs the Universal Chess Interface (UCI) loop with default hand-written evaluation.
int run_uci(std::istream& in, std::ostream& out) {
    HandwrittenEvaluator fallback;
    return run_uci(in, out, nullptr, &fallback, false);
}

// Runs the UCI loop with selectable network and hand-written evaluators via setoption.
int run_uci(std::istream& in,
            std::ostream& out,
            const Evaluator* networkEval,
            const Evaluator* handwrittenEval,
            bool defaultToNetwork) {
    HandwrittenEvaluator localHandwritten;
    const Evaluator* hwEval = (handwrittenEval != nullptr) ? handwrittenEval : &localHandwritten;
    const Evaluator* activeEval = (defaultToNetwork && networkEval != nullptr) ? networkEval : hwEval;
    if (defaultToNetwork && networkEval == nullptr) {
        out << "info string network not found, using hand-written evaluation\n" << std::flush;
    }

    Board board = make_start_position();
    std::string line;

    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::vector<std::string> tokens = split_tokens(line);
        if (tokens.empty()) {
            continue;
        }

        const std::string& cmd = tokens[0];
        if (cmd == "uci") {
            out << "id name EnboliK Chess 0.4\n" << std::flush;
            out << "id author EnboliK Studio\n" << std::flush;
            out << "option name Eval type combo default "
                << (defaultToNetwork ? "network" : "handwritten")
                << " var network var handwritten\n"
                << std::flush;
            out << "uciok\n" << std::flush;
        } else if (cmd == "isready") {
            out << "readyok\n" << std::flush;
        } else if (cmd == "ucinewgame") {
            board = make_start_position();
        } else if (cmd == "setoption") {
            if (tokens.size() == 5 && tokens[1] == "name" &&
                tokens[2] == "Eval" && tokens[3] == "value") {
                if (tokens[4] == "network") {
                    if (networkEval != nullptr) {
                        activeEval = networkEval;
                    } else {
                        out << "info string bad option\n" << std::flush;
                    }
                } else if (tokens[4] == "handwritten") {
                    activeEval = hwEval;
                } else {
                    out << "info string bad option\n" << std::flush;
                }
            } else {
                out << "info string bad option\n" << std::flush;
            }
        } else if (cmd == "position") {
            handle_position(tokens, board, out);
        } else if (cmd == "go") {
            handle_go(tokens, board, activeEval, out);
        } else if (cmd == "stop") {
            // Search inside "go" runs synchronously, so "stop" is accepted as a no-op.
        } else if (cmd == "quit") {
            return 0;
        } else {
            out << "info string unknown command: " << cmd << "\n" << std::flush;
        }
    }

    return 0;
}

}  // namespace chess
