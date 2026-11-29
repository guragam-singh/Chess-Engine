#ifndef CHESS_UCI_H
#define CHESS_UCI_H

#include <iostream>

#include "evaluator.h"

namespace chess {

// Runs the Universal Chess Interface (UCI) loop reading from 'in' and writing to 'out'.
// Uses hand-written evaluation when no explicit evaluators are provided.
int run_uci(std::istream& in, std::ostream& out);

// Runs the UCI loop with selectable network and hand-written evaluators via setoption.
int run_uci(std::istream& in,
            std::ostream& out,
            const Evaluator* networkEval,
            const Evaluator* handwrittenEval,
            bool defaultToNetwork);

}  // namespace chess

#endif  // CHESS_UCI_H
