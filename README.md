# Hnefatafl engine

An engine for hnefatafl (Viking chess), inspired by Stockfish: a fast C++ search, with a small neural network to judge positions. It learns by playing against itself, without any human games.

**[Play against it in your browser](https://mateo-496.github.io/projects/hnefatafl/)**, where the same C++ code runs as WebAssembly.

It currently plays **Brandubh**, the 7×7 version of the game. Copenhagen hnefatafl, on an 11×11 board, is in progress.

## Results

Each version adds one thing to the one before. Versions play each other with 20 ms per move, 1,000 games per pair.

| Version | What it adds | Elo |
|---|---|--:|
| Minimax | Tries every move and counts pieces | 0 |
| Alpha-beta | Skips moves that can't change the answer | 100 |
| Position memory | Remembers positions, tries good moves first | 126 |
| Better formula | Looks at how freely the king can move | 189 |
| First network | A neural network replaces the formula | 365 |
| Self-play 1 | Trained on 10,000 games of the first network | 410 |
| Self-play 2 | A second round of self-play | 454 |
| Self-play 3 | A third round | 462 |

The last step (+8) is within the margin of error. With strong play on both sides, defenders win most games: 93% when the two latest networks play each other.

## How it works

- **Search:** iterative deepening with alpha-beta pruning, a transposition table and move ordering. From the start, there are 41.8 million positions five moves ahead. The engine needs about 185,000 of them to find the same answer.
- **Network:** 148 inputs of 0 or 1 (attackers, defenders and king on each square, plus the side to move), two hidden layers of 64 and 32 units, and one output. That is 11,649 weights. The engine only adds up the weights of the inputs that are 1, at most 14 of them.
- **Learning:** the best network plays 10,000 games against itself, searching 4 moves ahead. A new network learns to predict the search's score and the winner, then replaces the best one if it scores at least 52% against it.

## Build

You need `make` and a C++20 compiler. The engine itself has no dependencies.

```bash
make         # build the programs into build/
make test    # run every test
```

The programs are compiled for your processor (`-march=native`), so they may not run on another computer.

## Use

Compare two networks, over 200 openings played from both sides:

```bash
./build/match 200 20ms networks/self_play_3.txt networks/h64.txt   # 20 ms per move
./build/match 200 4    networks/self_play_3.txt networks/h64.txt   # 4 moves ahead
./build/match 200 4    networks/self_play_3.txt                    # against the formula
```

Watch the engine play itself:

```bash
./build/generate
```

## Train

Training needs Python with PyTorch, NumPy and tqdm.

To run the whole self-play loop (generate games, train, export, compare), starting from `networks/h64.txt`:

```bash
python training/loop.py 3    # 3 rounds, results in runs/brandubh/
```

To do one step at a time:

```bash
mkdir -p data
./build/generate data/games.txt 1000 4 7 8    # 1,000 games, depth 4, seed 7, 8 threads
python training/train.py student data/games.txt --output data/student.pt
python training/export.py data/student.pt data/network.txt
./build/match 200 4 data/network.txt networks/h64.txt
```

## Files

| Folder | Contents |
|---|---|
| `engine/` | Rules, search, handwritten formula and network, as C++ headers |
| `tools/` | `generate` (self-play games), `match` (compare two players), `random_game` |
| `training/` | Training, export and the self-play loop, in PyTorch |
| `networks/` | Trained networks, as text files |
| `tests/` | Tests for the rules, the search and the network |

## Rules of Brandubh

- Defenders win if the king reaches a corner. Attackers win if they capture him.
- Every piece slides any distance in a straight line, like a rook. Only the king may stop on the centre square or a corner.
- A piece is captured when it is trapped between two enemies. A corner or the empty centre can stand in for one of them.
- The king is captured by two attackers, or by one attacker and a corner. On the centre square it takes four.
- Making the same position occur a third time loses.

## Next steps

- Copenhagen rules on 11×11: the king's capture by four attackers, the shieldwall, the edge fort and the encirclement
- Training the small network from a much larger one
- Inputs that depend on where the king is
