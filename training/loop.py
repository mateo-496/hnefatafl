"""Generate, train, export, match, and again.

    python training/loop.py 5        plays 5 more rounds
"""

from pathlib import Path
import shutil
import subprocess
import sys

RUN = Path("runs/brandubh")
BEST = RUN / "best.txt"         # always a copy of the best network
START = "networks/h64.txt"      # the first one

GAMES = 10_000        # per round, 10_000 for real
EPOCHS = 150         # 150 for real
OPENINGS = 1000       # per match, 1000 for real
DEPTH = 4
WINDOW = 3          # train on the games of the last 3 rounds
ACCEPT = 0.52       # match score against previous best needed to become the best


def run(command, read=False):
    command = [str(part) for part in command]
    print("$", *command)
    if not read:
        subprocess.run(command, check=True)
        return None
    result = subprocess.run(command, check=True, stdout=subprocess.PIPE, text=True)
    print(result.stdout)
    return result.stdout


def read_score(text):
    """'... scores 53.8% (+/- 2.0)'  ->  0.538"""
    last_line = text.strip().splitlines()[-1]
    return float(last_line.split("scores")[-1].split("%")[0]) / 100


def folder(number):
    return RUN / f"round_{number:02}"


def play_round(number):
    here = folder(number)
    here.mkdir(parents=True, exist_ok=True)
    games = here / "games.txt"
    student = here / "student.pt"
    network = here / "network.txt"

    run(["build/generate", games, GAMES, DEPTH, number,
         "--network", BEST, "--overwrite"])

    first = max(1, number - WINDOW + 1)
    data = [folder(n) / "games.txt" for n in range(first, number + 1)]
    run([sys.executable, "training/train.py", "student", *data,
         "--output", student, "--epochs", EPOCHS])

    run([sys.executable, "training/export.py", student, network])

    score = read_score(run(["build/match", OPENINGS, DEPTH, network, BEST], read=True))
    progress = read_score(run(["build/match", OPENINGS, DEPTH, network, START], read=True))
    accepted = score >= ACCEPT
    if accepted:
        shutil.copy(network, BEST)

    with open(RUN / "history.csv", "a") as file:
        print(number, score, progress, accepted, sep=",", file=file)
    print(f"round {number}: {score:.1%} (best), {progress:.1%} (start), "
          f"{'accepted' if accepted else 'rejected'}\n")


def next_round():
    """One more than the last round written in the history."""
    history = RUN / "history.csv"
    if not history.exists():
        return 1
    return int(history.read_text().splitlines()[-1].split(",")[0]) + 1


if __name__ == "__main__":
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 1
    RUN.mkdir(parents=True, exist_ok=True)
    if not BEST.exists():
        shutil.copy(START, BEST)
    first = next_round()
    for number in range(first, first + rounds):
        play_round(number)