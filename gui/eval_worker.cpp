#include "eval_worker.h"

#include <chrono>
#include <utility>

#include "theme.h"

namespace chess_gui {

EvalWorker::~EvalWorker() {
    stop();
}

#ifdef __EMSCRIPTEN__

void EvalWorker::start(const chess::Board& board, const chess::Evaluator* evaluator) {
    pendingBoard_ = board;
    pendingEvaluator_ = evaluator;
    pending_ = true;
}

void EvalWorker::stop() {
    pending_ = false;
}

bool EvalWorker::get_latest(chess::SearchResult& outResult, double& outElapsedSec) {
    if (!pending_) {
        return false;
    }
    pending_ = false;

    chess::SearchLimits limits;
    limits.max_depth = 64;
    limits.time_ms = theme::EVAL_TIME_MS;
    limits.stop = nullptr;
    limits.evaluator = pendingEvaluator_;

    const auto t0 = std::chrono::steady_clock::now();
    outResult = chess::find_best_move(pendingBoard_, limits);
    const auto t1 = std::chrono::steady_clock::now();
    outElapsedSec = std::chrono::duration<double>(t1 - t0).count();
    return true;
}

#else

void EvalWorker::start(const chess::Board& board, const chess::Evaluator* evaluator) {
    stop();
    stopFlag_.store(false, std::memory_order_relaxed);

    worker_ = std::thread([this, board, evaluator]() {
        chess::SearchLimits limits;
        limits.max_depth = 64;
        limits.time_ms = theme::EVAL_TIME_MS;
        limits.stop = &stopFlag_;
        limits.evaluator = evaluator;

        const auto t0 = std::chrono::steady_clock::now();
        chess::SearchResult res = chess::find_best_move(board, limits);
        const auto t1 = std::chrono::steady_clock::now();
        const double elapsedSec = std::chrono::duration<double>(t1 - t0).count();

        std::lock_guard<std::mutex> lock(mutex_);
        latestResult_ = std::move(res);
        latestElapsedSec_ = elapsedSec;
        hasResult_ = true;
    });
}

void EvalWorker::stop() {
    stopFlag_.store(true, std::memory_order_relaxed);
    if (worker_.joinable()) {
        worker_.join();
    }
}

bool EvalWorker::get_latest(chess::SearchResult& outResult, double& outElapsedSec) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!hasResult_) {
        return false;
    }
    outResult = latestResult_;
    outElapsedSec = latestElapsedSec_;
    return true;
}

#endif

}  // namespace chess_gui
