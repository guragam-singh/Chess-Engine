#include "notation.h"

#include <stdexcept>
#include <vector>

#include "movegen.h"

namespace chess {

// Converts a square index (0..63) to algebraic notation such as "e1".
std::string square_to_string(int square) {
    if (!is_valid_square(square)) {
        throw std::invalid_argument("Square index out of range");
    }
    char fileChar = static_cast<char>('a' + square_file(square));
    char rankChar = static_cast<char>('1' + square_rank(square));
    return std::string{fileChar, rankChar};
}

// Converts an algebraic square string such as "e1" to a square index (0..63).
// Throws std::invalid_argument if the string is not a valid square.
int string_to_square(const std::string& text) {
    if (text.size() != 2 || text[0] < 'a' || text[0] > 'h' || text[1] < '1' || text[1] > '8') {
        throw std::invalid_argument("Invalid square string: '" + text + "'");
    }
    int file = text[0] - 'a';
    int rank = text[1] - '1';
    return make_square(file, rank);
}

// Converts a Move to UCI notation (e.g. "e2e4" or "e7e8q").
std::string move_to_uci(const Move& move) {
    std::string uci = square_to_string(move.from) + square_to_string(move.to);
    if ((move.flags & kPromotion) != 0) {
        switch (piece_type(move.promotion)) {
            case PieceType::Queen:  uci += 'q'; break;
            case PieceType::Rook:   uci += 'r'; break;
            case PieceType::Bishop: uci += 'b'; break;
            case PieceType::Knight: uci += 'n'; break;
            default: break;
        }
    }
    return uci;
}

// Parses a UCI move string and returns the matching legal Move on the given board.
// Throws std::invalid_argument if no legal move matches.
Move parse_uci_move(const Board& board, const std::string& text) {
    std::vector<Move> legal = generate_legal(board);
    for (const Move& m : legal) {
        if (move_to_uci(m) == text) {
            return m;
        }
    }
    throw std::invalid_argument("Illegal or invalid UCI move: '" + text + "'");
}

}  // namespace chess
