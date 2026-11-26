# LetterPunch — Punch 1 Pocker

LetterPunch is an experimental chess-engine project written in C11. Punch 1 Pocker is the first development line.

**Current status:** early V1 stabilization. It is not yet a tournament-ready engine. Elo labels are design goals only; no rating has been established.

## Skill profiles

| Profile | Intended Elo range (unverified) | Default search depth |
|---|---:|---:|
| Ant | 100–500 | 2 |
| Human | 500–1000 | 4 |
| SuperHuman | 1000–2000 | 6 |

The `Skill Level` option currently selects a default search depth. These profiles do not yet have fully distinct evaluation personalities.

## Current implementation

- C11 source code and a command-line UCI interface
- 0x88 board representation
- Legal move generation with castling, en passant, and promotions
- Material plus basic positional evaluation
- Alpha-beta negamax search and basic move ordering
- Quiescence search
- `perft` and `moves` diagnostic commands for development

## Build

### Linux

```bash
gcc -O3 -std=c11 -Wall -Wextra -Wpedantic letterpunch.c -o letterpunch
./letterpunch
```

### macOS

```bash
clang -O3 -std=c11 -Wall -Wextra -Wpedantic letterpunch.c -o letterpunch
./letterpunch
```

### Windows (MinGW-w64)

```powershell
gcc -O3 -std=c11 -Wall -Wextra -Wpedantic letterpunch.c -o letterpunch.exe
.\letterpunch.exe
```

## UCI smoke test

Enter these commands after starting the engine:

```text
uci
isready
position startpos
go depth 4
```

Expected protocol responses include `uciok`, `readyok`, and a `bestmove` line.

## Difficulty option

```text
setoption name Skill Level value 0   # Ant
setoption name Skill Level value 1   # Human
setoption name Skill Level value 2   # SuperHuman
```

An explicit `go depth N` overrides the selected profile's default depth.

## Development diagnostics

`perft N` counts legal move paths to depth N from the current position. The initial-position reference counts are:

| Depth | Expected nodes | Current result |
|---:|---:|---:|
| 1 | 20 | 20 |
| 2 | 400 | 400 |
| 3 | 8,902 | 8,902 |

Example:

```text
position startpos
perft 3
```

`moves` prints the legal moves from the current position in UCI coordinate notation.

These are initial-position checks only, not proof that all special positions and edge cases are correct. More reference positions and automated regression tests are required before V1.0 can be called stable.

## Known limitations before V1.0

- Search is synchronous; robust asynchronous `stop` and time management are not implemented.
- No transposition table, Zobrist hashing, iterative deepening, or opening book.
- Draw/repetition handling is incomplete.
- FEN validation and malformed-input handling need hardening.
- Quiescence and check-evasion behavior need additional tactical tests.
- The three profiles currently differ mainly by default search depth.
- Elo strength has not been measured.

## V1 stabilization checklist

1. Verify move generation against a broad Perft suite, including castling, en passant, promotions, and check evasions.
2. Add automated regression tests for FEN positions and UCI move sequences.
3. Harden UCI parsing and implement safe search interruption/time controls.
4. Improve evaluation and ensure each skill profile has a clear, tested behavior.
5. Run self-play and matches against reference engines under controlled conditions.

## License

No license has been selected yet. Add a `LICENSE` file before public redistribution or accepting external contributions.
