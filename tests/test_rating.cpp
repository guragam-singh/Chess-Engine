#include "test_framework.h"

#include <cmath>
#include <stdexcept>
#include <string>

#include "rating.h"

using namespace chess;

TEST(rating_expected_equal) {
    CHECK(expected_score(1200.0, 1200.0) == 0.5);
}

TEST(rating_expected_400) {
    const double exp = expected_score(1600.0, 1200.0);
    CHECK(std::abs(exp - 0.909091) < 1e-6);
}

TEST(rating_update_values) {
    CHECK(updated_rating(1200.0, 0.5, 1.0, 32.0) == 1216.0);
    CHECK(updated_rating(1200.0, 0.5, 0.5, 32.0) == 1200.0);
    CHECK(updated_rating(1200.0, 0.5, 0.0, 32.0) == 1184.0);
}

TEST(rating_apply_win) {
    RatingProfile profile = make_default_profile();
    const double oldPlayer = profile.player_rating;
    const double oldAi = profile.ai_rating[4];
    const double expectedPlayer = expected_score(oldPlayer, oldAi);
    const double expectedNewPlayer = oldPlayer + K_FACTOR * (1.0 - expectedPlayer);

    apply_rated_game(profile, 4, GameScore::Win);
    CHECK(std::abs(profile.player_rating - expectedNewPlayer) < 1e-9);
    CHECK(profile.games_played == 1);
}

TEST(rating_apply_ai_moves_opposite) {
    RatingProfile profile = make_default_profile();
    const double oldPlayer = profile.player_rating;
    const double oldAi = profile.ai_rating[4];
    const double expectedPlayer = expected_score(oldPlayer, oldAi);
    const double expectedNewAi = oldAi + K_FACTOR * ((1.0 - 1.0) - (1.0 - expectedPlayer));

    apply_rated_game(profile, 4, GameScore::Win);
    CHECK(std::abs(profile.ai_rating[4] - expectedNewAi) < 1e-9);
    for (int i = 1; i <= 8; ++i) {
        if (i != 4) {
            CHECK(profile.ai_rating[i] == DEFAULT_AI_RATINGS[i]);
        }
    }
}

TEST(rating_adaptive_level) {
    RatingProfile profile = make_default_profile();
    CHECK(choose_adaptive_level(profile, 0.0) == 4);

    profile.player_rating = 400.0;
    CHECK(choose_adaptive_level(profile, 0.0) == 1);

    profile.player_rating = 2200.0;
    CHECK(choose_adaptive_level(profile, 0.0) == 8);
}

TEST(rating_adaptive_tie) {
    RatingProfile profile = make_default_profile();
    profile.player_rating = 1200.0;
    profile.ai_rating[3] = 1150.0;
    profile.ai_rating[4] = 1250.0;
    CHECK(choose_adaptive_level(profile, 0.0) == 3);
}

TEST(rating_profile_roundtrip) {
    RatingProfile orig = make_default_profile();
    orig.player_rating = 1345.7;
    orig.games_played = 12;
    orig.ai_rating[1] = 812.3;
    orig.ai_rating[4] = 1239.4;
    orig.ai_rating[8] = 1860.9;

    const std::string text = serialize_profile(orig);
    const RatingProfile parsed = parse_profile(text);

    CHECK(std::abs(parsed.player_rating - orig.player_rating) < 0.05);
    CHECK(parsed.games_played == orig.games_played);
    for (int i = 1; i <= 8; ++i) {
        CHECK(std::abs(parsed.ai_rating[i] - orig.ai_rating[i]) < 0.05);
    }

    // Missing keys default; unknown keys ignored; bad number throws with key name.
    const RatingProfile partial = parse_profile("unknown_key=xyz\nplayer_rating=1400.0\n");
    CHECK(partial.player_rating == 1400.0);
    CHECK(partial.games_played == 0);
    CHECK(partial.ai_rating[4] == DEFAULT_AI_RATINGS[4]);

    bool threw = false;
    try {
        (void)parse_profile("player_rating=not_a_number\n");
    } catch (const std::invalid_argument& ex) {
        threw = (std::string(ex.what()).find("player_rating") != std::string::npos);
    }
    CHECK(threw);
}

TEST(rating_invalid_level_throws) {
    RatingProfile profile = make_default_profile();

    bool threwZero = false;
    try {
        apply_rated_game(profile, 0, GameScore::Win);
    } catch (const std::invalid_argument&) {
        threwZero = true;
    }
    CHECK(threwZero);

    bool threwNine = false;
    try {
        apply_rated_game(profile, 9, GameScore::Win);
    } catch (const std::invalid_argument&) {
        threwNine = true;
    }
    CHECK(threwNine);
}
