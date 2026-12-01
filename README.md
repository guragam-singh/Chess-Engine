# EnboliK Chess

A chess engine and graphical chess app written from scratch in C++.

## Features

- **Game modes**:
  - **Human vs Human** for local two-player games.
  - **Human vs AI** with 8 difficulty levels, color selection (White, Black, or Random), and optional time controls.
  - **Adaptive AI** that picks an opponent level matching your Elo rating and updates both your rating and the AI's estimated ratings after finished games where Undo wasn't used. Ratings persist in saves/profile.txt on desktop or browser.
- **Live analysis**: Evaluation bar, best-move hint, move-by-move teaching feedback, and hot-swapping between the neural network and hand-written evaluator.
- **Save & load**: Export games as PGN or load PGN/FEN files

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

## Demo Link

https://enbolik-engine.netlify.app