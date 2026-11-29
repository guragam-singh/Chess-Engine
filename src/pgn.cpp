#include "pgn.h"

#include <cctype>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "fen.h"
#include "san.h"

namespace chess {

namespace {

// Returns true if the token is a standard PGN game termination marker.
bool is_result_token(const std::string& tok) {
    return tok == "1-0" || tok == "0-1" || tok == "1/2-1/2" || tok == "*";
}

// Removes leading move number prefixes such as "1." or "12..." from a token.
// Returns false if the token is purely a move number (with nothing left after stripping).
bool extract_san_from_token(const std::string& tok, std::string& outSan) {
    size_t i = 0;
    while (i < tok.size() && std::isdigit(static_cast<unsigned char>(tok[i]))) {
        ++i;
    }
    if (i > 0) {
        size_t dots = 0;
        while (i < tok.size() && tok[i] == '.') {
            ++i;
            ++dots;
        }
        if (dots > 0) {
            if (i == tok.size()) {
                return false;  // Token was only a move number like "1." or "1..."
            }
            outSan = tok.substr(i);
            return true;
        }
    }
    outSan = tok;
    return true;
}

}  // namespace

// Exports a Game (up to its current position) as a formatted PGN string.
std::string game_to_pgn(const Game& game, const std::string& result) {
    return game_to_pgn(game, result, "Casual Game", "?", "?", "?", "-");
}

// Exports a Game as PGN with custom Event, Site, Round, White, and Black header tags.
std::string game_to_pgn(const Game& game,
                        const std::string& result,
                        const std::string& eventName,
                        const std::string& whiteName,
                        const std::string& blackName,
                        const std::string& siteName,
                        const std::string& roundName) {
    std::ostringstream out;
    out << "[Event \"" << eventName << "\"]\n";
    out << "[Site \"" << siteName << "\"]\n";
    out << "[Date \"????.??.??\"]\n";
    out << "[Round \"" << roundName << "\"]\n";
    out << "[White \"" << whiteName << "\"]\n";
    out << "[Black \"" << blackName << "\"]\n";
    out << "[Result \"" << result << "\"]\n";

    const std::string startFen = to_fen(game.boards[0]);
    const std::string standardFen = to_fen(make_start_position());
    if (startFen != standardFen) {
        out << "[SetUp \"1\"]\n";
        out << "[FEN \"" << startFen << "\"]\n";
    }
    out << "\n";

    std::vector<std::string> tokens;
    for (size_t i = 0; i < game.current; ++i) {
        const Board& b = game.boards[i];
        const Move& m = game.moves[i];
        if (b.sideToMove == Color::White) {
            tokens.push_back(std::to_string(b.fullmoveNumber) + ".");
        } else if (i == 0) {
            tokens.push_back(std::to_string(b.fullmoveNumber) + "...");
        }
        tokens.push_back(move_to_san(b, m));
    }
    tokens.push_back(result);

    // Wrap movetext lines so no line exceeds 80 columns.
    std::string line;
    for (const std::string& tok : tokens) {
        if (line.empty()) {
            line = tok;
        } else if (line.size() + 1 + tok.size() <= 80) {
            line += ' ';
            line += tok;
        } else {
            out << line << '\n';
            line = tok;
        }
    }
    if (!line.empty()) {
        out << line << '\n';
    }

    return out.str();
}

// Parses a PGN string into a Game, validating every move against the chess rules.
// Throws std::invalid_argument if tags or SAN moves are invalid.
Game pgn_to_game(const std::string& pgn) {
    std::string fenTagValue;
    bool hasFenTag = false;
    std::vector<std::string> moveTokens;

    const size_t n = pgn.size();
    size_t i = 0;

    while (i < n) {
        const char c = pgn[i];

        // Skip whitespace.
        if (std::isspace(static_cast<unsigned char>(c))) {
            ++i;
            continue;
        }

        // Skip ';' line comments.
        if (c == ';') {
            while (i < n && pgn[i] != '\n') {
                ++i;
            }
            continue;
        }

        // Skip '{ ... }' block comments.
        if (c == '{') {
            ++i;
            while (i < n && pgn[i] != '}') {
                ++i;
            }
            if (i < n) {
                ++i;
            }
            continue;
        }

        // Skip '( ... )' variations (including nested variations and comments inside them).
        if (c == '(') {
            int depth = 1;
            ++i;
            while (i < n && depth > 0) {
                if (pgn[i] == '{') {
                    ++i;
                    while (i < n && pgn[i] != '}') {
                        ++i;
                    }
                } else if (pgn[i] == ';') {
                    while (i < n && pgn[i] != '\n') {
                        ++i;
                    }
                } else if (pgn[i] == '(') {
                    ++depth;
                } else if (pgn[i] == ')') {
                    --depth;
                }
                if (i < n) {
                    ++i;
                }
            }
            continue;
        }

        // Parse tag pair '[Key "Value"]'.
        if (c == '[') {
            ++i;
            while (i < n && std::isspace(static_cast<unsigned char>(pgn[i]))) {
                ++i;
            }
            size_t keyStart = i;
            while (i < n && !std::isspace(static_cast<unsigned char>(pgn[i])) && pgn[i] != ']') {
                ++i;
            }
            std::string key = pgn.substr(keyStart, i - keyStart);

            while (i < n && pgn[i] != '"' && pgn[i] != ']') {
                ++i;
            }
            std::string value;
            if (i < n && pgn[i] == '"') {
                ++i;
                while (i < n && pgn[i] != '"') {
                    if (pgn[i] == '\\' && i + 1 < n) {
                        ++i;
                    }
                    value += pgn[i];
                    ++i;
                }
                if (i < n && pgn[i] == '"') {
                    ++i;
                }
            }
            while (i < n && pgn[i] != ']') {
                ++i;
            }
            if (i < n && pgn[i] == ']') {
                ++i;
            }
            if (key == "FEN") {
                fenTagValue = value;
                hasFenTag = true;
            }
            continue;
        }

        // Skip NAG symbols like '$1'.
        if (c == '$') {
            ++i;
            while (i < n && std::isdigit(static_cast<unsigned char>(pgn[i]))) {
                ++i;
            }
            continue;
        }

        // Read a movetext token up to whitespace or delimiter.
        size_t tokStart = i;
        while (i < n && !std::isspace(static_cast<unsigned char>(pgn[i])) &&
               pgn[i] != '{' && pgn[i] != '}' && pgn[i] != '(' && pgn[i] != ')' &&
               pgn[i] != ';' && pgn[i] != '[' && pgn[i] != ']') {
            ++i;
        }
        std::string tok = pgn.substr(tokStart, i - tokStart);
        if (!tok.empty()) {
            moveTokens.push_back(tok);
        }
    }

    Board start = hasFenTag ? parse_fen(fenTagValue) : make_start_position();
    Game game = make_game(start);

    for (const std::string& tok : moveTokens) {
        if (is_result_token(tok)) {
            break;
        }

        std::string san;
        if (!extract_san_from_token(tok, san)) {
            continue;  // Move number like "1." or "1..."
        }

        const int moveNum = current_board(game).fullmoveNumber;
        try {
            Move m = parse_san(current_board(game), san);
            play_move(game, m);
        } catch (const std::exception&) {
            throw std::invalid_argument(
                "Invalid PGN move '" + san + "' at move " + std::to_string(moveNum));
        }
    }

    return game;
}

}  // namespace chess
