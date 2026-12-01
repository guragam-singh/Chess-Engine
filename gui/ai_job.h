#ifndef CHESS_GUI_AI_JOB_H
#define CHESS_GUI_AI_JOB_H

#ifndef __EMSCRIPTEN__
#include <atomic>
#include <mutex>
#include <thread>
#endif

#include "board.h"
#include "evaluator.h"
#include "opponent.h"
#include "search.h"
#include "teach.h"

namespace chess_gui {

// Identifies which task produced a JobResult.
enum class JobKind {
    AiMove,
    Teach,
    Hint
};

// Holds the output produced by a finished job.
struct JobResult {
    int id = 0;
    JobKind kind = JobKind::AiMove;
    chess::Move aiMove{};
    bool hasAiMove = false;
    chess::TeachResult teachResult{};
    bool hasTeachResult = false;
    chess::SearchResult hintResult{};
    bool hasHintResult = false;
};

// Runs one search/analysis job at a time (background thread on desktop, next-frame sync on web).
class AiJob {
public:
    // Constructs an idle job runner.
    AiJob() = default;

    // Cancels and joins any running worker thread on destruction.
    ~AiJob();

    AiJob(const AiJob&) = delete;
    AiJob& operator=(const AiJob&) = delete;

    // Stops any running job and starts an AI move choice job.
    int start_ai_move(const chess::Board& board,
                      const chess::AiLevel& level,
                      unsigned int seed,
                      long long clockBudgetMs,
                      const chess::Evaluator* evaluator = nullptr);

    // Stops any running job and starts a teaching analysis job.
    int start_teach(const chess::Board& before,
                    const chess::Move& played,
                    int depth,
                    int timeMs,
                    const chess::Evaluator* evaluator = nullptr);

    // Stops any running job and starts a hint search job.
    int start_hint(const chess::Board& board,
                   int depth,
                   int timeMs,
                   const chess::Evaluator* evaluator = nullptr);

    // Cancels any running job so stale results are ignored.
    void cancel();

    // Returns true if a job is currently running or queued for the next frame.
    bool is_running() const;

    // Polls for a finished result (executes pending synchronous work on the next web frame).
    bool poll(JobResult& outResult);

private:
#ifdef __EMSCRIPTEN__
    int activeId_ = 0;
    bool pending_ = false;
    JobKind pendingKind_ = JobKind::AiMove;
    chess::Board pendingBoard_{};
    chess::AiLevel pendingLevel_{};
    unsigned int pendingSeed_ = 0;
    long long pendingBudgetMs_ = 0;
    chess::Move pendingPlayed_{};
    int pendingDepth_ = 1;
    int pendingTimeMs_ = 0;
    const chess::Evaluator* pendingEvaluator_ = nullptr;
#else
    // Cancels any old worker and prepares a fresh job id and stop flag.
    int begin_new_job();

    std::thread worker_;
    std::atomic<bool> stopFlag_{false};
    std::atomic<bool> running_{false};

    mutable std::mutex mutex_;
    int activeId_ = 0;
    bool hasPendingResult_ = false;
    JobResult pendingResult_{};
#endif
};

}  // namespace chess_gui

#endif  // CHESS_GUI_AI_JOB_H
