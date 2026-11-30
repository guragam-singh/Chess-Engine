#ifndef CHESS_GUI_SETUP_MENU_H
#define CHESS_GUI_SETUP_MENU_H

#include "raylib.h"
#include "clock.h"
#include "types.h"

namespace chess_gui {

// Player mode selected on the setup overlay.
enum class PlayMode {
    HumanVsHuman,
    HumanVsAi,
    AdaptiveAi
};

// Color choice selected on the setup overlay when playing against the AI.
enum class ColorChoice {
    White,
    Black,
    Random
};

// Time control preset selected on the setup overlay.
enum class ClockPreset {
    None,
    OnePlusZero,
    ThreePlusTwo,
    TenPlusZero
};

// Holds all user selections from the new-game setup overlay.
struct GameConfig {
    PlayMode mode = PlayMode::HumanVsAi;
    ColorChoice colorChoice = ColorChoice::White;
    int aiLevel = 4;
    ClockPreset clockPreset = ClockPreset::None;
};

// Resolves a ColorChoice (including Random seeded with current time) into White or Black.
chess::Color resolve_human_color(ColorChoice choice);

// Builds a ClockState from the selected ClockPreset.
chess::ClockState make_clock_from_preset(ClockPreset preset);

// Manages the interactive game setup overlay shown at startup and on New Game (N).
class SetupMenu {
public:
    // Opens the setup overlay with default settings (Human vs AI, White, Level 4, Clock None).
    SetupMenu() = default;

    // Handles mouse clicks inside the setup overlay; returns true when Start Game is clicked.
    bool handle_click(Vector2 mouse);

    // Draws the dark setup overlay and all option buttons using the provided font.
    void draw(const Font& font) const;

    // Returns the currently selected configuration.
    const GameConfig& config() const { return config_; }

private:
    GameConfig config_{};
};

}  // namespace chess_gui

#endif  // CHESS_GUI_SETUP_MENU_H
