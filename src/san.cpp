#include "san.h"

#include <stdexcept>
#include <vector>

#include "attacks.h"
#include "movegen.h"
#include "notation.h"

namespace chess {

namespace {

// Returns the uppercase SAN letter for a piece type, or '\0' for pawns.
char piece_san_letter(PieceType pt) {
    switch (pt) {
        case PieceType::Knight: return 'N';
        case PieceType::Bishop: return 'B';
        case PieceType::Rook:   return 'R';
        case PieceType::Queen:  return 'Q';
        case PieceType::King:   return 'K';
        default:                return '\0';
    }
}

// Removes any trailing '+' or '#' check/checkmate markers from a SAN string.
std::string strip_check_markers(const std::string& san) {
    std::string out = san;
    while (!out.empty() && (out.back() == '+' || out.back() == '#')) {
        out.pop_back();
    }
    return out;
}

}  // namespace

// Converts a legal move on the given board to Standard Algebraic Notation (e.g. "Nf3", "O-O", "Qh4#").
std::string move_to_san(const Board& board, const Move& move) {
    std::string san;

    if ((move.flags & kCastle) != 0) {
        const int toFile = square_file(move.to);
        san = (toFile == 6) ? "O-O" : "O-O-O";
    } else {
        const Piece moving = board.squares[move.from];
        const PieceType pt = piece_type(moving);
        const bool isCapture = (move.flags & kCapture) != 0;

        if (pt == PieceType::Pawn) {
            if (isCapture) {
                san += static_cast<char>('a' + square_file(move.from));
                san += 'x';
            }
            san += square_to_string(move.to);
            if ((move.flags & kPromotion) != 0) {
                san += '=';
                san += piece_san_letter(piece_type(move.promotion));
            }
        } else {
            san += piece_san_letter(pt);

            // Check if another legal move of the same piece type can reach the same target square.
            std::vector<Move> legal = generate_legal(board);
            bool needDisambig = false;
            bool sameFile = false;
            bool sameRank = false;

            const int fromFile = square_file(move.from);
            const int fromRank = square_rank(move.from);

            for (const Move& other : legal) {
                if (other.to == move.to && other.from != move.from &&
                    piece_type(board.squares[other.from]) == pt) {
                    needDisambig = true;
                    if (square_file(other.from) == fromFile) {
                        sameFile = true;
                    }
                    if (square_rank(other.from) == fromRank) {
                        sameRank = true;
                    }
                }
            }

            if (needDisambig) {
                if (!sameFile) {
                    san += static_cast<char>('a' + fromFile);
                } else if (!sameRank) {
                    san += static_cast<char>('1' + fromRank);
                } else {
                    san += static_cast<char>('a' + fromFile);
                    san += static_cast<char>('1' + fromRank);
                }
            }

            if (isCapture) {
                san += 'x';
            }
            san += square_to_string(move.to);
        }
    }

    // Add '+' for check or '#' for checkmate based on the resulting position.
    Board next = make_move(board, move);
    if (get_status(next) == GameStatus::Checkmate) {
        san += '#';
    } else if (is_in_check(next, next.sideToMove)) {
        san += '+';
    }

    return san;
}

// Finds the legal move on the given board matching a SAN string (ignoring trailing '+' or '#').
// Throws std::invalid_argument if no legal move matches.
Move parse_san(const Board& board, const std::string& san) {
    const std::string target = strip_check_markers(san);
    if (target.empty()) {
        throw std::invalid_argument("Invalid empty SAN move");
    }

    std::vector<Move> legal = generate_legal(board);
    for (const Move& m : legal) {
        if (strip_check_markers(move_to_san(board, m)) == target) {
            return m;
        }
    }

    throw std::invalid_argument("Illegal or invalid SAN move: '" + san + "'");
}

}  // namespace chess
