#ifndef CHESS_BOARD_H
#define CHESS_BOARD_H

#include "types.h"

namespace chess {

struct Board {
    Piece squares[64]{};              // a1 = 0 .. h8 = 63
    Color sideToMove = Color::White;
    uint8_t castling = 0;
    int enPassantSquare = kNoSquare;
    int halfmoveClock = 0;
    int fullmoveNumber = 1;
};

Board make_start_position();
Board make_move(const Board& board, const Move& move);

}  // namespace chess

#endif  // CHESS_BOARD_H
