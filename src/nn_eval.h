#ifndef CHESS_NN_EVAL_H
#define CHESS_NN_EVAL_H

#include <string>
#include <vector>

#include "board.h"
#include "evaluator.h"

namespace chess {

// Thread-safe neural network position evaluator loaded from an ECNN binary weights file.
class NetEvaluator : public Evaluator {
public:
    // Loads network weights from 'path'. Throws std::runtime_error if missing, corrupt, or invalid.
    explicit NetEvaluator(const std::string& path);

    // Computes the raw network logit z for 'board' using float32 arithmetic.
    float logit(const Board& board) const;

    // Returns round(logit(board) / 0.00368208f) clamped to [-2000, 2000] centipawns (White's view).
    int evaluate_cp(const Board& board) const override;

private:
    std::vector<float> embWeight_;  // [770 * 256] row-major
    std::vector<float> bias1_;      // [256]
    std::vector<float> w2_;         // [32 * 256] row-major
    std::vector<float> b2_;         // [32]
    std::vector<float> w3_;         // [32]
    std::vector<float> b3_;         // [1]
};

}  // namespace chess

#endif  // CHESS_NN_EVAL_H
