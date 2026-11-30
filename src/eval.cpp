#include "eval.h"

#include <cmath>
#include <cstdlib>
#include <vector>

#include "movegen.h"

namespace chess {

namespace {

// Piece values in centipawns from the Simplified Evaluation Function.
constexpr int kPawnValue   = 100;
constexpr int kKnightValue = 320;
constexpr int kBishopValue = 330;
constexpr int kRookValue   = 500;
constexpr int kQueenValue  = 900;

constexpr int kBishopPairBonus    = 30;
constexpr int kDoubledPawnPenalty = 10;
constexpr int kIsolatedPawnPenalty = 15;
constexpr int kPassedPawnStepBonus = 10;
constexpr int kMobilityWeight      = 2;

// Piece-square tables copied from https://www.chessprogramming.org/Simplified_Evaluation_Function
// Row 0 corresponds to rank 8 (top), row 7 corresponds to rank 1 (bottom).
// White on square s uses table[s ^ 56]; Black on square s uses table[s].
constexpr int kPawnTable[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
    50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10,
     5,  5, 10, 25, 25, 10,  5,  5,
     0,  0,  0, 20, 20,  0,  0,  0,
     5, -5,-10,  0,  0,-10, -5,  5,
     5, 10, 10,-20,-20, 10, 10,  5,
     0,  0,  0,  0,  0,  0,  0,  0
};

constexpr int kKnightTable[64] = {
    -50,-40,-30,-30,-30,-30,-40,-50,
    -40,-20,  0,  0,  0,  0,-20,-40,
    -30,  0, 10, 15, 15, 10,  0,-30,
    -30,  5, 15, 20, 20, 15,  5,-30,
    -30,  0, 15, 20, 20, 15,  0,-30,
    -30,  5, 10, 15, 15, 10,  5,-30,
    -40,-20,  0,  5,  5,  0,-20,-40,
    -50,-40,-30,-30,-30,-30,-40,-50
};

constexpr int kBishopTable[64] = {
    -20,-10,-10,-10,-10,-10,-10,-20,
    -10,  0,  0,  0,  0,  0,  0,-10,
    -10,  0,  5, 10, 10,  5,  0,-10,
    -10,  5,  5, 10, 10,  5,  5,-10,
    -10,  0, 10, 10, 10, 10,  0,-10,
    -10, 10, 10, 10, 10, 10, 10,-10,
    -10,  5,  0,  0,  0,  0,  5,-10,
    -20,-10,-10,-10,-10,-10,-10,-20
};

constexpr int kRookTable[64] = {
      0,  0,  0,  0,  0,  0,  0,  0,
      5, 10, 10, 10, 10, 10, 10,  5,
     -5,  0,  0,  0,  0,  0,  0, -5,
     -5,  0,  0,  0,  0,  0,  0, -5,
     -5,  0,  0,  0,  0,  0,  0, -5,
     -5,  0,  0,  0,  0,  0,  0, -5,
     -5,  0,  0,  0,  0,  0,  0, -5,
      0,  0,  0,  5,  5,  0,  0,  0
};

constexpr int kQueenTable[64] = {
    -20,-10,-10, -5, -5,-10,-10,-20,
    -10,  0,  0,  0,  0,  0,  0,-10,
    -10,  0,  5,  5,  5,  5,  0,-10,
     -5,  0,  5,  5,  5,  5,  0, -5,
      0,  0,  5,  5,  5,  5,  0, -5,
    -10,  5,  5,  5,  5,  5,  0,-10,
    -10,  0,  5,  0,  0,  0,  0,-10,
    -20,-10,-10, -5, -5,-10,-10,-20
};

constexpr int kKingMiddlegameTable[64] = {
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -20,-30,-30,-40,-40,-30,-30,-20,
    -10,-20,-20,-20,-20,-20,-20,-10,
     20, 20,  0,  0,  0,  0, 20, 20,
     20, 30, 10,  0,  0, 10, 30, 20
};

// Returns the material value in centipawns for a given piece type.
int piece_material(PieceType pt) {
    switch (pt) {
        case PieceType::Pawn:   return kPawnValue;
        case PieceType::Knight: return kKnightValue;
        case PieceType::Bishop: return kBishopValue;
        case PieceType::Rook:   return kRookValue;
        case PieceType::Queen:  return kQueenValue;
        default:                return 0;
    }
}

// Returns the piece-square table bonus for a given piece type at table index 'idx'.
int piece_square_value(PieceType pt, int idx) {
    switch (pt) {
        case PieceType::Pawn:   return kPawnTable[idx];
        case PieceType::Knight: return kKnightTable[idx];
        case PieceType::Bishop: return kBishopTable[idx];
        case PieceType::Rook:   return kRookTable[idx];
        case PieceType::Queen:  return kQueenTable[idx];
        case PieceType::King:   return kKingMiddlegameTable[idx];
        default:                return 0;
    }
}

}  // namespace

// Evaluates the board statically in centipawns from White's point of view.
int evaluate(const Board& board) {
    int score = 0;

    int whiteBishops = 0;
    int blackBishops = 0;

    int whitePawnsOnFile[8]{};
    int blackPawnsOnFile[8]{};
    std::vector<int> whitePawnSquares;
    std::vector<int> blackPawnSquares;
    whitePawnSquares.reserve(8);
    blackPawnSquares.reserve(8);

    // 1. Material + 2. Piece-square tables.
    for (int sq = 0; sq < 64; ++sq) {
        const Piece p = board.squares[sq];
        if (is_empty(p)) {
            continue;
        }

        const Color c = piece_color(p);
        const PieceType pt = piece_type(p);
        const int mat = piece_material(pt);
        const int pstIdx = (c == Color::White) ? (sq ^ 56) : sq;
        const int pst = piece_square_value(pt, pstIdx);

        if (c == Color::White) {
            score += mat + pst;
            if (pt == PieceType::Bishop) {
                whiteBishops += 1;
            } else if (pt == PieceType::Pawn) {
                whitePawnsOnFile[square_file(sq)] += 1;
                whitePawnSquares.push_back(sq);
            }
        } else {
            score -= mat + pst;
            if (pt == PieceType::Bishop) {
                blackBishops += 1;
            } else if (pt == PieceType::Pawn) {
                blackPawnsOnFile[square_file(sq)] += 1;
                blackPawnSquares.push_back(sq);
            }
        }
    }

    // 3. Bishop pair bonus.
    if (whiteBishops >= 2) {
        score += kBishopPairBonus;
    }
    if (blackBishops >= 2) {
        score -= kBishopPairBonus;
    }

    // 4. Pawn structure for White pawns.
    for (int sq : whitePawnSquares) {
        const int file = square_file(sq);
        const int rank = square_rank(sq);

        if (whitePawnsOnFile[file] > 1) {
            score -= kDoubledPawnPenalty;
        }

        const bool hasLeft = (file > 0) && (whitePawnsOnFile[file - 1] > 0);
        const bool hasRight = (file < 7) && (whitePawnsOnFile[file + 1] > 0);
        if (!hasLeft && !hasRight) {
            score -= kIsolatedPawnPenalty;
        }

        bool isPassed = true;
        for (int bSq : blackPawnSquares) {
            if (square_rank(bSq) > rank && std::abs(square_file(bSq) - file) <= 1) {
                isPassed = false;
                break;
            }
        }
        if (isPassed) {
            score += kPassedPawnStepBonus * rank;
        }
    }

    // 4. Pawn structure for Black pawns.
    for (int sq : blackPawnSquares) {
        const int file = square_file(sq);
        const int rank = square_rank(sq);

        if (blackPawnsOnFile[file] > 1) {
            score += kDoubledPawnPenalty;
        }

        const bool hasLeft = (file > 0) && (blackPawnsOnFile[file - 1] > 0);
        const bool hasRight = (file < 7) && (blackPawnsOnFile[file + 1] > 0);
        if (!hasLeft && !hasRight) {
            score += kIsolatedPawnPenalty;
        }

        bool isPassed = true;
        for (int wSq : whitePawnSquares) {
            if (square_rank(wSq) < rank && std::abs(square_file(wSq) - file) <= 1) {
                isPassed = false;
                break;
            }
        }
        if (isPassed) {
            score -= kPassedPawnStepBonus * (7 - rank);
        }
    }

    // 5. Mobility (pseudo-legal move count difference).
    Board whiteView = board;
    whiteView.sideToMove = Color::White;
    const int whiteMobility = static_cast<int>(generate_pseudo_legal(whiteView).size());

    Board blackView = board;
    blackView.sideToMove = Color::Black;
    const int blackMobility = static_cast<int>(generate_pseudo_legal(blackView).size());

    score += kMobilityWeight * (whiteMobility - blackMobility);

    return score;
}

// Converts a centipawn evaluation (White's point of view) into White's win percentage (0 to 100).
double win_percent(int centipawns) {
    return 50.0 + 50.0 * (2.0 / (1.0 + std::exp(-0.00368208 * static_cast<double>(centipawns))) - 1.0);
}

}  // namespace chess
