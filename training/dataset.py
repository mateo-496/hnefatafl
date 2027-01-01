import math
from pathlib import Path

import numpy as np

PIECES = "ADK"  # plane 0, plane 1, plane 2

# The size of the board tells which game a data file or a model belongs to.
VARIANTS = {7: "brandubh", 11: "copenhagen"}


def data_folder(n) -> Path:
    """Where the models of a board of size n go. Created if it is missing.

    Brandubh came first and stays directly in data/. Every other variant has
    its own folder, so that no file can replace one of another variant.
    """
    variant = VARIANTS[n]
    path = Path("data") if variant == "brandubh" else Path("data") / variant
    path.mkdir(parents=True, exist_ok=True)
    return path


def encode_all(boards: list[str]) -> np.ndarray:
    """Boards as text -> uint8 array of shape (number of boards, 3, n, n)."""
    n = math.isqrt(len(boards[0]))
    chars = np.frombuffer("".join(boards).encode(), dtype=np.uint8)
    chars = chars.reshape(len(boards), n, n)
    planes = [chars == ord(piece) for piece in PIECES]
    return np.stack(planes, axis=1).astype(np.uint8)


def encode(board: str) -> np.ndarray:
    """One board as text -> uint8 array of shape (3, n, n)."""
    return encode_all([board])[0]


def decode(planes: np.ndarray) -> str:
    """The reverse of encode."""
    chars = np.full(planes[0].shape, ".")
    for plane, piece in zip(planes, PIECES):
        chars[plane.astype(bool)] = piece
    return "".join(chars.flatten())


def load(path) -> dict[str, np.ndarray]:
    """One entry per position in every array.

    games   the number of the game
    planes  (3, n, n), see encode
    side    1 if the attackers are to move, 0 for the defenders
    scores  from the search, positive when the attackers are better
    winner  1 if the attackers won the game, 0 if the defenders did
    """
    with open(path) as file:
        rows = [line.split() for line in file]
    games, boards, sides, scores, winners = zip(*rows)
    return {
        "games": np.array(games, dtype=np.int32),
        "planes": encode_all(boards),
        "side": (np.array(sides) == "A").astype(np.uint8),
        "scores": np.array(scores, dtype=np.float32),
        "winner": np.array(winners, dtype=np.float32),
    }


def select(data, mask):
    """Keeps the positions where the mask is True."""
    return {name: array[mask] for name, array in data.items()}


def split_by_game(data, fraction=0.1, seed=0):
    """Training and validation data. A game is never in both."""
    ids = np.unique(data["games"])
    np.random.default_rng(seed).shuffle(ids)
    val_ids = ids[: int(len(ids) * fraction)]
    is_val = np.isin(data["games"], val_ids)
    return select(data, ~is_val), select(data, is_val)


if __name__ == "__main__":
    START = "...A......A......D...AADKDAA...D......A......A..."
    OTHER = "...A......A......D...A.DK.AA.A.D.D.....A.......A."

    assert encode(START).shape == (3, 7, 7)
    assert encode(START).sum(axis=(1, 2)).tolist() == [8, 4, 1]
    assert encode(START)[2, 3, 3] == 1  # the king in the centre
    assert encode(START).flatten()[66] == 1  # defender at row 2, column 3
    LARGE = "." * 60 + "K" + "." * 60  # 11x11
    assert encode(LARGE).shape == (3, 11, 11)
    for board in (START, OTHER, LARGE):
        assert decode(encode(board)) == board
    print("dataset checks passed")
