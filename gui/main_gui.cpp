#include <iostream>
#include <stdexcept>
#include <string>

#include "app.h"
#include "board.h"
#include "fen.h"

namespace {

// Prints command-line usage information for chess_gui.
void print_usage() {
    std::cerr << "Usage:\n"
              << "  chess_gui\n"
              << "  chess_gui --snapshot \"<FEN>\" <output.png> [--eval network|handwritten]\n"
              << "  chess_gui --snapshot-setup <output.png>\n"
              << "  chess_gui --snapshot-teach \"<FEN>\" <uci_move> <output.png> [--eval network|handwritten]\n";
}

}  // namespace

// Entry point for the graphical chess_gui application.
int main(int argc, char* argv[]) {
    if (argc == 1) {
        chess_gui::ChessApp app(chess::make_start_position(), false);
        app.run();
        return 0;
    }

    std::string evalMode = "auto";
    int effectiveArgc = argc;
    if (argc >= 4 && std::string(argv[argc - 2]) == "--eval") {
        evalMode = argv[argc - 1];
        if (evalMode != "network" && evalMode != "handwritten") {
            print_usage();
            return 1;
        }
        effectiveArgc = argc - 2;
    }

    if (effectiveArgc == 4 && std::string(argv[1]) == "--snapshot") {
        try {
            chess::Board board = chess::parse_fen(argv[2]);
            chess_gui::ChessApp app(board, true);
            if (evalMode != "auto") {
                app.set_eval_source(evalMode);
            }
            app.take_snapshot(argv[3]);
            return 0;
        } catch (const std::exception& ex) {
            std::cerr << "Error: " << ex.what() << '\n';
            return 1;
        }
    }

    if (argc == 3 && std::string(argv[1]) == "--snapshot-setup") {
        try {
            chess_gui::ChessApp app(chess::make_start_position(), true);
            app.take_snapshot_setup(argv[2]);
            return 0;
        } catch (const std::exception& ex) {
            std::cerr << "Error: " << ex.what() << '\n';
            return 1;
        }
    }

    if (effectiveArgc == 5 && std::string(argv[1]) == "--snapshot-teach") {
        try {
            chess::Board board = chess::parse_fen(argv[2]);
            chess_gui::ChessApp app(board, true);
            if (evalMode != "auto") {
                app.set_eval_source(evalMode);
            }
            app.take_snapshot_teach(argv[3], argv[4]);
            return 0;
        } catch (const std::exception& ex) {
            std::cerr << "Error: " << ex.what() << '\n';
            return 1;
        }
    }

    print_usage();
    return 1;
}
