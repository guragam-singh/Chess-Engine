#ifndef CHESS_GUI_EVAL_WORKER_H
#define CHESS_GUI_EVAL_WORKER_H

#ifndef __EMSCRIPTEN__
#include <atomic>
#include <mutex>
#include <thread>
#endif

#include "board.h"
#include "evaluator.h"
#include "search.h"

namespace chess_gui {

// Runs background alpha-beta searches (threaded on desktop, next-frame synchronous on web).
class EvalWorker {
public:
    // Constructs an idle evaluation worker.
    EvalWorker() = default;

    // Stops any running search and joins the background thread on destruction.
    ~EvalWorker();

    EvalWorker(const EvalWorker&) = delete;
    EvalWorker& operator=(const EvalWorker&) = delete;

    // Cancels any active search and schedules a new search for 'board'.
    void start(const chess::Board& board, const chess::Evaluator* evaluator = nullptr);

    // Signals any running search to stop and waits for completion on desktop.
    void stop();

    // Copies or computes the latest finished SearchResult and elapsed seconds if available.
    bool get_latest(chess::SearchResult& outResult, double& outElapsedSec);

private:
#ifdef __EMSCRIPTEN__
    bool pending_ = false;
    chess::Board pendingBoard_{};
    const chess::Evaluator* pendingEvaluator_ = nullptr;
#else
    std::thread worker_;
    std::atomic<bool> stopFlag_{false};
    mutable std::mutex mutex_;
    bool hasResult_ = false;
    chess::SearchResult latestResult_{};
    double latestElapsedSec_ = 0.0;
#endif
};

}  // namespace chess_gui

#endif  // CHESS_GUI_EVAL_WORKER_H
