#include "attacks.h"

namespace chess {

namespace {

// Checks whether a sliding piece (rook/bishop/queen) attacks 'square' along given ray directions.
bool is_attacked_by_slider(const Board& board, int file, int rank, Color byColor,
                           const int dirs[][2], int numDirs, PieceType targetType) {
    const Piece targetPiece = make_piece(byColor, targetType);
    const Piece queenPiece = make_piece(byColor, PieceType::Queen);

    for (int d = 0; d < numDirs; ++d) {
        int f = file + dirs[d][0];
        int r = rank + dirs[d][1];
        while (f >= 0 && f < 8 && r >= 0 && r < 8) {
            Piece p = board.squares[make_square(f, r)];
            if (!is_empty(p)) {
                if (p == targetPiece || p == queenPiece) {
                    return true;
                }
                break;  // Blocked by another piece.
            }
            f += dirs[d][0];
            r += dirs[d][1];
        }
    }
    return false;
}

}  // namespace

// Returns true if any piece belonging to 'byColor' attacks the given square (0..63).
bool is_square_attacked(const Board& board, int square, Color byColor) {
    if (!is_valid_square(square)) {
        return false;
    }

    const int file = square_file(square);
    const int rank = square_rank(square);

    // 1. Check pawn attacks.
    // A white pawn attacks one rank up, so look one rank down for an attacking white pawn.
    // A black pawn attacks one rank down, so look one rank up for an attacking black pawn.
    const int pawnRank = (byColor == Color::White) ? (rank - 1) : (rank + 1);
    const Piece attackerPawn = make_piece(byColor, PieceType::Pawn);
    if (pawnRank >= 0 && pawnRank < 8) {
        if (file - 1 >= 0 && board.squares[make_square(file - 1, pawnRank)] == attackerPawn) {
            return true;
        }
        if (file + 1 < 8 && board.squares[make_square(file + 1, pawnRank)] == attackerPawn) {
            return true;
        }
    }

    // 2. Check knight attacks (8 L-shaped jumps).
    static constexpr int kKnightOffsets[8][2] = {
        {-2, -1}, {-2, 1}, {-1, -2}, {-1, 2},
        { 1, -2}, { 1, 2}, { 2, -1}, { 2, 1}
    };
    const Piece attackerKnight = make_piece(byColor, PieceType::Knight);
    for (int i = 0; i < 8; ++i) {
        int f = file + kKnightOffsets[i][0];
        int r = rank + kKnightOffsets[i][1];
        if (f >= 0 && f < 8 && r >= 0 && r < 8) {
            if (board.squares[make_square(f, r)] == attackerKnight) {
                return true;
            }
        }
    }

    // 3. Check king attacks (8 adjacent squares).
    static constexpr int kKingOffsets[8][2] = {
        {-1, -1}, {0, -1}, {1, -1},
        {-1,  0},          {1,  0},
        {-1,  1}, {0,  1}, {1,  1}
    };
    const Piece attackerKing = make_piece(byColor, PieceType::King);
    for (int i = 0; i < 8; ++i) {
        int f = file + kKingOffsets[i][0];
        int r = rank + kKingOffsets[i][1];
        if (f >= 0 && f < 8 && r >= 0 && r < 8) {
            if (board.squares[make_square(f, r)] == attackerKing) {
                return true;
            }
        }
    }

    // 4. Check diagonal sliders (bishops and queens).
    static constexpr int kDiagDirs[4][2] = {
        {-1, -1}, {-1, 1}, {1, -1}, {1, 1}
    };
    if (is_attacked_by_slider(board, file, rank, byColor, kDiagDirs, 4, PieceType::Bishop)) {
        return true;
    }

    // 5. Check straight sliders (rooks and queens).
    static constexpr int kStraightDirs[4][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}
    };
    if (is_attacked_by_slider(board, file, rank, byColor, kStraightDirs, 4, PieceType::Rook)) {
        return true;
    }

    return false;
}

// Returns true if the king of the given color is currently under attack.
bool is_in_check(const Board& board, Color color) {
    const Piece kingPiece = make_piece(color, PieceType::King);
    for (int sq = 0; sq < 64; ++sq) {
        if (board.squares[sq] == kingPiece) {
            return is_square_attacked(board, sq, opposite_color(color));
        }
    }
    return false;
}

}  // namespace chess
