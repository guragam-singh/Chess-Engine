#include "eval_bar.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "eval.h"
#include "theme.h"

namespace chess_gui {

// Formats a SearchResult evaluation as a short eval label (e.g. "+1.3", "-0.4", "M3", "-M2").
std::string format_eval_label(const chess::SearchResult& result) {
    if (result.is_mate) {
        if (result.score_cp >= 0) {
            return "M" + std::to_string(result.mate_in);
        }
        return "-M" + std::to_string(result.mate_in);
    }

    const double pawns = static_cast<double>(result.score_cp) / 100.0;
    char buf[32];
    if (std::abs(pawns) < 0.05) {
        std::snprintf(buf, sizeof(buf), "+0.0");
    } else {
        std::snprintf(buf, sizeof(buf), "%+.1f", pawns);
    }
    return std::string(buf);
}

// Draws the vertical 28px evaluation bar to the left of the board using the given font.
void draw_eval_bar(const Font& font, const chess::SearchResult& result, bool hasResult) {
    const int x = theme::kEvalBarX;
    const int y = theme::kEvalBarY;
    const int w = theme::kEvalBarWidth;
    const int h = theme::kBoardSize;

    double whitePct = 50.0;
    bool whiteAhead = true;
    std::string label = "+0.0";

    if (hasResult) {
        if (result.is_mate) {
            whitePct = (result.score_cp >= 0) ? 100.0 : 0.0;
        } else {
            whitePct = chess::win_percent(result.score_cp);
        }
        whitePct = std::clamp(whitePct, 0.0, 100.0);
        whiteAhead = (result.score_cp >= 0);
        label = format_eval_label(result);
    }

    const int whiteHeight = static_cast<int>(std::round(static_cast<double>(h) * (whitePct / 100.0)));
    const int blackHeight = h - whiteHeight;

    // Top part represents Black's share; bottom part represents White's share.
    if (blackHeight > 0) {
        DrawRectangle(x, y, w, blackHeight, theme::kEvalBarDark);
    }
    if (whiteHeight > 0) {
        DrawRectangle(x, y + blackHeight, w, whiteHeight, theme::kLightSquare);
    }

    DrawRectangleLinesEx(Rectangle{static_cast<float>(x), static_cast<float>(y),
                                   static_cast<float>(w), static_cast<float>(h)},
                         1.0f, theme::kBorder);

    // Draw the score label on the White side if White is ahead, or on the Black side otherwise.
    const float fontSize = 11.0f;
    const Vector2 textSize = MeasureTextEx(font, label.c_str(), fontSize, 0.5f);
    const float tx = static_cast<float>(x) + (static_cast<float>(w) - textSize.x) * 0.5f;
    const float ty = whiteAhead
                         ? static_cast<float>(y + h) - textSize.y - 4.0f
                         : static_cast<float>(y) + 4.0f;
    const Color labelColor = whiteAhead ? theme::kEvalBarDark : theme::kLightSquare;
    DrawTextEx(font, label.c_str(), Vector2{tx, ty}, fontSize, 0.5f, labelColor);
}

}  // namespace chess_gui
