#ifndef CHESS_EVALUATOR_H
#define CHESS_EVALUATOR_H

#include "board.h"
#include "eval.h"

namespace chess {

// Polymorphic position evaluator interface (centipawns from White's perspective).
class Evaluator {
public:
    virtual ~Evaluator() = default;
    virtual int evaluate_cp(const Board& board) const = 0;
};

// Classical hand-written evaluation adapter.
class HandwrittenEvaluator : public Evaluator {
public:
    int evaluate_cp(const Board& board) const override {
        return evaluate(board);
    }
};

}  // namespace chess

#endif  // CHESS_EVALUATOR_H
