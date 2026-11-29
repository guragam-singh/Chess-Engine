#include "fen.h"

#include <cctype>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace chess {

namespace {

// Converts a FEN piece character into a Piece enum, or returns Piece::None if invalid.
Piece char_to_piece(char c) {
    switch (c) {
        case 'P': return Piece::WP;
        case 'N': return Piece::WN;
        case 'B': return Piece::WB;
        case 'R': return Piece::WR;
        case 'Q': return Piece::WQ;
        case 'K': return Piece::WK;
        case 'p': return Piece::BP;
        case 'n': return Piece::BN;
        case 'b': return Piece::BB;
        case 'r': return Piece::BR;
        case 'q': return Piece::BQ;
        case 'k': return Piece::BK;
        default:  return Piece::None;
    }
}

// Converts a non-empty Piece into its FEN character.
char piece_to_char(Piece p) {
    switch (p) {
        case Piece::WP: return 'P';
        case Piece::WN: return 'N';
        case Piece::WB: return 'B';
        case Piece::WR: return 'R';
        case Piece::WQ: return 'Q';
        case Piece::WK: return 'K';
        case Piece::BP: return 'p';
        case Piece::BN: return 'n';
        case Piece::BB: return 'b';
        case Piece::BR: return 'r';
        case Piece::BQ: return 'q';
        case Piece::BK: return 'k';
        default:        return '.';
    }
}

// Parses a non-negative integer string, throwing std::invalid_argument on bad input.
int parse_non_negative_int(const std::string& text, const std::string& fieldName) {
    if (text.empty()) {
        throw std::invalid_argument("Invalid FEN: empty " + fieldName);
    }
    for (char c : text) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            throw std::invalid_argument("Invalid FEN: non-digit in " + fieldName + ": " + text);
        }
    }
    try {
        size_t pos = 0;
        int value = std::stoi(text, &pos);
        if (pos != text.size() || value < 0) {
            throw std::invalid_argument("Invalid FEN: bad " + fieldName + ": " + text);
        }
        return value;
    } catch (const std::exception&) {
        throw std::invalid_argument("Invalid FEN: out-of-range " + fieldName + ": " + text);
    }
}

}  // namespace

// Parses a FEN string into a Board. Throws std::invalid_argument if the FEN is invalid.
Board parse_fen(const std::string& fen) {
    std::istringstream iss(fen);
    std::vector<std::string> fields;
    std::string token;
    while (iss >> token) {
        fields.push_back(token);
    }

    if (fields.size() != 6) {
        throw std::invalid_argument("Invalid FEN: expected 6 space-separated fields");
    }

    Board board;
    for (int i = 0; i < 64; ++i) {
        board.squares[i] = Piece::None;
    }

    // Field 1: Piece placement (8 ranks separated by '/', rank 8 down to rank 1).
    const std::string& placement = fields[0];
    int rank = 7;
    int file = 0;
    int rankCount = 1;
    int whiteKings = 0;
    int blackKings = 0;

    for (char c : placement) {
        if (c == '/') {
            if (file != 8) {
                throw std::invalid_argument("Invalid FEN: rank does not have 8 squares");
            }
            rank -= 1;
            if (rank < 0) {
                throw std::invalid_argument("Invalid FEN: too many ranks");
            }
            file = 0;
            rankCount += 1;
        } else if (c >= '1' && c <= '8') {
            int emptyCount = c - '0';
            if (file + emptyCount > 8) {
                throw std::invalid_argument("Invalid FEN: rank exceeds 8 squares");
            }
            file += emptyCount;
        } else {
            Piece p = char_to_piece(c);
            if (p == Piece::None) {
                throw std::invalid_argument(std::string("Invalid FEN: unexpected piece character '") + c + "'");
            }
            if (file >= 8) {
                throw std::invalid_argument("Invalid FEN: rank exceeds 8 squares");
            }
            board.squares[make_square(file, rank)] = p;
            if (p == Piece::WK) {
                whiteKings += 1;
            } else if (p == Piece::BK) {
                blackKings += 1;
            }
            file += 1;
        }
    }

    if (rankCount != 8 || rank != 0 || file != 8) {
        throw std::invalid_argument("Invalid FEN: board must have 8 ranks of 8 squares");
    }

    if (whiteKings != 1 || blackKings != 1) {
        throw std::invalid_argument("Invalid FEN: position must have exactly one white king and one black king");
    }

    // Field 2: Side to move ('w' or 'b').
    const std::string& side = fields[1];
    if (side == "w") {
        board.sideToMove = Color::White;
    } else if (side == "b") {
        board.sideToMove = Color::Black;
    } else {
        throw std::invalid_argument("Invalid FEN: invalid side to move '" + side + "'");
    }

    // Field 3: Castling rights ('-' or non-repeated combination of KQkq).
    const std::string& castlingStr = fields[2];
    if (castlingStr == "-") {
        board.castling = 0;
    } else {
        board.castling = 0;
        for (char c : castlingStr) {
            uint8_t flag = 0;
            if (c == 'K') {
                flag = WhiteKingside;
            } else if (c == 'Q') {
                flag = WhiteQueenside;
            } else if (c == 'k') {
                flag = BlackKingside;
            } else if (c == 'q') {
                flag = BlackQueenside;
            } else {
                throw std::invalid_argument(std::string("Invalid FEN: invalid castling character '") + c + "'");
            }
            if ((board.castling & flag) != 0) {
                throw std::invalid_argument("Invalid FEN: duplicate castling character");
            }
            board.castling |= flag;
        }
    }

    // Field 4: En passant target square ('-' or algebraic square like e3).
    const std::string& epStr = fields[3];
    if (epStr == "-") {
        board.enPassantSquare = kNoSquare;
    } else {
        if (epStr.size() != 2 || epStr[0] < 'a' || epStr[0] > 'h' || epStr[1] < '1' || epStr[1] > '8') {
            throw std::invalid_argument("Invalid FEN: invalid en passant square '" + epStr + "'");
        }
        int epFile = epStr[0] - 'a';
        int epRank = epStr[1] - '1';
        board.enPassantSquare = make_square(epFile, epRank);
    }

    // Field 5: Halfmove clock (non-negative integer).
    board.halfmoveClock = parse_non_negative_int(fields[4], "halfmove clock");

    // Field 6: Fullmove number (integer >= 1).
    board.fullmoveNumber = parse_non_negative_int(fields[5], "fullmove number");
    if (board.fullmoveNumber < 1) {
        throw std::invalid_argument("Invalid FEN: fullmove number must be at least 1");
    }

    return board;
}

// Converts a Board into its standard 6-field FEN string.
std::string to_fen(const Board& board) {
    std::ostringstream oss;

    // Field 1: Piece placement from rank 8 down to rank 1.
    for (int rank = 7; rank >= 0; --rank) {
        int emptyRun = 0;
        for (int file = 0; file < 8; ++file) {
            Piece p = board.squares[make_square(file, rank)];
            if (is_empty(p)) {
                emptyRun += 1;
            } else {
                if (emptyRun > 0) {
                    oss << emptyRun;
                    emptyRun = 0;
                }
                oss << piece_to_char(p);
            }
        }
        if (emptyRun > 0) {
            oss << emptyRun;
        }
        if (rank > 0) {
            oss << '/';
        }
    }

    // Field 2: Side to move.
    oss << ' ' << (board.sideToMove == Color::White ? 'w' : 'b');

    // Field 3: Castling rights in KQkq order, or '-' if none.
    oss << ' ';
    if (board.castling == 0) {
        oss << '-';
    } else {
        if ((board.castling & WhiteKingside) != 0)  oss << 'K';
        if ((board.castling & WhiteQueenside) != 0) oss << 'Q';
        if ((board.castling & BlackKingside) != 0)  oss << 'k';
        if ((board.castling & BlackQueenside) != 0) oss << 'q';
    }

    // Field 4: En passant square or '-'.
    oss << ' ';
    if (board.enPassantSquare == kNoSquare) {
        oss << '-';
    } else {
        char fileChar = static_cast<char>('a' + square_file(board.enPassantSquare));
        char rankChar = static_cast<char>('1' + square_rank(board.enPassantSquare));
        oss << fileChar << rankChar;
    }

    // Field 5 & 6: Halfmove clock and fullmove number.
    oss << ' ' << board.halfmoveClock << ' ' << board.fullmoveNumber;

    return oss.str();
}

}  // namespace chess
