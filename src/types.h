#ifndef CHESS_TYPES_H
#define CHESS_TYPES_H

#include <cstdint>

namespace chess {

// Represents the two players in a chess game.
enum class Color : uint8_t {
    White,
    Black
};

// Represents the general kind of a chess piece, without its color.
enum class PieceType : uint8_t {
    None,
    Pawn,
    Knight,
    Bishop,
    Rook,
    Queen,
    King
};

// Represents a specific piece on the board (or None for an empty square).
// W = White, B = Black; P = Pawn, N = Knight, B = Bishop, R = Rook, Q = Queen, K = King.
enum Piece : uint8_t {
    None = 0,
    WP, WN, WB, WR, WQ, WK,
    BP, BN, BB, BR, BQ, BK
};

// Special square value used when there is no valid square (for example, no en passant target).
constexpr int kNoSquare = -1;

// Bitmask flags for castling rights stored in a single byte.
constexpr uint8_t WhiteKingside  = 1;
constexpr uint8_t WhiteQueenside = 2;
constexpr uint8_t BlackKingside  = 4;
constexpr uint8_t BlackQueenside = 8;

// Bitmask flags describing special properties of a move.
constexpr uint8_t kCapture    = 1;
constexpr uint8_t kDoublePawn = 2;
constexpr uint8_t kEnPassant  = 4;
constexpr uint8_t kCastle     = 8;
constexpr uint8_t kPromotion  = 16;

// Represents a single chess move from one square to another.
struct Move {
    uint8_t from = 0;
    uint8_t to = 0;
    Piece promotion = Piece::None;  // Piece::None unless this move is a pawn promotion.
    uint8_t flags = 0;

    // Compares two moves by checking their start square, end square, promotion piece, and flags.
    bool operator==(const Move& other) const {
        return from == other.from &&
               to == other.to &&
               promotion == other.promotion &&
               flags == other.flags;
    }

    // Returns true if two moves differ in any field.
    bool operator!=(const Move& other) const {
        return !(*this == other);
    }
};

// Returns true if the given square contains no piece.
inline bool is_empty(Piece p) {
    return p == Piece::None;
}

// Returns the color of a piece. Only call this on a non-empty piece.
inline Color piece_color(Piece p) {
    if (p >= Piece::WP && p <= Piece::WK) {
        return Color::White;
    }
    return Color::Black;
}

// Returns the piece type (Pawn, Knight, etc.) of a piece, or PieceType::None if empty.
inline PieceType piece_type(Piece p) {
    switch (p) {
        case Piece::WP: case Piece::BP: return PieceType::Pawn;
        case Piece::WN: case Piece::BN: return PieceType::Knight;
        case Piece::WB: case Piece::BB: return PieceType::Bishop;
        case Piece::WR: case Piece::BR: return PieceType::Rook;
        case Piece::WQ: case Piece::BQ: return PieceType::Queen;
        case Piece::WK: case Piece::BK: return PieceType::King;
        default:                        return PieceType::None;
    }
}

// Combines a color and a piece type into a single Piece value.
inline Piece make_piece(Color c, PieceType pt) {
    if (pt == PieceType::None) {
        return Piece::None;
    }
    int offset = static_cast<int>(pt);  // 1..6
    if (c == Color::White) {
        return static_cast<Piece>(offset);
    }
    return static_cast<Piece>(offset + 6);
}

// Returns the opposite color (White -> Black, Black -> White).
inline Color opposite_color(Color c) {
    return (c == Color::White) ? Color::Black : Color::White;
}

// Returns the file index (0 for 'a' through 7 for 'h') of a square 0..63.
inline int square_file(int sq) {
    return sq & 7;
}

// Returns the rank index (0 for rank 1 through 7 for rank 8) of a square 0..63.
inline int square_rank(int sq) {
    return sq >> 3;
}

// Converts a file (0..7) and rank (0..7) into a square index (0..63).
inline int make_square(int file, int rank) {
    return rank * 8 + file;
}

// Returns true if a square index is within the 0..63 range.
inline bool is_valid_square(int sq) {
    return sq >= 0 && sq < 64;
}

}  // namespace chess

#endif  // CHESS_TYPES_H
