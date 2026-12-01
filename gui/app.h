#ifndef CHESS_GUI_APP_H
#define CHESS_GUI_APP_H

#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "raylib.h"
#include "ai_job.h"
#include "clock.h"
#include "eval_worker.h"
#include "evaluator.h"
#include "game.h"
#include "nn_eval.h"
#include "rating.h"
#include "search.h"
#include "setup_menu.h"
#include "teach.h"

namespace chess_gui {

// Manages the chess GUI window, assets, game state, AI/teach/hint jobs, clocks, and audio.
class ChessApp {
public:
    // Initializes the window, audio, textures, font, and game state.
    ChessApp(const chess::Board& initialBoard, bool hiddenWindow);

    // Unloads loaded textures, font, sounds, audio device, and window.
    ~ChessApp();

    // Runs the interactive main loop until the user closes the window.
    void run();

    // Runs synchronous evaluation, renders the board/eval bar/panel, and saves a screenshot.
    void take_snapshot(const std::string& outputPath);

    // Draws the startup setup overlay with default choices and saves a screenshot.
    void take_snapshot_setup(const std::string& outputPath);

    // Analyzes 'uciMove' at the initial board with level 4 settings and saves a screenshot.
    void take_snapshot_teach(const std::string& uciMove, const std::string& outputPath);

    // Selects "network" or "handwritten" evaluator explicitly (used by snapshot CLI flag).
    void set_eval_source(const std::string& mode);

    // Runs one frame of clock update, job polling, input handling, and rendering.
    void step_frame();

private:
    // Loads assets/nets/nnue_v1.bin if present; falls back cleanly if missing or corrupt.
    void load_network_evaluator();

    // Returns the active Evaluator pointer (never null).
    const chess::Evaluator* active_evaluator() const;

    // Returns true if playing against the AI (either fixed-level or adaptive).
    bool is_vs_ai_mode() const;

    // Loads and saves the adaptive RatingProfile via desktop file or browser localStorage.
    void load_rating_profile();
    void save_rating_profile();

    // Applies and persists rating changes once when a rated Adaptive AI game finishes.
    void maybe_finalize_rated_game();

    // Parses and loads either PGN or single-line FEN text into the active game.
    void load_game_from_text(const std::string& content, const std::string& successBanner);

    // Builds PGN text for the current game state.
    std::string build_pgn_string() const;

    // Loads the piece PNG textures from the assets folder.
    void load_piece_textures();

    // Loads the UI font from the assets folder.
    void load_ui_font();

    // Initializes audio and loads the 7 sound effects if audio is available.
    void load_sounds();

    // Starts a background eval-bar search for the current board position.
    void trigger_eval();

    // Starts an AI move search if it is currently the AI's turn in an ongoing game.
    void maybe_start_ai_turn();

    // Polls background workers (eval bar, AI/hint job, teaching job) and applies finished results.
    void update_background_jobs();

    // Updates live clock countdown and detects time-forfeit flagging.
    void update_clock();

    // Returns true if the game has ended (checkmate, stalemate, 50-move, or time forfeit).
    bool is_game_over() const;

    // Returns true if it is currently the AI's turn to move.
    bool is_ai_turn() const;

    // Starts a fresh game using the current SetupMenu configuration.
    void start_configured_game();

    // Returns the Texture2D corresponding to a chess Piece (or empty texture for None).
    const Texture2D& texture_for_piece(chess::Piece p) const;

    // Handles keyboard shortcuts, mouse clicks, and scroll wheel events.
    void handle_input();

    // Handles mouse clicks on the board squares or promotion dialog.
    void handle_board_click(Vector2 mouse);

    // Handles mouse clicks on the side panel buttons.
    void handle_button_click(Vector2 mouse);

    // Plays 'move' into the game, charges the clock, triggers sounds/eval/teach/AI.
    void apply_gui_move(const chess::Move& move, bool isHumanMove);

    // Opens the New Game setup overlay.
    void action_new_game();

    // Undoes the previous move (or full turn in AI mode) when no clock is active.
    void action_undo();

    // Redoes the next move (or full turn in AI mode) when no clock is active.
    void action_redo();

    // Toggles whether White or Black is at the bottom of the board.
    void action_flip();

    // Saves the current game as PGN into saves/game.pgn.
    void action_save_pgn();

    // Loads saves/game.pgn if present, otherwise saves/game.fen.
    void action_load_game();

    // Requests a hint for the current human player.
    void action_hint();

    // Sets a temporary status banner message shown in the side panel for 2 seconds.
    void set_banner(const std::string& message);

    // Renders two frames, calls TakeScreenshot, and saves/crops to outputPath.
    void save_window_screenshot(const std::string& outputPath);

    // Converts board square (0..63) to top-left pixel coordinates on screen.
    Vector2 square_to_screen(int sq) const;

    // Converts a screen position to a board square (0..63), or -1 if outside the board.
    int screen_to_square(Vector2 pos) const;

    // Draws the full frame (eval bar, board, panel, promotion prompt, and setup overlay).
    void draw_frame() const;

    // Draws the 8x8 board, coordinates, square highlights, hint highlight, legal dots, and pieces.
    void draw_board() const;

    // Draws the right-hand side panel (turn, status, clocks, eval, teaching/hint, SAN list, buttons).
    void draw_side_panel() const;

    // Draws the modal promotion chooser when a promotion move awaits piece choice.
    void draw_promotion_dialog() const;

    // Draws text using the loaded font with consistent spacing.
    void draw_text(const std::string& text, float x, float y, float fontSize, Color color) const;

    chess::Game game_;
    bool flipped_ = false;
    bool showEvalBar_ = true;
    int selectedSquare_ = chess::kNoSquare;
    std::vector<chess::Move> legalForSelected_;

    // Game mode & setup state.
    SetupMenu setupMenu_;
    bool showSetup_ = false;
    PlayMode mode_ = PlayMode::HumanVsHuman;
    chess::Color humanColor_ = chess::Color::White;
    int aiLevel_ = 4;

    // Adaptive rating state.
    chess::RatingProfile ratingProfile_{};
    bool ratingStorageAvailable_ = true;
    bool undoUsed_ = false;
    bool gameRatedApplied_ = false;
    std::string ratingResultLine_;

    // Chess clock state.
    chess::ClockState clock_ = chess::make_clock_none();
    std::chrono::steady_clock::time_point turnStartTime_{};
    bool flagged_ = false;
    chess::Color flaggedColor_ = chess::Color::White;

    // Promotion choice dialog state.
    bool promotionPending_ = false;
    uint8_t promoFrom_ = 0;
    uint8_t promoTo_ = 0;

    // Teaching mode & hint state.
    bool teachingEnabled_ = false;
    bool hasTeachResult_ = false;
    chess::Board teachBoardBefore_{};
    chess::TeachResult teachResult_{};

    bool hasHint_ = false;
    chess::Move hintMove_{};
    std::string hintSan_;

    // Move list scroll offset (in rows from the top of the visible window).
    int moveScrollRow_ = 0;

    // 2-second feedback message on the side panel.
    std::string bannerMessage_;
    double bannerExpireTime_ = 0.0;

    // Background workers and latest evaluation state.
    chess::HandwrittenEvaluator handwrittenEval_;
    std::unique_ptr<chess::NetEvaluator> netEval_;
    bool useNetworkEval_ = true;
    bool networkMissingWarning_ = false;
    EvalWorker evalWorker_;
    AiJob aiJob_;
    AiJob teachJob_;
    bool hasEvalResult_ = false;
    chess::SearchResult evalResult_{};
    double evalElapsedSec_ = 0.0;

    // Loaded assets.
    Font font_{};
    bool hasCustomFont_ = false;
    Texture2D pieceTextures_[13]{};  // Indexed by chess::Piece (1..12).

    bool audioReady_ = false;
    Sound sndMove_{};
    Sound sndCapture_{};
    Sound sndCastle_{};
    Sound sndPromotion_{};
    Sound sndCheck_{};
    Sound sndGameStart_{};
    Sound sndGameEnd_{};
};

}  // namespace chess_gui

#endif  // CHESS_GUI_APP_H
