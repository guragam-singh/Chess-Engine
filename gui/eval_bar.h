#ifndef CHESS_GUI_EVAL_BAR_H
#define CHESS_GUI_EVAL_BAR_H

#include <string>

#include "raylib.h"
#include "search.h"

namespace chess_gui {

// Formats a SearchResult evaluation as a short eval label (e.g. "+1.3", "-0.4", "M3", "-M2").
std::string format_eval_label(const chess::SearchResult& result);

// Draws the vertical 28px evaluation bar to the left of the board using the given font.
void draw_eval_bar(const Font& font, const chess::SearchResult& result, bool hasResult);

}  // namespace chess_gui

#endif  // CHESS_GUI_EVAL_BAR_H
