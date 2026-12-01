#include "ai_job.h"

#include <exception>

namespace chess_gui {

AiJob::~AiJob() {
    cancel();
}

#ifdef __EMSCRIPTEN__

int AiJob::start_ai_move(const chess::Board& board,
                         const chess::AiLevel& level,
                         unsigned int seed,
                         long long clockBudgetMs,
                         const chess::Evaluator* evaluator) {
    ++activeId_;
    pendingKind_ = JobKind::AiMove;
    pendingBoard_ = board;
    pendingLevel_ = level;
    pendingSeed_ = seed;
    pendingBudgetMs_ = clockBudgetMs;
    pendingEvaluator_ = evaluator;
    pending_ = true;
    return activeId_;
}

int AiJob::start_teach(const chess::Board& before,
                       const chess::Move& played,
                       int depth,
                       int timeMs,
                       const chess::Evaluator* evaluator) {
    ++activeId_;
    pendingKind_ = JobKind::Teach;
    pendingBoard_ = before;
    pendingPlayed_ = played;
    pendingDepth_ = depth;
    pendingTimeMs_ = timeMs;
    pendingEvaluator_ = evaluator;
    pending_ = true;
    return activeId_;
}

int AiJob::start_hint(const chess::Board& board,
                      int depth,
                      int timeMs,
                      const chess::Evaluator* evaluator) {
    ++activeId_;
    pendingKind_ = JobKind::Hint;
    pendingBoard_ = board;
    pendingDepth_ = depth;
    pendingTimeMs_ = timeMs;
    pendingEvaluator_ = evaluator;
    pending_ = true;
    return activeId_;
}

void AiJob::cancel() {
    ++activeId_;
    pending_ = false;
}

bool AiJob::is_running() const {
    return pending_;
}

bool AiJob::poll(JobResult& outResult) {
    if (!pending_) {
        return false;
    }
    pending_ = false;

    outResult = JobResult{};
    outResult.id = activeId_;
    outResult.kind = pendingKind_;

    if (pendingKind_ == JobKind::AiMove) {
        try {
            outResult.aiMove = chess::choose_ai_move_custom(
                pendingBoard_, pendingLevel_, pendingSeed_, pendingBudgetMs_, nullptr, pendingEvaluator_);
            outResult.hasAiMove = true;
        } catch (const std::exception&) {
            outResult.hasAiMove = false;
        }
    } else if (pendingKind_ == JobKind::Teach) {
        try {
            outResult.teachResult = chess::analyze_move(
                pendingBoard_, pendingPlayed_, pendingDepth_, pendingTimeMs_, nullptr, pendingEvaluator_);
            outResult.hasTeachResult = true;
        } catch (const std::exception&) {
            outResult.hasTeachResult = false;
        }
    } else if (pendingKind_ == JobKind::Hint) {
        chess::SearchLimits limits;
        limits.max_depth = pendingDepth_;
        limits.time_ms = pendingTimeMs_;
        limits.stop = nullptr;
        limits.evaluator = pendingEvaluator_;
        outResult.hintResult = chess::find_best_move(pendingBoard_, limits);
        outResult.hasHintResult = outResult.hintResult.has_move;
    }
    return true;
}

#else

int AiJob::begin_new_job() {
    stopFlag_.store(true, std::memory_order_relaxed);
    if (worker_.joinable()) {
        worker_.join();
    }

    std::lock_guard<std::mutex> lock(mutex_);
    ++activeId_;
    hasPendingResult_ = false;
    stopFlag_.store(false, std::memory_order_relaxed);
    running_.store(true, std::memory_order_relaxed);
    return activeId_;
}

int AiJob::start_ai_move(const chess::Board& board,
                         const chess::AiLevel& level,
                         unsigned int seed,
                         long long clockBudgetMs,
                         const chess::Evaluator* evaluator) {
    const int jobId = begin_new_job();
    worker_ = std::thread([this, jobId, board, level, seed, clockBudgetMs, evaluator]() {
        JobResult res;
        res.id = jobId;
        res.kind = JobKind::AiMove;
        try {
            res.aiMove = chess::choose_ai_move_custom(
                board, level, seed, clockBudgetMs, &stopFlag_, evaluator);
            res.hasAiMove = true;
        } catch (const std::exception&) {
            res.hasAiMove = false;
        }

        std::lock_guard<std::mutex> lock(mutex_);
        if (jobId == activeId_ && !stopFlag_.load(std::memory_order_relaxed)) {
            pendingResult_ = res;
            hasPendingResult_ = true;
        }
        running_.store(false, std::memory_order_relaxed);
    });
    return jobId;
}

int AiJob::start_teach(const chess::Board& before,
                       const chess::Move& played,
                       int depth,
                       int timeMs,
                       const chess::Evaluator* evaluator) {
    const int jobId = begin_new_job();
    worker_ = std::thread([this, jobId, before, played, depth, timeMs, evaluator]() {
        JobResult res;
        res.id = jobId;
        res.kind = JobKind::Teach;
        try {
            res.teachResult = chess::analyze_move(before, played, depth, timeMs, &stopFlag_, evaluator);
            res.hasTeachResult = true;
        } catch (const std::exception&) {
            res.hasTeachResult = false;
        }

        std::lock_guard<std::mutex> lock(mutex_);
        if (jobId == activeId_ && !stopFlag_.load(std::memory_order_relaxed)) {
            pendingResult_ = res;
            hasPendingResult_ = true;
        }
        running_.store(false, std::memory_order_relaxed);
    });
    return jobId;
}

int AiJob::start_hint(const chess::Board& board,
                      int depth,
                      int timeMs,
                      const chess::Evaluator* evaluator) {
    const int jobId = begin_new_job();
    worker_ = std::thread([this, jobId, board, depth, timeMs, evaluator]() {
        chess::SearchLimits limits;
        limits.max_depth = depth;
        limits.time_ms = timeMs;
        limits.stop = &stopFlag_;
        limits.evaluator = evaluator;

        JobResult res;
        res.id = jobId;
        res.kind = JobKind::Hint;
        res.hintResult = chess::find_best_move(board, limits);
        res.hasHintResult = res.hintResult.has_move;

        std::lock_guard<std::mutex> lock(mutex_);
        if (jobId == activeId_ && !stopFlag_.load(std::memory_order_relaxed)) {
            pendingResult_ = res;
            hasPendingResult_ = true;
        }
        running_.store(false, std::memory_order_relaxed);
    });
    return jobId;
}

void AiJob::cancel() {
    stopFlag_.store(true, std::memory_order_relaxed);
    if (worker_.joinable()) {
        worker_.join();
    }
    std::lock_guard<std::mutex> lock(mutex_);
    ++activeId_;
    hasPendingResult_ = false;
    running_.store(false, std::memory_order_relaxed);
}

bool AiJob::is_running() const {
    return running_.load(std::memory_order_relaxed);
}

bool AiJob::poll(JobResult& outResult) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!hasPendingResult_ || pendingResult_.id != activeId_) {
        return false;
    }
    outResult = pendingResult_;
    hasPendingResult_ = false;
    return true;
}

#endif

}  // namespace chess_gui
