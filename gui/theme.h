#ifndef CHESS_GUI_THEME_H
#define CHESS_GUI_THEME_H

#include "raylib.h"

namespace chess_gui {
namespace theme {

// Search time budget in milliseconds for the GUI evaluation bar and snapshots.
constexpr int EVAL_TIME_MS = 1000;

// Adaptive difficulty rating offset applied to player_rating when selecting AI level.
constexpr double ADAPTIVE_OFFSET = 0.0;

// Window and layout dimensions (pixels).
constexpr int kWindowWidth = 1100;
constexpr int kWindowHeight = 720;

// Setup overlay box and Start Game button (referenced by SetupMenu and web tests).
constexpr float kSetupBoxX = 250.0f;
constexpr float kSetupBoxY = 120.0f;
constexpr float kSetupBoxW = 600.0f;
constexpr float kSetupBoxH = 480.0f;
constexpr float kSetupStartBtnX = 430.0f;
constexpr float kSetupStartBtnY = 505.0f;
constexpr float kSetupStartBtnW = 240.0f;
constexpr float kSetupStartBtnH = 52.0f;

constexpr int kEvalBarX = 6;
constexpr int kEvalBarY = 40;
constexpr int kEvalBarWidth = 28;

constexpr int kBoardMargin = 54;   // Leaves room for the 28px eval bar and rank coordinates.
constexpr int kBoardTop = 40;
constexpr int kSquareSize = 80;
constexpr int kBoardSize = kSquareSize * 8;  // 640 x 640

constexpr int kPanelX = kBoardMargin + kBoardSize + 14;  // 708
constexpr int kPanelY = kBoardTop;                       // 40
constexpr int kPanelWidth = 380;
constexpr int kPanelHeight = kBoardSize;                 // 640

// Board and UI color palette.
constexpr Color kLightSquare    = {240, 217, 181, 255};
constexpr Color kDarkSquare     = {181, 136,  99, 255};
constexpr Color kSelectedSquare = {246, 246, 105, 255};
constexpr Color kLastMove       = {205, 210, 106, 255};
constexpr Color kCheckHighlight = {230,  60,  60, 255};
constexpr Color kLegalDot       = {  0,   0,   0,  60};
constexpr Color kPanelBg        = { 38,  38,  38, 255};
constexpr Color kText           = {235, 235, 235, 255};
constexpr Color kButtonBg       = { 70,  70,  70, 255};
constexpr Color kButtonHover    = { 95,  95,  95, 255};

// Supporting subtle colors for borders, eval bar dark side, hints, setup overlay, and muted labels.
constexpr Color kEvalBarDark    = { 30,  30,  30, 255};
constexpr Color kHintHighlight  = { 80, 145, 225, 255};
constexpr Color kButtonSelected = { 65, 110, 165, 255};
constexpr Color kSetupOverlay   = { 15,  15,  15, 220};
constexpr Color kMutedText      = {180, 180, 180, 255};
constexpr Color kPanelSection   = { 48,  48,  48, 255};
constexpr Color kBorder         = { 85,  85,  85, 255};

}  // namespace theme
}  // namespace chess_gui

#endif  // CHESS_GUI_THEME_H
