#include "setup_menu.h"

#include <chrono>
#include <random>
#include <string>

#include "theme.h"

namespace chess_gui {

namespace {

constexpr float kBoxX = theme::kSetupBoxX;
constexpr float kBoxY = theme::kSetupBoxY;
constexpr float kBoxW = theme::kSetupBoxW;
constexpr float kBoxH = theme::kSetupBoxH;

// Draws one selectable button with custom font size.
void draw_option_button(const Font& font,
                        Rectangle rect,
                        const std::string& label,
                        bool selected,
                        Vector2 mouse,
                        float fontSize = 18.0f) {
    const bool hovered = CheckCollisionPointRec(mouse, rect);
    Color bg = theme::kButtonBg;
    if (selected) {
        bg = theme::kButtonSelected;
    } else if (hovered) {
        bg = theme::kButtonHover;
    }
    DrawRectangleRec(rect, bg);
    DrawRectangleLinesEx(rect, selected ? 2.0f : 1.0f,
                         selected ? theme::kSelectedSquare : theme::kBorder);

    const Vector2 textSize = MeasureTextEx(font, label.c_str(), fontSize, 1.0f);
    const float tx = rect.x + (rect.width - textSize.x) * 0.5f;
    const float ty = rect.y + (rect.height - textSize.y) * 0.5f;
    DrawTextEx(font, label.c_str(), Vector2{tx, ty}, fontSize, 1.0f, theme::kText);
}

Rectangle mode_btn_rect(int i) {
    return Rectangle{365.0f + static_cast<float>(i) * 154.0f, 200.0f, 146.0f, 42.0f};
}

Rectangle color_btn_rect(int i) {
    return Rectangle{370.0f + static_cast<float>(i) * 140.0f, 266.0f, 128.0f, 42.0f};
}

Rectangle level_btn_rect(int i) {
    return Rectangle{370.0f + static_cast<float>(i) * 53.0f, 332.0f, 45.0f, 42.0f};
}

Rectangle clock_btn_rect(int i) {
    return Rectangle{370.0f + static_cast<float>(i) * 106.0f, 398.0f, 96.0f, 42.0f};
}

Rectangle start_btn_rect() {
    return Rectangle{theme::kSetupStartBtnX, theme::kSetupStartBtnY,
                     theme::kSetupStartBtnW, theme::kSetupStartBtnH};
}

}  // namespace

// Resolves a ColorChoice (including Random seeded with current time) into White or Black.
chess::Color resolve_human_color(ColorChoice choice) {
    if (choice == ColorChoice::White) {
        return chess::Color::White;
    }
    if (choice == ColorChoice::Black) {
        return chess::Color::Black;
    }
    const auto seed = static_cast<unsigned int>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> dist(0, 1);
    return (dist(rng) == 0) ? chess::Color::White : chess::Color::Black;
}

// Builds a ClockState from the selected ClockPreset.
chess::ClockState make_clock_from_preset(ClockPreset preset) {
    switch (preset) {
        case ClockPreset::None:        return chess::make_clock_none();
        case ClockPreset::OnePlusZero: return chess::make_clock(60000, 0);
        case ClockPreset::ThreePlusTwo: return chess::make_clock(180000, 2000);
        case ClockPreset::TenPlusZero: return chess::make_clock(600000, 0);
    }
    return chess::make_clock_none();
}

// Handles mouse clicks inside the setup overlay; returns true when Start Game is clicked.
bool SetupMenu::handle_click(Vector2 mouse) {
    if (CheckCollisionPointRec(mouse, mode_btn_rect(0))) {
        config_.mode = PlayMode::HumanVsHuman;
        return false;
    }
    if (CheckCollisionPointRec(mouse, mode_btn_rect(1))) {
        config_.mode = PlayMode::HumanVsAi;
        return false;
    }
    if (CheckCollisionPointRec(mouse, mode_btn_rect(2))) {
        config_.mode = PlayMode::AdaptiveAi;
        return false;
    }

    if (config_.mode == PlayMode::HumanVsAi || config_.mode == PlayMode::AdaptiveAi) {
        if (CheckCollisionPointRec(mouse, color_btn_rect(0))) {
            config_.colorChoice = ColorChoice::White;
            return false;
        }
        if (CheckCollisionPointRec(mouse, color_btn_rect(1))) {
            config_.colorChoice = ColorChoice::Black;
            return false;
        }
        if (CheckCollisionPointRec(mouse, color_btn_rect(2))) {
            config_.colorChoice = ColorChoice::Random;
            return false;
        }

        if (config_.mode == PlayMode::HumanVsAi) {
            for (int i = 0; i < 8; ++i) {
                if (CheckCollisionPointRec(mouse, level_btn_rect(i))) {
                    config_.aiLevel = i + 1;
                    return false;
                }
            }
        }
    }

    if (CheckCollisionPointRec(mouse, clock_btn_rect(0))) {
        config_.clockPreset = ClockPreset::None;
        return false;
    }
    if (CheckCollisionPointRec(mouse, clock_btn_rect(1))) {
        config_.clockPreset = ClockPreset::OnePlusZero;
        return false;
    }
    if (CheckCollisionPointRec(mouse, clock_btn_rect(2))) {
        config_.clockPreset = ClockPreset::ThreePlusTwo;
        return false;
    }
    if (CheckCollisionPointRec(mouse, clock_btn_rect(3))) {
        config_.clockPreset = ClockPreset::TenPlusZero;
        return false;
    }

    if (CheckCollisionPointRec(mouse, start_btn_rect())) {
        return true;
    }

    return false;
}

// Draws the dark setup overlay and all option buttons using the provided font.
void SetupMenu::draw(const Font& font) const {
    DrawRectangle(0, 0, theme::kWindowWidth, theme::kWindowHeight, theme::kSetupOverlay);

    const Rectangle box{kBoxX, kBoxY, kBoxW, kBoxH};
    DrawRectangleRec(box, theme::kPanelBg);
    DrawRectangleLinesEx(box, 2.0f, theme::kBorder);

    DrawTextEx(font, "New Game Setup", Vector2{kBoxX + 30.0f, kBoxY + 22.0f}, 28.0f, 1.0f, theme::kText);

    const Vector2 mouse = GetMousePosition();

    // Mode row.
    DrawTextEx(font, "Mode:", Vector2{kBoxX + 30.0f, 210.0f}, 20.0f, 1.0f, theme::kMutedText);
    draw_option_button(font, mode_btn_rect(0), "Human vs Human",
                       config_.mode == PlayMode::HumanVsHuman, mouse, 16.0f);
    draw_option_button(font, mode_btn_rect(1), "Human vs AI",
                       config_.mode == PlayMode::HumanVsAi, mouse, 16.0f);
    draw_option_button(font, mode_btn_rect(2), "Adaptive AI",
                       config_.mode == PlayMode::AdaptiveAi, mouse, 16.0f);

    // Color & Level rows (Color shown for Human vs AI and Adaptive AI; Level only for Human vs AI).
    if (config_.mode == PlayMode::HumanVsAi || config_.mode == PlayMode::AdaptiveAi) {
        DrawTextEx(font, "Color:", Vector2{kBoxX + 30.0f, 276.0f}, 20.0f, 1.0f, theme::kMutedText);
        draw_option_button(font, color_btn_rect(0), "White",
                           config_.colorChoice == ColorChoice::White, mouse);
        draw_option_button(font, color_btn_rect(1), "Black",
                           config_.colorChoice == ColorChoice::Black, mouse);
        draw_option_button(font, color_btn_rect(2), "Random",
                           config_.colorChoice == ColorChoice::Random, mouse);

        if (config_.mode == PlayMode::HumanVsAi) {
            DrawTextEx(font, "Level:", Vector2{kBoxX + 30.0f, 342.0f}, 20.0f, 1.0f, theme::kMutedText);
            for (int i = 0; i < 8; ++i) {
                draw_option_button(font, level_btn_rect(i), std::to_string(i + 1),
                                   config_.aiLevel == (i + 1), mouse);
            }
        }
    }

    // Clock row.
    DrawTextEx(font, "Clock:", Vector2{kBoxX + 30.0f, 408.0f}, 20.0f, 1.0f, theme::kMutedText);
    draw_option_button(font, clock_btn_rect(0), "None",
                       config_.clockPreset == ClockPreset::None, mouse);
    draw_option_button(font, clock_btn_rect(1), "1+0",
                       config_.clockPreset == ClockPreset::OnePlusZero, mouse);
    draw_option_button(font, clock_btn_rect(2), "3+2",
                       config_.clockPreset == ClockPreset::ThreePlusTwo, mouse);
    draw_option_button(font, clock_btn_rect(3), "10+0",
                       config_.clockPreset == ClockPreset::TenPlusZero, mouse);

    // Start Game button.
    draw_option_button(font, start_btn_rect(), "Start Game", true, mouse);
}

}  // namespace chess_gui
