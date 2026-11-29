#include "movegen.h"

#include "attacks.h"

namespace chess {

namespace {

// Appends the four promotion moves (Queen, Rook, Bishop, Knight) for a pawn reaching the last rank.
void add_promotions(std::vector<Move>& moves, uint8_t from, uint8_t to, Color side, uint8_t baseFlags) {
    const uint8_t flags = static_cast<uint8_t>(baseFlags | kPromotion);
    moves.push_back(Move{from, to, make_piece(side, PieceType::Queen),  flags});
    moves.push_back(Move{from, to, make_piece(side, PieceType::Rook),   flags});
    moves.push_back(Move{from, to, make_piece(side, PieceType::Bishop), flags});
    moves.push_back(Move{from, to, make_piece(side, PieceType::Knight), flags});
}

// TODO: verify horizontal pin edge case for en passant captures.
// Generates all pseudo-legal pawn moves from a given square.
void generate_pawn_moves(const Board& board, int sq, std::vector<Move>& moves) {
    const Color side = board.sideToMove;
    const int file = square_file(sq);
    const int rank = square_rank(sq);
    const int dir = (side == Color::White) ? 1 : -1;
    const int startRank = (side == Color::White) ? 1 : 6;
    const int promoRank = (side == Color::White) ? 7 : 0;
    const uint8_t from = static_cast<uint8_t>(sq);

    const int oneAheadRank = rank + dir;
    if (oneAheadRank < 0 || oneAheadRank >= 8) {
        return;
    }

    // 1. Forward pushes (single and double).
    const int oneAheadSq = make_square(file, oneAheadRank);
    if (is_empty(board.squares[oneAheadSq])) {
        if (oneAheadRank == promoRank) {
            add_promotions(moves, from, static_cast<uint8_t>(oneAheadSq), side, 0);
        } else {
            moves.push_back(Move{from, static_cast<uint8_t>(oneAheadSq), Piece::None, 0});

            if (rank == startRank) {
                const int twoAheadRank = rank + 2 * dir;
                const int twoAheadSq = make_square(file, twoAheadRank);
                if (is_empty(board.squares[twoAheadSq])) {
                    moves.push_back(Move{from, static_cast<uint8_t>(twoAheadSq), Piece::None, kDoublePawn});
                }
            }
        }
    }

    // 2. Diagonal captures (normal, promotion capture, and en passant).
    const int captureFiles[2] = {file - 1, file + 1};
    for (int i = 0; i < 2; ++i) {
        const int cf = captureFiles[i];
        if (cf < 0 || cf >= 8) {
            continue;
        }
        const int targetSq = make_square(cf, oneAheadRank);
        const Piece targetPiece = board.squares[targetSq];

        if (!is_empty(targetPiece) && piece_color(targetPiece) != side) {
            if (oneAheadRank == promoRank) {
                add_promotions(moves, from, static_cast<uint8_t>(targetSq), side, kCapture);
            } else {
                moves.push_back(Move{from, static_cast<uint8_t>(targetSq), Piece::None, kCapture});
            }
        } else if (targetSq == board.enPassantSquare && is_empty(targetPiece)) {
            moves.push_back(Move{from, static_cast<uint8_t>(targetSq), Piece::None,
                                 static_cast<uint8_t>(kCapture | kEnPassant)});
        }
    }
}

// Generates pseudo-legal single-step moves (used for knights and kings).
void generate_step_moves(const Board& board, int sq, const int offsets[][2], int count, std::vector<Move>& moves) {
    const Color side = board.sideToMove;
    const int file = square_file(sq);
    const int rank = square_rank(sq);
    const uint8_t from = static_cast<uint8_t>(sq);

    for (int i = 0; i < count; ++i) {
        const int f = file + offsets[i][0];
        const int r = rank + offsets[i][1];
        if (f < 0 || f >= 8 || r < 0 || r >= 8) {
            continue;
        }
        const int to = make_square(f, r);
        const Piece target = board.squares[to];
        if (is_empty(target)) {
            moves.push_back(Move{from, static_cast<uint8_t>(to), Piece::None, 0});
        } else if (piece_color(target) != side) {
            moves.push_back(Move{from, static_cast<uint8_t>(to), Piece::None, kCapture});
        }
    }
}

// Generates pseudo-legal sliding moves (used for bishops, rooks, and queens).
void generate_slider_moves(const Board& board, int sq, const int dirs[][2], int count, std::vector<Move>& moves) {
    const Color side = board.sideToMove;
    const int file = square_file(sq);
    const int rank = square_rank(sq);
    const uint8_t from = static_cast<uint8_t>(sq);

    for (int d = 0; d < count; ++d) {
        int f = file + dirs[d][0];
        int r = rank + dirs[d][1];
        while (f >= 0 && f < 8 && r >= 0 && r < 8) {
            const int to = make_square(f, r);
            const Piece target = board.squares[to];
            if (is_empty(target)) {
                moves.push_back(Move{from, static_cast<uint8_t>(to), Piece::None, 0});
            } else {
                if (piece_color(target) != side) {
                    moves.push_back(Move{from, static_cast<uint8_t>(to), Piece::None, kCapture});
                }
                break;  // Cannot slide past any piece.
            }
            f += dirs[d][0];
            r += dirs[d][1];
        }
    }
}

// Generates castling moves for the side to move when all castling conditions are met.
void generate_castling_moves(const Board& board, std::vector<Move>& moves) {
    const Color side = board.sideToMove;
    const Color enemy = opposite_color(side);

    if (side == Color::White) {
        // White kingside: e1 (4) -> g1 (6).
        if ((board.castling & WhiteKingside) != 0 &&
            board.squares[4] == Piece::WK &&
            board.squares[7] == Piece::WR &&
            is_empty(board.squares[5]) &&
            is_empty(board.squares[6]) &&
            !is_square_attacked(board, 4, enemy) &&
            !is_square_attacked(board, 5, enemy) &&
            !is_square_attacked(board, 6, enemy)) {
            moves.push_back(Move{4, 6, Piece::None, kCastle});
        }

        // White queenside: e1 (4) -> c1 (2).
        if ((board.castling & WhiteQueenside) != 0 &&
            board.squares[4] == Piece::WK &&
            board.squares[0] == Piece::WR &&
            is_empty(board.squares[1]) &&
            is_empty(board.squares[2]) &&
            is_empty(board.squares[3]) &&
            !is_square_attacked(board, 4, enemy) &&
            !is_square_attacked(board, 3, enemy) &&
            !is_square_attacked(board, 2, enemy)) {
            moves.push_back(Move{4, 2, Piece::None, kCastle});
        }
    } else {
        // Black kingside: e8 (60) -> g8 (62).
        if ((board.castling & BlackKingside) != 0 &&
            board.squares[60] == Piece::BK &&
            board.squares[63] == Piece::BR &&
            is_empty(board.squares[61]) &&
            is_empty(board.squares[62]) &&
            !is_square_attacked(board, 60, enemy) &&
            !is_square_attacked(board, 61, enemy) &&
            !is_square_attacked(board, 62, enemy)) {
            moves.push_back(Move{60, 62, Piece::None, kCastle});
        }

        // Black queenside: e8 (60) -> c8 (58).
        if ((board.castling & BlackQueenside) != 0 &&
            board.squares[60] == Piece::BK &&
            board.squares[56] == Piece::BR &&
            is_empty(board.squares[57]) &&
            is_empty(board.squares[58]) &&
            is_empty(board.squares[59]) &&
            !is_square_attacked(board, 60, enemy) &&
            !is_square_attacked(board, 59, enemy) &&
            !is_square_attacked(board, 58, enemy)) {
            moves.push_back(Move{60, 58, Piece::None, kCastle});
        }
    }
}

}  // namespace

// Generates all moves that follow piece movement rules without checking if the king is left in check.
std::vector<Move> generate_pseudo_legal(const Board& board) {
    static constexpr int kKnightOffsets[8][2] = {
        {-2, -1}, {-2, 1}, {-1, -2}, {-1, 2},
        { 1, -2}, { 1, 2}, { 2, -1}, { 2, 1}
    };
    static constexpr int kKingOffsets[8][2] = {
        {-1, -1}, {0, -1}, {1, -1},
        {-1,  0},          {1,  0},
        {-1,  1}, {0,  1}, {1,  1}
    };
    static constexpr int kDiagDirs[4][2] = {
        {-1, -1}, {-1, 1}, {1, -1}, {1, 1}
    };
    static constexpr int kStraightDirs[4][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}
    };

    std::vector<Move> moves;
    moves.reserve(64);

    for (int sq = 0; sq < 64; ++sq) {
        const Piece p = board.squares[sq];
        if (is_empty(p) || piece_color(p) != board.sideToMove) {
            continue;
        }

        switch (piece_type(p)) {
            case PieceType::Pawn:
                generate_pawn_moves(board, sq, moves);
                break;
            case PieceType::Knight:
                generate_step_moves(board, sq, kKnightOffsets, 8, moves);
                break;
            case PieceType::Bishop:
                generate_slider_moves(board, sq, kDiagDirs, 4, moves);
                break;
            case PieceType::Rook:
                generate_slider_moves(board, sq, kStraightDirs, 4, moves);
                break;
            case PieceType::Queen:
                generate_slider_moves(board, sq, kDiagDirs, 4, moves);
                generate_slider_moves(board, sq, kStraightDirs, 4, moves);
                break;
            case PieceType::King:
                generate_step_moves(board, sq, kKingOffsets, 8, moves);
                break;
            default:
                break;
        }
    }

    generate_castling_moves(board, moves);
    return moves;
}

// Generates all strictly legal moves for the side to move.
std::vector<Move> generate_legal(const Board& board) {
    std::vector<Move> pseudo = generate_pseudo_legal(board);
    std::vector<Move> legal;
    legal.reserve(pseudo.size());

    for (const Move& m : pseudo) {
        Board next = make_move(board, m);
        if (!is_in_check(next, board.sideToMove)) {
            legal.push_back(m);
        }
    }

    return legal;
}

// Returns the current game status (Ongoing, Checkmate, Stalemate, or FiftyMoveDraw).
GameStatus get_status(const Board& board) {
    std::vector<Move> legal = generate_legal(board);
    if (legal.empty()) {
        if (is_in_check(board, board.sideToMove)) {
            return GameStatus::Checkmate;
        }
        return GameStatus::Stalemate;
    }

    if (board.halfmoveClock >= 100) {
        return GameStatus::FiftyMoveDraw;
    }

    return GameStatus::Ongoing;
}

}  // namespace chess
