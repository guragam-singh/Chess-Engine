#ifndef CHESS_RATING_H
#define CHESS_RATING_H

#include <string>

namespace chess {

constexpr double K_FACTOR = 32.0;
constexpr double DEFAULT_PLAYER_RATING = 1200.0;
constexpr double DEFAULT_AI_RATINGS[9] = {
    0.0, 800.0, 950.0, 1100.0, 1250.0, 1400.0, 1550.0, 1700.0, 1850.0
};

// Stores the human player's Elo rating, rated game count, and per-level AI ratings (1..8).
struct RatingProfile {
    double player_rating = DEFAULT_PLAYER_RATING;
    int games_played = 0;
    double ai_rating[9] = {
        0.0, 800.0, 950.0, 1100.0, 1250.0, 1400.0, 1550.0, 1700.0, 1850.0
    };
};

// Human result for a rated game against the AI.
enum class GameScore {
    Loss,
    Draw,
    Win
};

// Returns a fresh RatingProfile initialized to all default constants.
RatingProfile make_default_profile();

// Standard Elo expected score for player A against player B: 1 / (1 + 10^((B - A) / 400)).
double expected_score(double rating_a, double rating_b);

// Returns rating + k * (actual_score - expected).
double updated_rating(double rating, double expected, double actual_score, double k);

// Updates player_rating, ai_rating[ai_level], and games_played after one rated game.
// Throws std::invalid_argument if ai_level is outside 1..8.
void apply_rated_game(RatingProfile& profile, int ai_level, GameScore human_result);

// Returns the AI level (1..8) whose rating is closest to (player_rating + challenge_offset).
// Ties select the lower level.
int choose_adaptive_level(const RatingProfile& profile, double challenge_offset);

// Serializes the profile into plain text key=value lines using dot decimal separators.
std::string serialize_profile(const RatingProfile& profile);

// Parses a key=value profile string. Missing keys keep defaults; unknown keys are ignored.
// Throws std::invalid_argument with the key name if a numeric value is invalid.
RatingProfile parse_profile(const std::string& text);

}  // namespace chess

#endif  // CHESS_RATING_H
