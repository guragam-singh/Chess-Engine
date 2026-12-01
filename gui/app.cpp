// Initial desktop GUI layout and worker integration.
#include "app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "attacks.h"
#include "eval.h"
#include "eval_bar.h"
#include "fen.h"
#include "movegen.h"
#include "notation.h"
#include "opponent.h"
#include "pgn.h"
#include "san.h"
#include "theme.h"

#ifdef __EMSCRIPTEN__
namespace {

bool gWebLoadPending = false;
std::string gWebLoadText;

EM_JS(int, js_storage_available, (), {
    try {
        var k = '__enbolik_test__';
        window.localStorage.setItem(k, '1');
        window.localStorage.removeItem(k);
        return 1;
    } catch (e) {
        return 0;
    }
});

EM_JS(char*, js_load_profile_str, (), {
    try {
        var v = window.localStorage.getItem('enboliK_chess_profile');
        if (v === null) return 0;
        return stringToNewUTF8(v);
    } catch (e) {
        return 0;
    }
});

EM_JS(int, js_save_profile_str, (const char* text), {
    try {
        window.localStorage.setItem('enboliK_chess_profile', UTF8ToString(text));
        return 1;
    } catch (e) {
        return 0;
    }
});

EM_JS(void, js_download_pgn, (const char* text), {
    var content = UTF8ToString(text);
    var blob = new Blob([content], { type: 'application/x-chess-pgn' });
    var url = URL.createObjectURL(blob);
    var a = document.createElement('a');
    a.href = url;
    a.download = 'game.pgn';
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    URL.revokeObjectURL(url);
});

EM_JS(void, js_open_file_picker, (), {
    var input = document.createElement('input');
    input.type = 'file';
    input.accept = '.pgn,.fen';
    input.onchange = function(ev) {
        var file = ev.target.files && ev.target.files[0];
        if (!file) return;
        var reader = new FileReader();
        reader.onload = function() {
            var txt = (typeof reader.result === "string") ? reader.result : "";
            Module.ccall("web_load_text", null, ["string"], [txt]);
        };
        reader.readAsText(file);
    };
    input.click();
});

void web_main_loop_callback(void* arg) {
    static_cast<chess_gui::ChessApp*>(arg)->step_frame();
}

}  // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE
void web_load_text(const char* text) {
    if (text != nullptr) {
        gWebLoadText = text;
        gWebLoadPending = true;
    }
}
}
#endif

namespace chess_gui {

namespace {

// Layout constants for the side panel and promotion modal.
constexpr float kBtnWidth = 182.0f;
constexpr float kBtnHeight = 44.0f;
constexpr float kBtnGapX = 16.0f;
constexpr float kBtnGapY = 8.0f;
constexpr float kButtonsTopY = 532.0f;
constexpr int kMaxVisibleMoveRows = 5;
constexpr bool kDefaultToNetwork = true;

constexpr float kPromoBoxX = static_cast<float>(theme::kBoardMargin) + 110.0f;
constexpr float kPromoBoxY = static_cast<float>(theme::kBoardTop) + 245.0f;
constexpr float kPromoBoxW = 420.0f;
constexpr float kPromoBoxH = 150.0f;
constexpr float kPromoBtnW = 90.0f;
constexpr float kPromoBtnH = 92.0f;
constexpr float kPromoBtnGap = 10.0f;
constexpr float kPromoBtnStartX = kPromoBoxX + 15.0f;
constexpr float kPromoBtnY = kPromoBoxY + 45.0f;

// Resolves a relative asset path, checking next to the executable first and then the working directory.
std::string resolve_asset_path(const std::string& relativePath) {
    namespace fs = std::filesystem;
    const char* appDirRaw = GetApplicationDirectory();
    if (appDirRaw != nullptr) {
        fs::path candidate = fs::path(appDirRaw) / relativePath;
        if (fs::exists(candidate)) {
            return candidate.string();
        }
    }
    fs::path cwdCandidate = fs::path(relativePath);
    if (fs::exists(cwdCandidate)) {
        return cwdCandidate.string();
    }
    return relativePath;
}

// Returns the Rectangle for one of the 6 side-panel buttons (index 0..5).
Rectangle panel_button_rect(int index) {
    const int col = index % 2;
    const int row = index / 2;
    const float x = static_cast<float>(theme::kPanelX) + static_cast<float>(col) * (kBtnWidth + kBtnGapX);
    const float y = kButtonsTopY + static_cast<float>(row) * (kBtnHeight + kBtnGapY);
    return Rectangle{x, y, kBtnWidth, kBtnHeight};
}

// Returns the Rectangle for one of the 4 promotion buttons (index 0..3).
Rectangle promo_button_rect(int index) {
    const float x = kPromoBtnStartX + static_cast<float>(index) * (kPromoBtnW + kPromoBtnGap);
    return Rectangle{x, kPromoBtnY, kPromoBtnW, kPromoBtnH};
}

// Returns the PGN result string corresponding to the current board or clock flag state.
std::string pgn_result_for_game(const chess::Board& board, bool flagged, chess::Color flaggedColor) {
    if (flagged) {
        return (flaggedColor == chess::Color::White) ? "0-1" : "1-0";
    }
    const chess::GameStatus st = chess::get_status(board);
    if (st == chess::GameStatus::Checkmate) {
        return (board.sideToMove == chess::Color::White) ? "0-1" : "1-0";
    }
    if (st == chess::GameStatus::Stalemate || st == chess::GameStatus::FiftyMoveDraw) {
        return "1/2-1/2";
    }
    return "*";
}

// Formats a clock remaining time in ms as m:ss (or tenths under 10 seconds).
std::string format_clock_ms(long long ms) {
    if (ms <= 0) {
        return "0.0";
    }
    if (ms < 10000) {
        const long long tenths = ms / 100;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%lld.%lld", tenths / 10, tenths % 10);
        return std::string(buf);
    }
    const long long totalSec = ms / 1000;
    const long long mins = totalSec / 60;
    const long long secs = totalSec % 60;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%lld:%02lld", mins, secs);
    return std::string(buf);
}

// Formats a node count in a compact human-readable form (e.g. "4.2M" or "420.5K").
std::string format_node_count(unsigned long long nodes) {
    char buf[64];
    if (nodes >= 1000000ULL) {
        std::snprintf(buf, sizeof(buf), "%.1fM", static_cast<double>(nodes) / 1000000.0);
    } else if (nodes >= 1000ULL) {
        std::snprintf(buf, sizeof(buf), "%.1fK", static_cast<double>(nodes) / 1000.0);
    } else {
        std::snprintf(buf, sizeof(buf), "%llu", nodes);
    }
    return std::string(buf);
}

// Formats up to the first 5 moves of the principal variation in SAN notation.
std::string format_pv_san(const chess::Board& startBoard, const std::vector<chess::Move>& pv) {
    if (pv.empty()) {
        return "-";
    }
    chess::Board b = startBoard;
    std::string out;
    const size_t count = std::min<size_t>(5, pv.size());
    for (size_t i = 0; i < count; ++i) {
        if (i > 0) {
            out += ' ';
        }
        out += chess::move_to_san(b, pv[i]);
        b = chess::make_move(b, pv[i]);
    }
    return out;
}

// Represents one row in the two-column SAN move list.
struct MoveListRow {
    int moveNumber = 1;
    std::string whiteSan;
    std::string blackSan;
};

// Builds at most the last 20 half-moves formatted into two-column SAN rows.
std::vector<MoveListRow> build_recent_move_rows(const chess::Game& game) {
    std::vector<MoveListRow> rows;
    if (game.current == 0) {
        return rows;
    }

    const size_t startIdx = (game.current > 20) ? (game.current - 20) : 0;
    for (size_t i = startIdx; i < game.current; ++i) {
        const chess::Board& b = game.boards[i];
        const std::string san = chess::move_to_san(b, game.moves[i]);
        if (b.sideToMove == chess::Color::White) {
            rows.push_back(MoveListRow{b.fullmoveNumber, san, ""});
        } else {
            if (rows.empty() || rows.back().moveNumber != b.fullmoveNumber || !rows.back().blackSan.empty()) {
                rows.push_back(MoveListRow{b.fullmoveNumber, "...", san});
            } else {
                rows.back().blackSan = san;
            }
        }
    }
    return rows;
}

}  // namespace

// Initializes the window, audio, textures, font, and game state.
ChessApp::ChessApp(const chess::Board& initialBoard, bool hiddenWindow)
    : game_(chess::make_game(initialBoard)),
      turnStartTime_(std::chrono::steady_clock::now()) {
    unsigned int flags = FLAG_MSAA_4X_HINT;
    if (hiddenWindow) {
        flags |= FLAG_WINDOW_HIDDEN;
    }
    SetConfigFlags(flags);
    InitWindow(theme::kWindowWidth, theme::kWindowHeight, "EnboliK Chess");
    SetExitKey(0);
    SetTargetFPS(60);

    load_ui_font();
    load_piece_textures();
    load_sounds();
    load_network_evaluator();
    load_rating_profile();
}

// Loads assets/nets/nnue_v1.bin if present; falls back cleanly if missing or corrupt.
void ChessApp::load_network_evaluator() {
    namespace fs = std::filesystem;
    const std::string netPath = resolve_asset_path("assets/nets/nnue_v1.bin");
    if (fs::exists(netPath)) {
        try {
            netEval_ = std::make_unique<chess::NetEvaluator>(netPath);
        } catch (const std::exception& ex) {
            std::cerr << "Warning: failed to load network '" << netPath
                      << "': " << ex.what() << "; using hand-written evaluation.\n";
            netEval_.reset();
        }
    }

    if (kDefaultToNetwork) {
        if (netEval_) {
            useNetworkEval_ = true;
            networkMissingWarning_ = false;
        } else {
            useNetworkEval_ = false;
            networkMissingWarning_ = true;
            std::cerr << "Warning: network not found, using hand-written evaluation.\n";
        }
    } else {
        useNetworkEval_ = false;
        networkMissingWarning_ = false;
    }
}

// Selects "network" or "handwritten" evaluator explicitly (used by snapshot CLI flag).
void ChessApp::set_eval_source(const std::string& mode) {
    if (mode == "handwritten") {
        useNetworkEval_ = false;
        networkMissingWarning_ = false;
        return;
    }
    if (mode == "network") {
        if (!netEval_) {
            throw std::runtime_error("network file assets/nets/nnue_v1.bin not found");
        }
        useNetworkEval_ = true;
        networkMissingWarning_ = false;
        return;
    }
    throw std::invalid_argument("Invalid --eval source: '" + mode + "'");
}

// Returns the active Evaluator pointer (never null).
const chess::Evaluator* ChessApp::active_evaluator() const {
    if (useNetworkEval_ && netEval_) {
        return netEval_.get();
    }
    return &handwrittenEval_;
}

// Unloads loaded textures, font, sounds, audio device, and window.
ChessApp::~ChessApp() {
    aiJob_.cancel();
    teachJob_.cancel();
    evalWorker_.stop();
    for (int i = 1; i <= 12; ++i) {
        if (pieceTextures_[i].id != 0) {
            UnloadTexture(pieceTextures_[i]);
        }
    }
    if (hasCustomFont_) {
        UnloadFont(font_);
    }
    if (audioReady_) {
        UnloadSound(sndMove_);
        UnloadSound(sndCapture_);
        UnloadSound(sndCastle_);
        UnloadSound(sndPromotion_);
        UnloadSound(sndCheck_);
        UnloadSound(sndGameStart_);
        UnloadSound(sndGameEnd_);
        CloseAudioDevice();
    }
    CloseWindow();
}

// Loads the piece PNG textures from the assets folder.
void ChessApp::load_piece_textures() {
    struct PieceAsset {
        chess::Piece piece;
        const char* file;
    };
    static constexpr PieceAsset kAssets[12] = {
        {chess::Piece::WP, "assets/pieces/clash/wp.png"},
        {chess::Piece::WN, "assets/pieces/clash/wn.png"},
        {chess::Piece::WB, "assets/pieces/clash/wb.png"},
        {chess::Piece::WR, "assets/pieces/clash/wr.png"},
        {chess::Piece::WQ, "assets/pieces/clash/wq.png"},
        {chess::Piece::WK, "assets/pieces/clash/wk.png"},
        {chess::Piece::BP, "assets/pieces/clash/bp.png"},
        {chess::Piece::BN, "assets/pieces/clash/bn.png"},
        {chess::Piece::BB, "assets/pieces/clash/bb.png"},
        {chess::Piece::BR, "assets/pieces/clash/br.png"},
        {chess::Piece::BQ, "assets/pieces/clash/bq.png"},
        {chess::Piece::BK, "assets/pieces/clash/bk.png"}
    };

    for (const PieceAsset& item : kAssets) {
        const std::string path = resolve_asset_path(item.file);
        Image img = LoadImage(path.c_str());
        if (img.data == nullptr) {
            std::cerr << "Warning: failed to load piece image: " << path << '\n';
            continue;
        }
        Texture2D tex = LoadTextureFromImage(img);
        UnloadImage(img);
        if (tex.id != 0) {
            SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
            pieceTextures_[static_cast<int>(item.piece)] = tex;
        }
    }
}

// Loads the UI font from the assets folder.
void ChessApp::load_ui_font() {
    const std::string fontPath = resolve_asset_path("assets/fonts/Inter_24pt-Regular.ttf");
    font_ = LoadFontEx(fontPath.c_str(), 32, nullptr, 0);
    if (font_.texture.id != 0) {
        SetTextureFilter(font_.texture, TEXTURE_FILTER_BILINEAR);
        hasCustomFont_ = true;
    } else {
        std::cerr << "Warning: failed to load font: " << fontPath << '\n';
        font_ = GetFontDefault();
        hasCustomFont_ = false;
    }
}

// Initializes audio and loads the 7 sound effects if audio is available.
void ChessApp::load_sounds() {
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        std::cerr << "Warning: failed to initialize audio device; continuing without sound.\n";
        audioReady_ = false;
        return;
    }
    audioReady_ = true;

    sndMove_      = LoadSound(resolve_asset_path("assets/sounds/drop_002.ogg").c_str());
    sndCapture_   = LoadSound(resolve_asset_path("assets/sounds/drop_004.ogg").c_str());
    sndCastle_    = LoadSound(resolve_asset_path("assets/sounds/switch_004.ogg").c_str());
    sndPromotion_ = LoadSound(resolve_asset_path("assets/sounds/confirmation_002.ogg").c_str());
    sndCheck_     = LoadSound(resolve_asset_path("assets/sounds/error_002.ogg").c_str());
    sndGameStart_ = LoadSound(resolve_asset_path("assets/sounds/open_002.ogg").c_str());
    sndGameEnd_   = LoadSound(resolve_asset_path("assets/sounds/maximize_006.ogg").c_str());
}

// Starts a background eval-bar search for the current board position.
void ChessApp::trigger_eval() {
    evalWorker_.start(chess::current_board(game_), active_evaluator());
}

// Starts an AI move search if it is currently the AI's turn in an ongoing game.
void ChessApp::maybe_start_ai_turn() {
    if (showSetup_ || is_game_over() || !is_ai_turn()) {
        return;
    }
    const chess::Board& board = chess::current_board(game_);
    const chess::AiLevel cfg = chess::get_ai_level(aiLevel_);

    long long clockBudget = 1000000000LL;
    if (clock_.enabled) {
        const long long rem = (board.sideToMove == chess::Color::White)
                                  ? clock_.white_ms
                                  : clock_.black_ms;
        clockBudget = rem / 30 + clock_.increment_ms;
    }
    const unsigned int seed = 1000U + static_cast<unsigned int>(game_.current);
    aiJob_.start_ai_move(board, cfg, seed, clockBudget, active_evaluator());
}

// Polls background workers (eval bar, AI/hint job, teaching job) and applies finished results.
void ChessApp::update_background_jobs() {
    if (evalWorker_.get_latest(evalResult_, evalElapsedSec_)) {
        hasEvalResult_ = true;
    }

    JobResult aiRes;
    if (aiJob_.poll(aiRes)) {
        if (aiRes.kind == JobKind::AiMove && aiRes.hasAiMove &&
            !showSetup_ && !is_game_over() && is_ai_turn()) {
            apply_gui_move(aiRes.aiMove, false);
        } else if (aiRes.kind == JobKind::Hint && aiRes.hasHintResult && !showSetup_) {
            hintMove_ = aiRes.hintResult.best_move;
            hintSan_ = chess::move_to_san(chess::current_board(game_), hintMove_);
            hasHint_ = true;
        }
    }

    JobResult teachRes;
    if (teachJob_.poll(teachRes)) {
        if (teachRes.kind == JobKind::Teach && teachRes.hasTeachResult && !showSetup_) {
            teachResult_ = teachRes.teachResult;
            hasTeachResult_ = true;
        }
    }
}

// Updates live clock countdown and detects time-forfeit flagging.
void ChessApp::update_clock() {
    if (showSetup_ || !clock_.enabled || is_game_over()) {
        return;
    }
    const chess::Board& board = chess::current_board(game_);
    const auto now = std::chrono::steady_clock::now();
    const long long elapsed =
        std::chrono::duration_cast<std::chrono::milliseconds>(now - turnStartTime_).count();
    const long long remaining = (board.sideToMove == chess::Color::White)
                                    ? clock_.white_ms
                                    : clock_.black_ms;
    if (remaining - elapsed <= 0) {
        chess::charge_clock(clock_, board.sideToMove, elapsed);
        flagged_ = true;
        flaggedColor_ = board.sideToMove;
        aiJob_.cancel();
        if (audioReady_) {
            PlaySound(sndGameEnd_);
        }
        maybe_finalize_rated_game();
    }
}

// Returns true if playing against the AI (either fixed-level or adaptive).
bool ChessApp::is_vs_ai_mode() const {
    return mode_ == PlayMode::HumanVsAi || mode_ == PlayMode::AdaptiveAi;
}

// Returns true if the game has ended (checkmate, stalemate, 50-move, or time forfeit).
bool ChessApp::is_game_over() const {
    if (flagged_) {
        return true;
    }
    return chess::get_status(chess::current_board(game_)) != chess::GameStatus::Ongoing;
}

// Returns true if it is currently the AI's turn to move.
bool ChessApp::is_ai_turn() const {
    if (!is_vs_ai_mode()) {
        return false;
    }
    return chess::current_board(game_).sideToMove != humanColor_;
}

// Loads the adaptive RatingProfile via desktop file or browser localStorage.
void ChessApp::load_rating_profile() {
#ifdef __EMSCRIPTEN__
    if (js_storage_available() == 0) {
        ratingStorageAvailable_ = false;
        return;
    }
    ratingStorageAvailable_ = true;
    char* raw = js_load_profile_str();
    if (raw != nullptr) {
        const std::string text(raw);
        std::free(raw);
        try {
            ratingProfile_ = chess::parse_profile(text);
        } catch (const std::exception& ex) {
            std::cerr << "Warning: failed to parse stored rating profile: " << ex.what() << '\n';
            ratingProfile_ = chess::make_default_profile();
        }
    }
#else
    namespace fs = std::filesystem;
    ratingStorageAvailable_ = true;
    if (!fs::exists("saves/profile.txt")) {
        ratingProfile_ = chess::make_default_profile();
        return;
    }
    std::ifstream in("saves/profile.txt");
    if (!in) {
        return;
    }
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    try {
        ratingProfile_ = chess::parse_profile(text);
    } catch (const std::exception& ex) {
        std::cerr << "Warning: failed to parse saves/profile.txt: " << ex.what() << '\n';
        ratingProfile_ = chess::make_default_profile();
    }
#endif
}

// Persists the adaptive RatingProfile via desktop file or browser localStorage.
void ChessApp::save_rating_profile() {
    const std::string text = chess::serialize_profile(ratingProfile_);
#ifdef __EMSCRIPTEN__
    if (js_save_profile_str(text.c_str()) == 0) {
        ratingStorageAvailable_ = false;
    }
#else
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories("saves", ec);
    std::ofstream out("saves/profile.txt", std::ios::binary);
    if (out) {
        out << text;
    }
#endif
}

// Applies and persists rating changes once when a rated Adaptive AI game finishes.
void ChessApp::maybe_finalize_rated_game() {
    if (mode_ != PlayMode::AdaptiveAi || showSetup_ || gameRatedApplied_ || !is_game_over()) {
        return;
    }
    gameRatedApplied_ = true;

    if (undoUsed_) {
        ratingResultLine_ = "Rating not changed: undo was used";
        return;
    }

    chess::GameScore score = chess::GameScore::Draw;
    if (flagged_) {
        score = (flaggedColor_ == humanColor_) ? chess::GameScore::Loss : chess::GameScore::Win;
    } else {
        const chess::Board& board = chess::current_board(game_);
        const chess::GameStatus status = chess::get_status(board);
        if (status == chess::GameStatus::Checkmate) {
            const chess::Color winner =
                (board.sideToMove == chess::Color::White) ? chess::Color::Black : chess::Color::White;
            score = (winner == humanColor_) ? chess::GameScore::Win : chess::GameScore::Loss;
        } else {
            score = chess::GameScore::Draw;
        }
    }

    const long oldRounded = std::lround(ratingProfile_.player_rating);
    chess::apply_rated_game(ratingProfile_, aiLevel_, score);
    const long newRounded = std::lround(ratingProfile_.player_rating);
    const long diff = newRounded - oldRounded;
    save_rating_profile();

    char buf[64];
    std::snprintf(buf, sizeof(buf), "Rating: %ld -> %ld (%+ld)", oldRounded, newRounded, diff);
    ratingResultLine_ = buf;
}

// Starts a fresh game using the current SetupMenu configuration.
void ChessApp::start_configured_game() {
    aiJob_.cancel();
    teachJob_.cancel();

    const GameConfig& cfg = setupMenu_.config();
    mode_ = cfg.mode;
    aiLevel_ = cfg.aiLevel;
    humanColor_ = is_vs_ai_mode()
                      ? resolve_human_color(cfg.colorChoice)
                      : chess::Color::White;
    clock_ = make_clock_from_preset(cfg.clockPreset);
    flipped_ = (is_vs_ai_mode() && humanColor_ == chess::Color::Black);

    undoUsed_ = false;
    gameRatedApplied_ = false;
    ratingResultLine_.clear();

    if (mode_ == PlayMode::AdaptiveAi) {
        load_rating_profile();
        aiLevel_ = chess::choose_adaptive_level(ratingProfile_, theme::ADAPTIVE_OFFSET);
    }

    game_ = chess::make_game(chess::make_start_position());
    selectedSquare_ = chess::kNoSquare;
    legalForSelected_.clear();
    promotionPending_ = false;
    flagged_ = false;
    hasTeachResult_ = false;
    hasHint_ = false;
    moveScrollRow_ = 0;
    turnStartTime_ = std::chrono::steady_clock::now();
    showSetup_ = false;

    if (audioReady_) {
        PlaySound(sndGameStart_);
    }
    trigger_eval();
    maybe_start_ai_turn();
}

// Returns the Texture2D corresponding to a chess Piece (or empty texture for None).
const Texture2D& ChessApp::texture_for_piece(chess::Piece p) const {
    return pieceTextures_[static_cast<int>(p)];
}

// Runs one frame of clock update, job polling, input handling, and rendering.
void ChessApp::step_frame() {
#ifdef __EMSCRIPTEN__
    if (gWebLoadPending) {
        gWebLoadPending = false;
        const std::string content = std::move(gWebLoadText);
        gWebLoadText.clear();
        load_game_from_text(content, "Loaded file");
    }
#endif
    update_clock();
    update_background_jobs();
    handle_input();
    BeginDrawing();
    draw_frame();
    EndDrawing();
}

// Runs the interactive main loop until the user closes the window.
void ChessApp::run() {
    showSetup_ = true;
    trigger_eval();

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(&web_main_loop_callback, this, 0, true);
#else
    while (!WindowShouldClose()) {
        step_frame();
    }

    aiJob_.cancel();
    teachJob_.cancel();
    evalWorker_.stop();
#endif
}

// Renders two frames, calls TakeScreenshot, and saves/crops to outputPath.
void ChessApp::save_window_screenshot(const std::string& outputPath) {
    namespace fs = std::filesystem;

    for (int frame = 0; frame < 2; ++frame) {
        BeginDrawing();
        draw_frame();
        EndDrawing();
    }

    const fs::path target(outputPath);
    if (target.has_parent_path()) {
        fs::create_directories(target.parent_path());
    }

    const std::string fileOnly = target.filename().string();
    TakeScreenshot(fileOnly.c_str());

    const fs::path writtenPath = fs::current_path() / fileOnly;
    if (fs::exists(writtenPath) && fs::absolute(writtenPath) != fs::absolute(target)) {
        std::error_code ec;
        fs::rename(writtenPath, target, ec);
        if (ec) {
            fs::copy_file(writtenPath, target, fs::copy_options::overwrite_existing, ec);
            fs::remove(writtenPath, ec);
        }
    }

    Image saved = LoadImage(target.string().c_str());
    if (saved.data != nullptr) {
        if (saved.width > theme::kWindowWidth || saved.height > theme::kWindowHeight) {
            const float cropY = static_cast<float>(saved.height - theme::kWindowHeight);
            ImageCrop(&saved, Rectangle{0.0f, cropY,
                                        static_cast<float>(theme::kWindowWidth),
                                        static_cast<float>(theme::kWindowHeight)});
            ExportImage(saved, target.string().c_str());
        }
        UnloadImage(saved);
    }
}

// Runs synchronous evaluation, renders the board/eval bar/panel, and saves a screenshot.
void ChessApp::take_snapshot(const std::string& outputPath) {
    showSetup_ = false;
    chess::SearchLimits limits;
    limits.max_depth = 64;
    limits.time_ms = theme::EVAL_TIME_MS;
    limits.evaluator = active_evaluator();

    const auto t0 = std::chrono::steady_clock::now();
    evalResult_ = chess::find_best_move(chess::current_board(game_), limits);
    const auto t1 = std::chrono::steady_clock::now();
    evalElapsedSec_ = std::chrono::duration<double>(t1 - t0).count();
    hasEvalResult_ = true;

    save_window_screenshot(outputPath);
}

// Draws the startup setup overlay with default choices and saves a screenshot.
void ChessApp::take_snapshot_setup(const std::string& outputPath) {
    showSetup_ = true;
    save_window_screenshot(outputPath);
}

// Analyzes 'uciMove' at the initial board with level 4 settings and saves a screenshot.
void ChessApp::take_snapshot_teach(const std::string& uciMove, const std::string& outputPath) {
    showSetup_ = false;
    teachingEnabled_ = true;
    const chess::Board& board = chess::current_board(game_);
    const chess::Move played = chess::parse_uci_move(board, uciMove);
    const chess::AiLevel lv4 = chess::get_ai_level(4);

    teachBoardBefore_ = board;
    teachResult_ = chess::analyze_move(
        board, played, lv4.max_depth, lv4.time_ms, nullptr, active_evaluator());
    hasTeachResult_ = true;

    chess::SearchLimits limits;
    limits.max_depth = lv4.max_depth;
    limits.time_ms = lv4.time_ms;
    limits.evaluator = active_evaluator();
    const auto t0 = std::chrono::steady_clock::now();
    evalResult_ = chess::find_best_move(board, limits);
    const auto t1 = std::chrono::steady_clock::now();
    evalElapsedSec_ = std::chrono::duration<double>(t1 - t0).count();
    hasEvalResult_ = true;

    save_window_screenshot(outputPath);
}

// Handles keyboard shortcuts, mouse clicks, and scroll wheel events.
void ChessApp::handle_input() {
    if (showSetup_) {
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (setupMenu_.handle_click(GetMousePosition())) {
                start_configured_game();
            }
        }
        return;
    }

    if (IsKeyPressed(KEY_ESCAPE)) {
        promotionPending_ = false;
        selectedSquare_ = chess::kNoSquare;
        legalForSelected_.clear();
    }
    if (IsKeyPressed(KEY_E)) {
        showEvalBar_ = !showEvalBar_;
    }
    if (IsKeyPressed(KEY_V)) {
        if (netEval_) {
            useNetworkEval_ = !useNetworkEval_;
            set_banner(useNetworkEval_ ? "Eval source: Network" : "Eval source: Hand-written");
            trigger_eval();
        } else {
            useNetworkEval_ = false;
            set_banner("Network not found; using hand-written");
        }
    }
    if (IsKeyPressed(KEY_N)) {
        action_new_game();
    }
    if (IsKeyPressed(KEY_T)) {
        teachingEnabled_ = !teachingEnabled_;
        if (!teachingEnabled_) {
            teachJob_.cancel();
            hasTeachResult_ = false;
        }
    }
    if (IsKeyPressed(KEY_H)) {
        action_hint();
    }
    if (IsKeyPressed(KEY_Z)) {
        action_undo();
    }
    if (IsKeyPressed(KEY_Y)) {
        action_redo();
    }
    if (IsKeyPressed(KEY_F)) {
        action_flip();
    }
    if (IsKeyPressed(KEY_S)) {
        action_save_pgn();
    }
    if (IsKeyPressed(KEY_L)) {
        action_load_game();
    }

    // Mouse wheel scrolls the SAN move list when hovering over the move list region.
    const float wheel = GetMouseWheelMove();
    if (wheel != 0.0f) {
        const Rectangle listBox{static_cast<float>(theme::kPanelX), 348.0f,
                                static_cast<float>(theme::kPanelWidth), 158.0f};
        if (CheckCollisionPointRec(GetMousePosition(), listBox)) {
            const std::vector<MoveListRow> rows = build_recent_move_rows(game_);
            const int maxScroll = std::max(0, static_cast<int>(rows.size()) - kMaxVisibleMoveRows);
            moveScrollRow_ -= static_cast<int>(wheel);
            moveScrollRow_ = std::clamp(moveScrollRow_, 0, maxScroll);
        }
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        promotionPending_ = false;
        selectedSquare_ = chess::kNoSquare;
        legalForSelected_.clear();
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        const Vector2 mouse = GetMousePosition();
        handle_button_click(mouse);
        handle_board_click(mouse);
    }
}

// Handles mouse clicks on the board squares or promotion dialog.
void ChessApp::handle_board_click(Vector2 mouse) {
    if (is_game_over() || is_ai_turn()) {
        return;
    }

    const chess::Board& board = chess::current_board(game_);

    if (promotionPending_) {
        static constexpr chess::PieceType kPromoChoices[4] = {
            chess::PieceType::Queen,
            chess::PieceType::Rook,
            chess::PieceType::Bishop,
            chess::PieceType::Knight
        };
        for (int i = 0; i < 4; ++i) {
            if (CheckCollisionPointRec(mouse, promo_button_rect(i))) {
                const chess::Piece targetPromo = chess::make_piece(board.sideToMove, kPromoChoices[i]);
                for (const chess::Move& m : legalForSelected_) {
                    if (m.from == promoFrom_ && m.to == promoTo_ &&
                        (m.flags & chess::kPromotion) != 0 && m.promotion == targetPromo) {
                        apply_gui_move(m, true);
                        break;
                    }
                }
                promotionPending_ = false;
                selectedSquare_ = chess::kNoSquare;
                legalForSelected_.clear();
                return;
            }
        }
        return;
    }

    const int sq = screen_to_square(mouse);
    if (sq == chess::kNoSquare) {
        selectedSquare_ = chess::kNoSquare;
        legalForSelected_.clear();
        return;
    }

    // Check if the clicked square is a legal destination for the currently selected piece.
    if (selectedSquare_ != chess::kNoSquare) {
        bool hasNormalTarget = false;
        chess::Move normalMove{};
        bool hasPromoTarget = false;

        for (const chess::Move& m : legalForSelected_) {
            if (m.to == sq) {
                if ((m.flags & chess::kPromotion) != 0) {
                    hasPromoTarget = true;
                } else {
                    hasNormalTarget = true;
                    normalMove = m;
                }
            }
        }

        if (hasPromoTarget) {
            promotionPending_ = true;
            promoFrom_ = static_cast<uint8_t>(selectedSquare_);
            promoTo_ = static_cast<uint8_t>(sq);
            return;
        }
        if (hasNormalTarget) {
            apply_gui_move(normalMove, true);
            selectedSquare_ = chess::kNoSquare;
            legalForSelected_.clear();
            return;
        }
    }

    // Otherwise select the clicked square if it holds a piece belonging to the side to move.
    const chess::Piece p = board.squares[sq];
    if (!chess::is_empty(p) && chess::piece_color(p) == board.sideToMove) {
        selectedSquare_ = sq;
        legalForSelected_.clear();
        std::vector<chess::Move> allLegal = chess::generate_legal(board);
        for (const chess::Move& m : allLegal) {
            if (m.from == sq) {
                legalForSelected_.push_back(m);
            }
        }
    } else {
        selectedSquare_ = chess::kNoSquare;
        legalForSelected_.clear();
    }
}

// Handles mouse clicks on the side panel buttons.
void ChessApp::handle_button_click(Vector2 mouse) {
    if (promotionPending_) {
        return;
    }
    for (int i = 0; i < 6; ++i) {
        if (CheckCollisionPointRec(mouse, panel_button_rect(i))) {
            switch (i) {
                case 0: action_new_game(); break;
                case 1: action_flip(); break;
                case 2: action_undo(); break;
                case 3: action_redo(); break;
                case 4: action_save_pgn(); break;
                case 5: action_load_game(); break;
                default: break;
            }
            return;
        }
    }
}

// Plays 'move' into the game, charges the clock, triggers sounds/eval/teach/AI.
void ChessApp::apply_gui_move(const chess::Move& move, bool isHumanMove) {
    const chess::Board before = chess::current_board(game_);
    const chess::Color mover = before.sideToMove;

    if (!chess::play_move(game_, move)) {
        return;
    }

    hasHint_ = false;

    if (clock_.enabled) {
        const auto now = std::chrono::steady_clock::now();
        const long long elapsed =
            std::chrono::duration_cast<std::chrono::milliseconds>(now - turnStartTime_).count();
        chess::charge_clock(clock_, mover, elapsed);
        if (chess::is_flagged(clock_, mover)) {
            flagged_ = true;
            flaggedColor_ = mover;
        }
        turnStartTime_ = now;
    }

    // Keep the move list scrolled to the newest moves.
    const std::vector<MoveListRow> rows = build_recent_move_rows(game_);
    moveScrollRow_ = std::max(0, static_cast<int>(rows.size()) - kMaxVisibleMoveRows);
    trigger_eval();

    if (isHumanMove && teachingEnabled_) {
        hasTeachResult_ = false;
        teachBoardBefore_ = before;
        const int teachDepth = is_vs_ai_mode()
                                   ? chess::get_ai_level(aiLevel_).max_depth
                                   : 4;
        teachJob_.start_teach(before, move, teachDepth, 800, active_evaluator());
    }

    if (audioReady_) {
        if (is_game_over()) {
            PlaySound(sndGameEnd_);
        } else {
            const chess::Board& after = chess::current_board(game_);
            if (chess::is_in_check(after, after.sideToMove)) {
                PlaySound(sndCheck_);
            } else if ((move.flags & chess::kCastle) != 0) {
                PlaySound(sndCastle_);
            } else if ((move.flags & chess::kPromotion) != 0) {
                PlaySound(sndPromotion_);
            } else if ((move.flags & (chess::kCapture | chess::kEnPassant)) != 0) {
                PlaySound(sndCapture_);
            } else {
                PlaySound(sndMove_);
            }
        }
    }

    maybe_finalize_rated_game();
    maybe_start_ai_turn();
}

// Opens the New Game setup overlay.
void ChessApp::action_new_game() {
    aiJob_.cancel();
    teachJob_.cancel();
    showSetup_ = true;
}

// Undoes the previous move (or full turn in AI mode) when no clock is active.
void ChessApp::action_undo() {
    if (clock_.enabled) {
        set_banner("Undo is off while a clock is running");
        return;
    }

    aiJob_.cancel();
    teachJob_.cancel();
    selectedSquare_ = chess::kNoSquare;
    legalForSelected_.clear();
    promotionPending_ = false;
    hasHint_ = false;
    hasTeachResult_ = false;

    if (is_vs_ai_mode()) {
        // Step back to the most recent board where the human is to move.
        size_t target = game_.current;
        bool found = false;
        while (target > 0) {
            --target;
            if (game_.boards[target].sideToMove == humanColor_) {
                found = true;
                break;
            }
        }
        if (found) {
            game_.current = target;
            undoUsed_ = true;
        }
    } else {
        if (!chess::can_undo(game_)) {
            return;
        }
        chess::undo(game_);
        undoUsed_ = true;
    }

    const std::vector<MoveListRow> rows = build_recent_move_rows(game_);
    moveScrollRow_ = std::max(0, static_cast<int>(rows.size()) - kMaxVisibleMoveRows);
    trigger_eval();
}

// Redoes the next move (or full turn in AI mode) when no clock is active.
void ChessApp::action_redo() {
    if (clock_.enabled) {
        set_banner("Undo is off while a clock is running");
        return;
    }

    aiJob_.cancel();
    teachJob_.cancel();
    selectedSquare_ = chess::kNoSquare;
    legalForSelected_.clear();
    promotionPending_ = false;
    hasHint_ = false;
    hasTeachResult_ = false;

    if (is_vs_ai_mode()) {
        size_t target = game_.current + 1;
        bool found = false;
        while (target < game_.boards.size()) {
            if (game_.boards[target].sideToMove == humanColor_) {
                found = true;
                break;
            }
            ++target;
        }
        if (found) {
            game_.current = target;
        }
    } else {
        if (!chess::can_redo(game_)) {
            return;
        }
        chess::redo(game_);
    }

    const std::vector<MoveListRow> rows = build_recent_move_rows(game_);
    moveScrollRow_ = std::max(0, static_cast<int>(rows.size()) - kMaxVisibleMoveRows);
    trigger_eval();
}

// Toggles whether White or Black is at the bottom of the board.
void ChessApp::action_flip() {
    flipped_ = !flipped_;
}

// Builds PGN text for the current game state.
std::string ChessApp::build_pgn_string() const {
    const std::string result =
        pgn_result_for_game(chess::current_board(game_), flagged_, flaggedColor_);
    if (is_vs_ai_mode()) {
        const std::string aiName = "EnboliK AI Level " + std::to_string(aiLevel_);
        const std::string whiteName = (humanColor_ == chess::Color::White) ? "Human" : aiName;
        const std::string blackName = (humanColor_ == chess::Color::Black) ? "Human" : aiName;
        return chess::game_to_pgn(game_, result, "EnboliK Chess vs AI", whiteName, blackName);
    }
    return chess::game_to_pgn(game_, result);
}

// Parses and loads either PGN or single-line FEN text into the active game.
void ChessApp::load_game_from_text(const std::string& content, const std::string& successBanner) {
    try {
        std::string trimmed = content;
        if (trimmed.size() >= 3 &&
            static_cast<unsigned char>(trimmed[0]) == 0xEF &&
            static_cast<unsigned char>(trimmed[1]) == 0xBB &&
            static_cast<unsigned char>(trimmed[2]) == 0xBF) {
            trimmed.erase(0, 3);
        }
        while (!trimmed.empty() &&
               (trimmed.back() == '\n' || trimmed.back() == '\r' ||
                trimmed.back() == ' ' || trimmed.back() == '\t')) {
            trimmed.pop_back();
        }
        size_t lead = 0;
        while (lead < trimmed.size() &&
               (trimmed[lead] == '\n' || trimmed[lead] == '\r' ||
                trimmed[lead] == ' ' || trimmed[lead] == '\t')) {
            ++lead;
        }
        if (lead > 0) {
            trimmed.erase(0, lead);
        }

        chess::Game loaded;
        bool parsedAsFen = false;
        if (!trimmed.empty() && trimmed.find('\n') == std::string::npos && trimmed[0] != '[') {
            try {
                const chess::Board b = chess::parse_fen(trimmed);
                loaded = chess::make_game(b);
                parsedAsFen = true;
            } catch (const std::exception&) {
                parsedAsFen = false;
            }
        }
        if (!parsedAsFen) {
            loaded = chess::pgn_to_game(content);
        }

        aiJob_.cancel();
        teachJob_.cancel();
        game_ = std::move(loaded);
        selectedSquare_ = chess::kNoSquare;
        legalForSelected_.clear();
        promotionPending_ = false;
        flagged_ = false;
        hasHint_ = false;
        hasTeachResult_ = false;
        turnStartTime_ = std::chrono::steady_clock::now();

        const std::vector<MoveListRow> rows = build_recent_move_rows(game_);
        moveScrollRow_ = std::max(0, static_cast<int>(rows.size()) - kMaxVisibleMoveRows);
        trigger_eval();
        maybe_start_ai_turn();
        set_banner(successBanner);
    } catch (const std::exception& ex) {
        set_banner(std::string("Load error: ") + ex.what());
    }
}

// Saves the current game as PGN into saves/game.pgn (or downloads game.pgn on web).
void ChessApp::action_save_pgn() {
    try {
        const std::string pgn = build_pgn_string();
#ifdef __EMSCRIPTEN__
        js_download_pgn(pgn.c_str());
        set_banner("Downloaded game.pgn");
#else
        namespace fs = std::filesystem;
        fs::create_directories("saves");
        std::ofstream out("saves/game.pgn", std::ios::binary);
        if (!out) {
            set_banner("Error: could not write saves/game.pgn");
            return;
        }
        out << pgn;
        if (!out.good()) {
            set_banner("Error: failed writing saves/game.pgn");
            return;
        }
        set_banner("Saved to saves/game.pgn");
#endif
    } catch (const std::exception& ex) {
        set_banner(std::string("Save error: ") + ex.what());
    }
}

// Loads saves/game.pgn or saves/game.fen on desktop, or opens the browser file picker on web.
void ChessApp::action_load_game() {
#ifdef __EMSCRIPTEN__
    js_open_file_picker();
#else
    namespace fs = std::filesystem;
    try {
        if (fs::exists("saves/game.pgn")) {
            std::ifstream in("saves/game.pgn");
            if (!in) {
                set_banner("Error: could not open saves/game.pgn");
                return;
            }
            const std::string content((std::istreambuf_iterator<char>(in)),
                                      std::istreambuf_iterator<char>());
            load_game_from_text(content, "Loaded saves/game.pgn");
            return;
        }

        if (fs::exists("saves/game.fen")) {
            std::ifstream in("saves/game.fen");
            std::string line;
            if (!std::getline(in, line)) {
                set_banner("Error: saves/game.fen is empty");
                return;
            }
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            chess::Board b = chess::parse_fen(line);

            aiJob_.cancel();
            teachJob_.cancel();
            game_ = chess::make_game(b);
            selectedSquare_ = chess::kNoSquare;
            legalForSelected_.clear();
            promotionPending_ = false;
            flagged_ = false;
            hasHint_ = false;
            hasTeachResult_ = false;
            moveScrollRow_ = 0;
            turnStartTime_ = std::chrono::steady_clock::now();

            trigger_eval();
            maybe_start_ai_turn();
            set_banner("Loaded saves/game.fen");
            return;
        }

        set_banner("No saves/game.pgn or saves/game.fen found");
    } catch (const std::exception& ex) {
        set_banner(std::string("Load error: ") + ex.what());
    }
#endif
}

// Requests a hint for the current human player.
void ChessApp::action_hint() {
    if (showSetup_ || is_game_over() || is_ai_turn()) {
        return;
    }
    hasHint_ = false;
    aiJob_.start_hint(chess::current_board(game_), 8, 1000, active_evaluator());
}

// Sets a temporary status banner message shown in the side panel for 2 seconds.
void ChessApp::set_banner(const std::string& message) {
    bannerMessage_ = message;
    bannerExpireTime_ = GetTime() + 2.0;
}

// Converts board square (0..63) to top-left pixel coordinates on screen.
Vector2 ChessApp::square_to_screen(int sq) const {
    const int file = chess::square_file(sq);
    const int rank = chess::square_rank(sq);
    const int col = flipped_ ? (7 - file) : file;
    const int row = flipped_ ? rank : (7 - rank);
    const float x = static_cast<float>(theme::kBoardMargin + col * theme::kSquareSize);
    const float y = static_cast<float>(theme::kBoardTop + row * theme::kSquareSize);
    return Vector2{x, y};
}

// Converts a screen position to a board square (0..63), or -1 if outside the board.
int ChessApp::screen_to_square(Vector2 pos) const {
    const float bx = pos.x - static_cast<float>(theme::kBoardMargin);
    const float by = pos.y - static_cast<float>(theme::kBoardTop);
    if (bx < 0.0f || by < 0.0f ||
        bx >= static_cast<float>(theme::kBoardSize) ||
        by >= static_cast<float>(theme::kBoardSize)) {
        return chess::kNoSquare;
    }
    const int col = static_cast<int>(bx) / theme::kSquareSize;
    const int row = static_cast<int>(by) / theme::kSquareSize;
    const int file = flipped_ ? (7 - col) : col;
    const int rank = flipped_ ? row : (7 - row);
    return chess::make_square(file, rank);
}

// Draws the full frame (eval bar, board, panel, promotion prompt, and setup overlay).
void ChessApp::draw_frame() const {
    ClearBackground(theme::kPanelBg);
    if (showEvalBar_) {
        draw_eval_bar(font_, evalResult_, hasEvalResult_);
    }
    draw_board();
    draw_side_panel();
    if (promotionPending_) {
        draw_promotion_dialog();
    }
    if (showSetup_) {
        setupMenu_.draw(font_);
    }
}

// Draws the 8x8 board, coordinates, square highlights, hint highlight, legal dots, and pieces.
void ChessApp::draw_board() const {
    const chess::Board& board = chess::current_board(game_);

    int lastFrom = chess::kNoSquare;
    int lastTo = chess::kNoSquare;
    if (game_.current > 0) {
        const chess::Move& prev = game_.moves[game_.current - 1];
        lastFrom = prev.from;
        lastTo = prev.to;
    }

    int checkKingSq = chess::kNoSquare;
    if (chess::is_in_check(board, board.sideToMove)) {
        const chess::Piece kingPiece = chess::make_piece(board.sideToMove, chess::PieceType::King);
        for (int sq = 0; sq < 64; ++sq) {
            if (board.squares[sq] == kingPiece) {
                checkKingSq = sq;
                break;
            }
        }
    }

    // 1. Draw squares and highlights underneath the pieces.
    for (int sq = 0; sq < 64; ++sq) {
        const int file = chess::square_file(sq);
        const int rank = chess::square_rank(sq);
        const bool isLight = ((file + rank) % 2) != 0;
        const Vector2 pos = square_to_screen(sq);

        Color sqColor = isLight ? theme::kLightSquare : theme::kDarkSquare;
        if (sq == lastFrom || sq == lastTo) {
            sqColor = theme::kLastMove;
        }
        if (hasHint_ && (sq == hintMove_.from || sq == hintMove_.to)) {
            sqColor = theme::kHintHighlight;
        }
        if (sq == selectedSquare_) {
            sqColor = theme::kSelectedSquare;
        }
        if (sq == checkKingSq) {
            sqColor = theme::kCheckHighlight;
        }

        DrawRectangle(static_cast<int>(pos.x), static_cast<int>(pos.y),
                      theme::kSquareSize, theme::kSquareSize, sqColor);
    }

    // 2. Draw rank numbers on the left edge and file letters on the bottom edge.
    for (int row = 0; row < 8; ++row) {
        const int rank = flipped_ ? row : (7 - row);
        const std::string rankLabel(1, static_cast<char>('1' + rank));
        const float y = static_cast<float>(theme::kBoardTop + row * theme::kSquareSize + 30);
        draw_text(rankLabel, 39.0f, y, 18.0f, theme::kMutedText);
    }
    for (int col = 0; col < 8; ++col) {
        const int file = flipped_ ? (7 - col) : col;
        const std::string fileLabel(1, static_cast<char>('a' + file));
        const float x = static_cast<float>(theme::kBoardMargin + col * theme::kSquareSize + 35);
        const float y = static_cast<float>(theme::kBoardTop + theme::kBoardSize + 10);
        draw_text(fileLabel, x, y, 18.0f, theme::kMutedText);
    }

    // 3. Draw pieces on top of square highlights.
    for (int sq = 0; sq < 64; ++sq) {
        const chess::Piece p = board.squares[sq];
        if (chess::is_empty(p)) {
            continue;
        }
        const Texture2D& tex = texture_for_piece(p);
        if (tex.id == 0) {
            continue;
        }
        const Vector2 pos = square_to_screen(sq);
        const float pad = 4.0f;
        const Rectangle src{0.0f, 0.0f, static_cast<float>(tex.width), static_cast<float>(tex.height)};
        const Rectangle dst{pos.x + pad, pos.y + pad,
                            static_cast<float>(theme::kSquareSize) - 2.0f * pad,
                            static_cast<float>(theme::kSquareSize) - 2.0f * pad};
        DrawTexturePro(tex, src, dst, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
    }

    // 4. Draw legal-move dots (circles for quiet moves, rings for captures).
    if (selectedSquare_ != chess::kNoSquare) {
        for (const chess::Move& m : legalForSelected_) {
            const Vector2 pos = square_to_screen(m.to);
            const Vector2 center{pos.x + static_cast<float>(theme::kSquareSize) * 0.5f,
                                 pos.y + static_cast<float>(theme::kSquareSize) * 0.5f};
            const bool isCapture = (m.flags & (chess::kCapture | chess::kEnPassant)) != 0;
            if (isCapture) {
                DrawRing(center, 30.0f, 37.0f, 0.0f, 360.0f, 36, theme::kLegalDot);
            } else {
                DrawCircle(static_cast<int>(center.x), static_cast<int>(center.y), 12.0f, theme::kLegalDot);
            }
        }
    }
}

// Draws the right-hand side panel (turn, status, clocks, eval, teaching/hint, SAN list, buttons).
void ChessApp::draw_side_panel() const {
    const chess::Board& board = chess::current_board(game_);
    const float px = static_cast<float>(theme::kPanelX);
    const float pw = static_cast<float>(theme::kPanelWidth);

    // 1. Turn and Status indicators.
    const std::string turnText = (board.sideToMove == chess::Color::White)
                                     ? "White to move"
                                     : "Black to move";
    draw_text(turnText, px, 40.0f, 21.0f, theme::kText);

    std::string statusText = "Ongoing";
    Color statusColor = theme::kMutedText;
    if (flagged_) {
        statusText = (flaggedColor_ == chess::Color::White)
                         ? "Time forfeit: Black wins"
                         : "Time forfeit: White wins";
        statusColor = theme::kCheckHighlight;
    } else {
        const chess::GameStatus status = chess::get_status(board);
        switch (status) {
            case chess::GameStatus::Ongoing:
                if (chess::is_in_check(board, board.sideToMove)) {
                    statusText = "Check";
                    statusColor = theme::kCheckHighlight;
                }
                break;
            case chess::GameStatus::Checkmate:
                statusText = (board.sideToMove == chess::Color::White)
                                 ? "Checkmate: Black wins"
                                 : "Checkmate: White wins";
                statusColor = theme::kCheckHighlight;
                break;
            case chess::GameStatus::Stalemate:
                statusText = "Stalemate";
                statusColor = theme::kSelectedSquare;
                break;
            case chess::GameStatus::FiftyMoveDraw:
                statusText = "Draw: 50-move rule";
                statusColor = theme::kSelectedSquare;
                break;
        }
    }
    draw_text(statusText, px, 64.0f, 18.0f, statusColor);

    // 2. Clocks (two rows).
    const Rectangle clockBox{px, 84.0f, pw, 40.0f};
    DrawRectangleRec(clockBox, theme::kPanelSection);
    DrawRectangleLinesEx(clockBox, 1.0f, theme::kBorder);

    long long whiteMs = clock_.white_ms;
    long long blackMs = clock_.black_ms;
    if (clock_.enabled && !showSetup_ && !is_game_over()) {
        const auto now = std::chrono::steady_clock::now();
        const long long elapsed =
            std::chrono::duration_cast<std::chrono::milliseconds>(now - turnStartTime_).count();
        if (board.sideToMove == chess::Color::White) {
            whiteMs -= elapsed;
        } else {
            blackMs -= elapsed;
        }
    }
    const std::string wClockStr = clock_.enabled ? format_clock_ms(whiteMs) : "Off";
    const std::string bClockStr = clock_.enabled ? format_clock_ms(blackMs) : "Off";
    draw_text("White clock: " + wClockStr, px + 10.0f, 87.0f, 15.0f,
              (clock_.enabled && board.sideToMove == chess::Color::White && !is_game_over())
                  ? theme::kSelectedSquare
                  : theme::kText);
    draw_text("Black clock: " + bClockStr, px + 10.0f, 105.0f, 15.0f,
              (clock_.enabled && board.sideToMove == chess::Color::Black && !is_game_over())
                  ? theme::kSelectedSquare
                  : theme::kText);

    // 3. AI status & adaptive rating lines.
    const bool aiThinking = aiJob_.is_running() && is_ai_turn() && !is_game_over();
    if (mode_ == PlayMode::AdaptiveAi) {
        const long aiRated = std::lround(ratingProfile_.ai_rating[aiLevel_]);
        const long playerRated = std::lround(ratingProfile_.player_rating);
        std::string line1 = "Adaptive: AI level " + std::to_string(aiLevel_) +
                            " (rated " + std::to_string(aiRated) + ")";
        if (aiThinking) {
            line1 += " | AI is thinking...";
        }
        draw_text(line1, px, 127.0f, 15.0f,
                  aiThinking ? theme::kSelectedSquare : theme::kMutedText);

        std::string line2 = "Your rating: " + std::to_string(playerRated);
        if (!ratingResultLine_.empty()) {
            line2 = ratingResultLine_;
        } else if (!ratingStorageAvailable_) {
            line2 += " | Rating is not saved in this browser";
        } else {
            line2 += (teachingEnabled_ ? " | Teach: ON" : " | Teach: OFF");
        }
        draw_text(line2, px, 143.0f, 14.0f,
                  !ratingResultLine_.empty() ? theme::kSelectedSquare : theme::kMutedText);
    } else {
        std::string modeLine;
        if (mode_ == PlayMode::HumanVsAi) {
            modeLine = "Mode: vs AI Lv" + std::to_string(aiLevel_);
            if (aiThinking) {
                modeLine += " | AI is thinking...";
            } else {
                modeLine += (teachingEnabled_ ? " | Teach: ON" : " | Teach: OFF");
            }
        } else {
            modeLine = std::string("Mode: 2 Players") + (teachingEnabled_ ? " | Teach: ON" : " | Teach: OFF");
        }
        draw_text(modeLine, px, 134.0f, 15.0f,
                  aiThinking ? theme::kSelectedSquare : theme::kMutedText);
    }

    // 4. Evaluation summary box.
    const Rectangle evalBox{px, 162.0f, pw, 75.0f};
    DrawRectangleRec(evalBox, theme::kPanelSection);
    DrawRectangleLinesEx(evalBox, 1.0f, theme::kBorder);

    if (hasEvalResult_) {
        const std::string evalShort = format_eval_label(evalResult_);
        const std::string evalLine = evalResult_.is_mate
                                         ? ("Eval: " + evalShort)
                                         : ("Eval: " + evalShort + " (pawn advantage)");
        draw_text(evalLine, px + 10.0f, 166.0f, 16.0f, theme::kText);

        double winChance = 50.0;
        if (evalResult_.is_mate) {
            winChance = (evalResult_.score_cp >= 0) ? 100.0 : 0.0;
        } else {
            winChance = chess::win_percent(evalResult_.score_cp);
        }
        char statsBuf[128];
        std::snprintf(statsBuf, sizeof(statsBuf), "White win chance: %.1f%% | D%d, %.1fs, %s",
                      winChance,
                      evalResult_.depth_reached,
                      evalElapsedSec_,
                      format_node_count(evalResult_.nodes).c_str());
        draw_text(statsBuf, px + 10.0f, 187.0f, 15.0f, theme::kMutedText);

        const std::string pvText = "Engine line: " + format_pv_san(board, evalResult_.pv);
        draw_text(pvText, px + 10.0f, 208.0f, 15.0f, theme::kText);
    } else {
        draw_text("Eval: searching...", px + 10.0f, 168.0f, 16.0f, theme::kMutedText);
    }

    std::string sourceLine = (useNetworkEval_ && netEval_)
                                 ? "Eval source: Network"
                                 : "Eval source: Hand-written";
    if (networkMissingWarning_) {
        sourceLine += " (network missing)";
    }
    draw_text(sourceLine, px + 2.0f, 240.0f, 15.0f, theme::kMutedText);

    // 5. Teaching / Hint area (up to 4 lines).
    const Rectangle teachBox{px, 260.0f, pw, 82.0f};
    DrawRectangleRec(teachBox, theme::kPanelSection);
    DrawRectangleLinesEx(teachBox, 1.0f, theme::kBorder);

    const std::string teachHeader = teachingEnabled_ ? "Teaching (T): ON" : "Teaching (T): OFF";
    draw_text(teachHeader, px + 10.0f, 265.0f, 15.0f, theme::kMutedText);

    if (teachJob_.is_running()) {
        draw_text("Analyzing...", px + 10.0f, 285.0f, 16.0f, theme::kSelectedSquare);
    } else if (hasTeachResult_) {
        const std::string playedSan = chess::move_to_san(teachBoardBefore_, teachResult_.played);
        const std::string line1 =
            "You played " + playedSan + ": " + chess::judgement_name(teachResult_.judgement);
        Color jColor = theme::kText;
        if (teachResult_.judgement == chess::Judgement::Best) {
            jColor = theme::kLastMove;
        } else if (teachResult_.judgement == chess::Judgement::Mistake ||
                   teachResult_.judgement == chess::Judgement::Blunder) {
            jColor = theme::kCheckHighlight;
        }
        draw_text(line1, px + 10.0f, 284.0f, 16.0f, jColor);

        if (teachResult_.judgement == chess::Judgement::Best) {
            const std::string bestMsg = (teachResult_.played == teachResult_.best_move)
                                            ? "You found the engine's best move."
                                            : "Matches the engine's evaluation";
            draw_text(bestMsg, px + 10.0f, 304.0f, 15.0f, theme::kText);
        } else {
            const std::string bestSan = chess::move_to_san(teachBoardBefore_, teachResult_.best_move);
            const int whiteBestCp = (teachBoardBefore_.sideToMove == chess::Color::White)
                                        ? teachResult_.best_cp_for_mover
                                        : -teachResult_.best_cp_for_mover;
            char betterBuf[96];
            std::snprintf(betterBuf, sizeof(betterBuf), "Better: %s (%+.2f White)",
                          bestSan.c_str(), static_cast<double>(whiteBestCp) / 100.0);
            draw_text(betterBuf, px + 10.0f, 304.0f, 15.0f, theme::kText);
        }
    }

    if (hasHint_) {
        draw_text("Hint: " + hintSan_, px + 10.0f, 323.0f, 15.0f, theme::kHintHighlight);
    } else if (!teachJob_.is_running() && !hasTeachResult_) {
        draw_text("Press T for teaching, H for hint", px + 10.0f, 304.0f, 15.0f, theme::kMutedText);
    }

    // 6. Move list box in two-column SAN format (at most the last 20 moves).
    const Rectangle listBox{px, 348.0f, pw, 158.0f};
    DrawRectangleRec(listBox, theme::kPanelSection);
    DrawRectangleLinesEx(listBox, 1.0f, theme::kBorder);
    draw_text("Moves (SAN)", px + 10.0f, 353.0f, 15.0f, theme::kMutedText);

    const std::vector<MoveListRow> rows = build_recent_move_rows(game_);
    const int totalRows = static_cast<int>(rows.size());
    const int clampedScroll = std::clamp(moveScrollRow_, 0, std::max(0, totalRows - kMaxVisibleMoveRows));

    for (int i = 0; i < kMaxVisibleMoveRows && (clampedScroll + i) < totalRows; ++i) {
        const MoveListRow& row = rows[static_cast<size_t>(clampedScroll + i)];
        const float ry = 375.0f + static_cast<float>(i) * 25.0f;
        draw_text(std::to_string(row.moveNumber) + ".", px + 10.0f, ry, 17.0f, theme::kMutedText);
        draw_text(row.whiteSan, px + 62.0f, ry, 17.0f, theme::kText);
        if (!row.blackSan.empty()) {
            draw_text(row.blackSan, px + 204.0f, ry, 17.0f, theme::kText);
        }
    }

    // 7. Optional 2-second feedback message above buttons.
    if (!bannerMessage_.empty() && GetTime() < bannerExpireTime_) {
        draw_text(bannerMessage_, px, 510.0f, 15.0f, theme::kSelectedSquare);
    }

    // 8. Action buttons.
    static constexpr const char* kButtonLabels[6] = {
        "New Game (N)",
        "Flip (F)",
        "Undo (Z)",
        "Redo (Y)",
        "Save PGN (S)",
        "Load (L)"
    };
    const Vector2 mouse = GetMousePosition();
    for (int i = 0; i < 6; ++i) {
        const Rectangle rect = panel_button_rect(i);
        const bool hovered = !showSetup_ && CheckCollisionPointRec(mouse, rect);
        DrawRectangleRec(rect, hovered ? theme::kButtonHover : theme::kButtonBg);
        DrawRectangleLinesEx(rect, 1.0f, theme::kBorder);

        const Vector2 textSize = MeasureTextEx(font_, kButtonLabels[i], 18.0f, 1.0f);
        const float tx = rect.x + (rect.width - textSize.x) * 0.5f;
        const float ty = rect.y + (rect.height - textSize.y) * 0.5f;
        draw_text(kButtonLabels[i], tx, ty, 18.0f, theme::kText);
    }
}

// Draws the modal promotion chooser when a promotion move awaits piece choice.
void ChessApp::draw_promotion_dialog() const {
    const chess::Board& board = chess::current_board(game_);
    const Rectangle box{kPromoBoxX, kPromoBoxY, kPromoBoxW, kPromoBoxH};
    DrawRectangleRec(box, theme::kPanelBg);
    DrawRectangleLinesEx(box, 2.0f, theme::kBorder);
    draw_text("Promote pawn to:", kPromoBoxX + 16.0f, kPromoBoxY + 12.0f, 20.0f, theme::kText);

    static constexpr chess::PieceType kPromoTypes[4] = {
        chess::PieceType::Queen,
        chess::PieceType::Rook,
        chess::PieceType::Bishop,
        chess::PieceType::Knight
    };
    static constexpr const char* kPromoNames[4] = {
        "Queen", "Rook", "Bishop", "Knight"
    };

    const Vector2 mouse = GetMousePosition();
    for (int i = 0; i < 4; ++i) {
        const Rectangle rect = promo_button_rect(i);
        const bool hovered = CheckCollisionPointRec(mouse, rect);
        DrawRectangleRec(rect, hovered ? theme::kButtonHover : theme::kButtonBg);
        DrawRectangleLinesEx(rect, 1.0f, theme::kBorder);

        const chess::Piece promoPiece = chess::make_piece(board.sideToMove, kPromoTypes[i]);
        const Texture2D& tex = texture_for_piece(promoPiece);
        if (tex.id != 0) {
            const Rectangle src{0.0f, 0.0f, static_cast<float>(tex.width), static_cast<float>(tex.height)};
            const Rectangle dst{rect.x + 15.0f, rect.y + 6.0f, 60.0f, 60.0f};
            DrawTexturePro(tex, src, dst, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
        }

        const Vector2 labelSize = MeasureTextEx(font_, kPromoNames[i], 16.0f, 1.0f);
        const float tx = rect.x + (rect.width - labelSize.x) * 0.5f;
        draw_text(kPromoNames[i], tx, rect.y + 69.0f, 16.0f, theme::kText);
    }
}

// Draws text using the loaded font with consistent spacing.
void ChessApp::draw_text(const std::string& text, float x, float y, float fontSize, Color color) const {
    DrawTextEx(font_, text.c_str(), Vector2{x, y}, fontSize, 1.0f, color);
}

}  // namespace chess_gui
