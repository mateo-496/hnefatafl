"""Looks at a data file before training on it.

    python training/explore.py data/v2_d4.txt
"""

import sys

import numpy as np

from dataset import load, select, split_by_game

FORCED_WIN = 9000  # beyond this, the search has seen the end of the game


def show_summary(data):
    games = len(np.unique(data["games"]))
    positions = len(data["scores"])
    print(f"{positions} positions, {games} games, "
          f"{positions / games:.1f} positions per game")

    boards = data["planes"].reshape(positions, -1)
    keys = np.concatenate([boards, data["side"][:, None]], axis=1)
    different = len(np.unique(np.packbits(keys, axis=1), axis=0))
    print(f"{different / positions:.1%} different positions")


def show_endings(data):
    # The lines of a game follow each other in the file.
    last = np.append(np.diff(data["games"]) != 0, True)
    scores, winner = data["scores"][last], data["winner"][last]
    print(f"attackers win {winner.mean():.1%} of the games")
    print(f"  king captured  {(scores > FORCED_WIN).mean():.1%}")
    print(f"  king escaped   {(scores < -FORCED_WIN).mean():.1%}")
    print(f"  other          {(np.abs(scores) <= FORCED_WIN).mean():.1%}")


def show_table(data, step=10):
    """How often do the attackers win, for each range of scores?"""
    print("    score  positions  attackers win")
    for low in range(-60, 100, step):
        mask = (data["scores"] >= low) & (data["scores"] < low + step)
        if mask.sum() >= 100:
            print(f"{low:4} to {low + step:3}  {mask.sum():8}  "
                  f"{data['winner'][mask].mean():.2f}")


def log_loss(p, winner):
    p = np.clip(p, 1e-6, 1 - 1e-6)
    return -np.mean(winner * np.log(p) + (1 - winner) * np.log(1 - p))


def win_chance(scores, K, b):
    return 1 / (1 + np.exp(-(scores - b) / K))


def fit_scale(scores, winner, steps=20):
    """K and b so that sigmoid((score - b) / K) best predicts the winner.

    This is logistic regression on one input, solved with Newton's method.
    """
    mean, spread = scores.mean(), scores.std()
    x = np.stack([(scores - mean) / spread, np.ones(len(scores))], axis=1)
    w = np.zeros(2)
    for _ in range(steps):
        p = 1 / (1 + np.exp(-x @ w))
        gradient = x.T @ (p - winner)
        hessian = (x * (p * (1 - p))[:, None]).T @ x
        w -= np.linalg.solve(hessian, gradient)
    K = spread / w[0]
    b = mean - w[1] * K
    return K, b


if __name__ == "__main__":
    data = load(sys.argv[1] if len(sys.argv) > 1 else "data/v2_d4.txt")
    show_summary(data)
    show_endings(data)
    print()
    show_table(data)

    # Forced wins are already certain and would distort the fit.
    train, val = split_by_game(data)
    train, val = (select(part, np.abs(part["scores"]) < FORCED_WIN)
                  for part in (train, val))
    K, b = fit_scale(train["scores"].astype(np.float64), train["winner"])
    p = win_chance(val["scores"].astype(np.float64), K, b)
    baseline = np.full(len(val["winner"]), train["winner"].mean())
    print(f"\nK = {K:.1f}, b = {b:.1f}")
    print(f"validation loss {log_loss(p, val['winner']):.3f}, "
          f"always the average: {log_loss(baseline, val['winner']):.3f}")