#include "board.h"

namespace chess {

// Square indices used for castling updates and setup.
constexpr int kSqA1 = 0;
constexpr int kSqC1 = 2;
constexpr int kSqD1 = 3;
constexpr int kSqE1 = 4;
constexpr int kSqF1 = 5;
constexpr int kSqG1 = 6;
constexpr int kSqH1 = 7;

constexpr int kSqA8 = 56;
constexpr int kSqC8 = 58;
constexpr int kSqD8 = 59;
constexpr int kSqE8 = 60;
constexpr int kSqF8 = 61;
constexpr int kSqG8 = 62;
constexpr int kSqH8 = 63;

// Creates and returns a Board set up in the standard chess starting position.
Board make_start_position() {
    Board board;
    for (int i = 0; i < 64; ++i) {
        board.squares[i] = Piece::None;
    }

    // Rank 1: White back rank.
    board.squares[0] = Piece::WR;
    board.squares[1] = Piece::WN;
    board.squares[2] = Piece::WB;
    board.squares[3] = Piece::WQ;
    board.squares[4] = Piece::WK;
    board.squares[5] = Piece::WB;
    board.squares[6] = Piece::WN;
    board.squares[7] = Piece::WR;

    // Rank 2: White pawns.
    for (int file = 0; file < 8; ++file) {
        board.squares[make_square(file, 1)] = Piece::WP;
    }

    // Rank 7: Black pawns.
    for (int file = 0; file < 8; ++file) {
        board.squares[make_square(file, 6)] = Piece::BP;
    }

    // Rank 8: Black back rank.
    board.squares[56] = Piece::BR;
    board.squares[57] = Piece::BN;
    board.squares[58] = Piece::BB;
    board.squares[59] = Piece::BQ;
    board.squares[60] = Piece::BK;
    board.squares[61] = Piece::BB;
    board.squares[62] = Piece::BN;
    board.squares[63] = Piece::BR;

    board.sideToMove = Color::White;
    board.castling = WhiteKingside | WhiteQueenside | BlackKingside | BlackQueenside;
    board.enPassantSquare = kNoSquare;
    board.halfmoveClock = 0;
    board.fullmoveNumber = 1;

    return board;
}

// Applies a move to a board and returns a new Board without modifying the original.
Board make_move(const Board& board, const Move& move) {
    Board next = board;

    const Piece movingPiece = board.squares[move.from];
    const bool isPawnMove = (movingPiece == Piece::WP || movingPiece == Piece::BP);
    const bool isCapture = (move.flags & kCapture) != 0 || !is_empty(board.squares[move.to]);

    // a. Move the piece from 'from' to 'to' (or place promotion piece if promoting).
    next.squares[move.from] = Piece::None;
    if ((move.flags & kPromotion) != 0) {
        next.squares[move.to] = move.promotion;
    } else {
        next.squares[move.to] = movingPiece;
    }

    // b. If en passant, remove the captured enemy pawn.
    if ((move.flags & kEnPassant) != 0) {
        if (board.sideToMove == Color::White) {
            next.squares[move.to - 8] = Piece::None;
        } else {
            next.squares[move.to + 8] = Piece::None;
        }
    }

    // c. If castling, move the corresponding rook as well.
    if ((move.flags & kCastle) != 0) {
        if (move.to == kSqG1) {
            next.squares[kSqF1] = next.squares[kSqH1];
            next.squares[kSqH1] = Piece::None;
        } else if (move.to == kSqC1) {
            next.squares[kSqD1] = next.squares[kSqA1];
            next.squares[kSqA1] = Piece::None;
        } else if (move.to == kSqG8) {
            next.squares[kSqF8] = next.squares[kSqH8];
            next.squares[kSqH8] = Piece::None;
        } else if (move.to == kSqC8) {
            next.squares[kSqD8] = next.squares[kSqA8];
            next.squares[kSqA8] = Piece::None;
        }
    }

    // d. Update castling rights when kings or rooks move or rooks are captured.
    if (move.from == kSqE1) {
        next.castling &= static_cast<uint8_t>(~(WhiteKingside | WhiteQueenside));
    } else if (move.from == kSqE8) {
        next.castling &= static_cast<uint8_t>(~(BlackKingside | BlackQueenside));
    }

    if (move.from == kSqA1 || move.to == kSqA1) {
        next.castling &= static_cast<uint8_t>(~WhiteQueenside);
    }
    if (move.from == kSqH1 || move.to == kSqH1) {
        next.castling &= static_cast<uint8_t>(~WhiteKingside);
    }
    if (move.from == kSqA8 || move.to == kSqA8) {
        next.castling &= static_cast<uint8_t>(~BlackQueenside);
    }
    if (move.from == kSqH8 || move.to == kSqH8) {
        next.castling &= static_cast<uint8_t>(~BlackKingside);
    }

    // e. Set en passant target square on a double pawn push; otherwise clear it.
    if ((move.flags & kDoublePawn) != 0) {
        next.enPassantSquare = (static_cast<int>(move.from) + static_cast<int>(move.to)) / 2;
    } else {
        next.enPassantSquare = kNoSquare;
    }

    // f. Reset halfmove clock on capture or pawn move; otherwise increment it.
    if (isCapture || isPawnMove) {
        next.halfmoveClock = 0;
    } else {
        next.halfmoveClock += 1;
    }

    // g. Increment fullmove number after Black moves.
    if (board.sideToMove == Color::Black) {
        next.fullmoveNumber += 1;
    }

    // h. Switch the side to move.
    next.sideToMove = opposite_color(board.sideToMove);

    return next;
}

}  // namespace chess
