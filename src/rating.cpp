#include "rating.h"

#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>

namespace chess {

namespace {

// Trims leading and trailing ASCII whitespace from 's'.
std::string trim_ws(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r')) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r')) {
        --end;
    }
    return s.substr(start, end - start);
}

// Parses a finite double value in the classic "C" locale, throwing with 'key' on invalid input.
double parse_strict_double(const std::string& key, const std::string& rawValue) {
    const std::string trimmed = trim_ws(rawValue);
    if (trimmed.empty()) {
        throw std::invalid_argument("Invalid number for key '" + key + "': empty value");
    }
    std::istringstream iss(trimmed);
    iss.imbue(std::locale::classic());
    double value = 0.0;
    char extra = '\0';
    if (!(iss >> value) || (iss >> extra) || !std::isfinite(value)) {
        throw std::invalid_argument("Invalid number for key '" + key + "': '" + trimmed + "'");
    }
    return value;
}

// Parses an integer value in the classic "C" locale, throwing with 'key' on invalid input.
int parse_strict_int(const std::string& key, const std::string& rawValue) {
    const std::string trimmed = trim_ws(rawValue);
    if (trimmed.empty()) {
        throw std::invalid_argument("Invalid integer for key '" + key + "': empty value");
    }
    std::istringstream iss(trimmed);
    iss.imbue(std::locale::classic());
    int value = 0;
    char extra = '\0';
    if (!(iss >> value) || (iss >> extra)) {
        throw std::invalid_argument("Invalid integer for key '" + key + "': '" + trimmed + "'");
    }
    return value;
}

}  // namespace

// Returns a fresh RatingProfile initialized to all default constants.
RatingProfile make_default_profile() {
    RatingProfile profile;
    profile.player_rating = DEFAULT_PLAYER_RATING;
    profile.games_played = 0;
    for (int i = 0; i < 9; ++i) {
        profile.ai_rating[i] = DEFAULT_AI_RATINGS[i];
    }
    return profile;
}

// Standard Elo expected score for player A against player B: 1 / (1 + 10^((B - A) / 400)).
double expected_score(double rating_a, double rating_b) {
    return 1.0 / (1.0 + std::pow(10.0, (rating_b - rating_a) / 400.0));
}

// Returns rating + k * (actual_score - expected).
double updated_rating(double rating, double expected, double actual_score, double k) {
    return rating + k * (actual_score - expected);
}

// Updates player_rating, ai_rating[ai_level], and games_played after one rated game.
void apply_rated_game(RatingProfile& profile, int ai_level, GameScore human_result) {
    if (ai_level < 1 || ai_level > 8) {
        throw std::invalid_argument("AI level out of range (must be 1..8)");
    }

    const double oldPlayer = profile.player_rating;
    const double oldAi = profile.ai_rating[ai_level];

    double playerActual = 0.5;
    if (human_result == GameScore::Win) {
        playerActual = 1.0;
    } else if (human_result == GameScore::Loss) {
        playerActual = 0.0;
    }

    const double playerExpected = expected_score(oldPlayer, oldAi);
    profile.player_rating = updated_rating(oldPlayer, playerExpected, playerActual, K_FACTOR);
    profile.ai_rating[ai_level] =
        updated_rating(oldAi, 1.0 - playerExpected, 1.0 - playerActual, K_FACTOR);
    profile.games_played += 1;
}

// Returns the AI level (1..8) whose rating is closest to (player_rating + challenge_offset).
int choose_adaptive_level(const RatingProfile& profile, double challenge_offset) {
    const double target = profile.player_rating + challenge_offset;
    int bestLevel = 1;
    double bestDiff = std::numeric_limits<double>::infinity();

    for (int level = 1; level <= 8; ++level) {
        const double diff = std::abs(profile.ai_rating[level] - target);
        if (diff < bestDiff) {
            bestDiff = diff;
            bestLevel = level;
        }
    }
    return bestLevel;
}

// Serializes the profile into plain text key=value lines using dot decimal separators.
std::string serialize_profile(const RatingProfile& profile) {
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    oss << std::fixed << std::setprecision(1);
    oss << "player_rating=" << profile.player_rating << '\n';
    oss << "games_played=" << profile.games_played << '\n';
    for (int level = 1; level <= 8; ++level) {
        oss << "ai_rating_" << level << '=' << profile.ai_rating[level] << '\n';
    }
    return oss.str();
}

// Parses a key=value profile string. Missing keys keep defaults; unknown keys are ignored.
RatingProfile parse_profile(const std::string& text) {
    RatingProfile profile = make_default_profile();
    std::istringstream lines(text);
    std::string line;

    while (std::getline(lines, line)) {
        const std::string cleaned = trim_ws(line);
        if (cleaned.empty()) {
            continue;
        }
        const size_t eqPos = cleaned.find('=');
        if (eqPos == std::string::npos) {
            continue;
        }
        const std::string key = trim_ws(cleaned.substr(0, eqPos));
        const std::string val = cleaned.substr(eqPos + 1);

        if (key == "player_rating") {
            profile.player_rating = parse_strict_double(key, val);
        } else if (key == "games_played") {
            profile.games_played = parse_strict_int(key, val);
        } else if (key.rfind("ai_rating_", 0) == 0 && key.size() == 11) {
            const char digit = key[10];
            if (digit >= '1' && digit <= '8') {
                const int idx = digit - '0';
                profile.ai_rating[idx] = parse_strict_double(key, val);
            }
        }
    }
    return profile;
}

}  // namespace chess
