# EnboliK Chess

A chess engine and graphical chess app written from scratch in C++17.

The core library (`chesscore`) has zero external dependencies beyond the C++ standard library. It handles board state, legal move generation, FEN/SAN/PGN parsing, alpha-beta search, a compact NNUE-style neural network evaluator (`assets/nets/nnue_v1.bin`) with a classical hand-written fallback, Elo rating tracking, and UCI support. Both the desktop UI (`chess_gui`) and WebAssembly build (`chess_web`) are built on raylib 5.5.

## Features

- **Game modes**:
  - **Human vs Human** for local two-player games.
  - **Human vs AI** with 8 difficulty levels, color selection (White, Black, or Random), and optional time controls (`None`, `1+0`, `3+2`, `10+0`).
  - **Adaptive AI** that picks an opponent level matching your Elo rating and updates both your rating and the AI's estimated ratings (`K = 32`) after finished games where Undo wasn't used. Ratings persist in `saves/profile.txt` on desktop or browser `localStorage`.
- **Live analysis**: Evaluation bar, best-move hint (`H`), move-by-move teaching feedback (`T`), and hot-swapping between the neural network and hand-written evaluator (`V`).
- **Save & load**: Export games as PGN (`S`) or load PGN/FEN files (`L`).

## Controls

| Key | Action |
| --- | --- |
| `N` | New game setup |
| `F` | Flip board |
| `Z` / `Y` | Undo / Redo (disabled while a clock is running) |
| `S` | Save PGN (`saves/game.pgn` on desktop, downloads `game.pgn` on web) |
| `L` | Load PGN or FEN |
| `T` | Toggle teaching feedback |
| `H` | Show best-move hint |
| `V` | Toggle Network / Hand-written evaluation |
| `E` | Show / hide evaluation bar |
| `Esc` | Cancel piece selection |

## Building Desktop

### Linux (GCC or Clang)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 4
```

### Windows (MinGW)

```powershell
cmake -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 4
```

### Windows (MSVC)

```powershell
cmake -B build
cmake --build build --config Release
```

## Running Desktop

```bash
# Desktop GUI
./build/chess_gui

# CLI tools (perft, eval, bestmove, match, uci, ...)
./build/chess_engine perft 4 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
./build/chess_engine eval-compare "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

# Unit and perft test suite
./build/chess_tests
./build/chess_tests --deep
```

*(On MSVC multi-config builds, binaries are under `build/Release/`.)*

## Building & Running for Web (Emscripten)

1. Install and activate the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) (`emsdk`).
2. Configure and build into `web/`:

```bash
emcmake cmake -B build_web -DCMAKE_BUILD_TYPE=Release
cmake --build build_web -j 4
```

3. Serve `web/` over HTTP (browsers require HTTP/HTTPS for `.wasm` and `.data` fetching):

```bash
python -m http.server 8000 --directory web
```

Then open `http://localhost:8000/` (or `http://<your-local-ip>:8000/` on your local network).
