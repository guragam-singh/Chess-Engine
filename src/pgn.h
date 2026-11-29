#ifndef CHESS_PGN_H
#define CHESS_PGN_H

#include <string>

#include "game.h"

namespace chess {

// Exports a Game (up to its current position) as a formatted PGN string with standard tags.
std::string game_to_pgn(const Game& game, const std::string& result);

// Exports a Game as PGN with custom Event, Site, Round, White, and Black header tags.
std::string game_to_pgn(const Game& game,
                        const std::string& result,
                        const std::string& eventName,
                        const std::string& whiteName,
                        const std::string& blackName,
                        const std::string& siteName = "?",
                        const std::string& roundName = "-");

// Parses a PGN string into a Game, validating every move against the chess rules.
// Throws std::invalid_argument if tags or SAN moves are invalid.
Game pgn_to_game(const std::string& pgn);

}  // namespace chess

#endif  // CHESS_PGN_H
