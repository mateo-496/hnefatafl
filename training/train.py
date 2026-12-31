"""Trains the student (small, for the C++ engine) or the teacher (large, GPU).

    python training/train.py student data/v2_d4.txt
    python training/train.py student data/v2_d4.txt --hidden 128 32
    python training/train.py teacher data/v2_d4.txt --channels 64 --blocks 6
    python training/train.py student data/v2_d4.txt --teacher data/teacher_128x8.pt
    python training/train.py student data/copenhagen/games.txt
    python training/train.py --help

Several data files can be given one after the other, all of the same variant.
The size of the board comes from the data: models of 7x7 are saved in data/,
models of 11x11 in data/copenhagen/.

"learned" is the main number: 0% is no better than always giving the same
answer, 100% is perfect. "val" is measured on games never used for training.
"""

import argparse
import math
from pathlib import Path

import numpy as np
import torch
import torch.nn.functional as F
from tqdm import tqdm

from dataset import data_folder, load, select, split_by_game
from explore import FORCED_WIN, fit_scale
from model import Model
from teacher import Teacher

# Used for every option that is not given on the command line.
DEFAULTS = {
    "student": {"epochs": 150, "batch_size": 1024, "lr": 5e-3, "weight_decay": 0.01},
    "teacher": {"epochs": 40, "batch_size": 1024, "lr": 1e-3, "weight_decay": 0.05},
}

device = "cuda" if torch.cuda.is_available() else "cpu"


def read_options():
    parser = argparse.ArgumentParser(
        description="Trains the student or the teacher.",
        formatter_class=argparse.ArgumentDefaultsHelpFormatter)
    parser.add_argument("kind", choices=["student", "teacher"])
    parser.add_argument("data", nargs="+", help="files written by generate")
    parser.add_argument("--output", help="where to save the best model "
                                         "(default: a name made from its size)")

    size = parser.add_argument_group("size")
    size.add_argument("--hidden", type=int, nargs="+", default=[64, 32],
                      help="student: sizes of the hidden layers")
    size.add_argument("--channels", type=int, default=128, help="teacher")
    size.add_argument("--blocks", type=int, default=8, help="teacher")

    learning = parser.add_argument_group("learning")
    learning.add_argument("--lam", type=float, default=0.8,
                          help="1: learn the score only, 0: the winner only")
    learning.add_argument("--teacher", help="student: also learn the answers of "
                                            "this model, trained on the same data")
    learning.add_argument("--teacher-weight", type=float, default=0.7,
                          help="1: learn from the teacher only")
    learning.add_argument("--epochs", type=int, help="student 150, teacher 40")
    learning.add_argument("--batch-size", type=int, help="1024 for both")
    learning.add_argument("--lr", type=float, help="student 0.005, teacher 0.001")
    learning.add_argument("--weight-decay", type=float,
                          help="student 0.01, teacher 0.05")
    learning.add_argument("--seed", type=int, default=0)

    options = parser.parse_args()
    for name, value in DEFAULTS[options.kind].items():
        if getattr(options, name) is None:
            setattr(options, name, value)
    return options


def load_all(paths):
    """Several files as one. Game numbers are shifted so they stay different."""
    parts, first_free = [], 0
    for path in paths:
        part = load(path)
        part["games"] = part["games"] + first_free
        first_free = part["games"].max() + 1
        parts.append(part)
    if len({part["planes"].shape[-1] for part in parts}) > 1:
        raise SystemExit("these files are not all of the same variant")
    return {name: np.concatenate([part[name] for part in parts])
            for name in parts[0]}


def check_winners(data):
    """The scale of the scores can't be found if one side always wins."""
    _, first = np.unique(data["games"], return_index=True)
    rate = data["winner"][first].mean()
    print(f"attackers win {rate:.1%} of {len(first):,} games")
    if not 0.01 <= rate <= 0.99:
        raise SystemExit("one side wins almost every game: there is nothing "
                         "to learn from the winners. Generate other games.")


def make_model(options, n):
    """The model, the name of its file, and what is needed to build it again."""
    if options.kind == "student":
        layers = [3 * n * n + 1, *options.hidden, 1]
        name = "taught_" if options.teacher else "student_"
        name += "_".join(map(str, options.hidden))
        return Model(layers), name, {"layers": layers}
    size = {"n": n, "channels": options.channels, "blocks": options.blocks}
    return Teacher(**size), f"teacher_{options.channels}x{options.blocks}", size


def to_tensors(data, K, b, lam, device):
    planes = torch.from_numpy(data["planes"]).to(device)  # stays uint8
    side = torch.from_numpy(data["side"]).to(device)
    scores = torch.from_numpy(data["scores"]).to(device)
    winner = torch.from_numpy(data["winner"]).float().to(device)
    target = lam * torch.sigmoid((scores - b) / K) + (1 - lam) * winner
    return planes, side, target


def augment(planes):
    """Turns or mirrors the whole batch at random. The score is the same."""
    planes = torch.rot90(planes, k=int(torch.randint(4, ())), dims=(2, 3))
    if torch.rand(()) < 0.5:
        planes = planes.flip(3)
    return planes


def error(p, target):
    """0 when p is exactly the target. p holds chances between 0 and 1."""
    p = p.clamp(1e-6, 1 - 1e-6)
    floor = F.binary_cross_entropy(target, target)
    return (F.binary_cross_entropy(p, target) - floor).item()


class Judge:
    """Measures predictions on a fixed set of positions."""

    def __init__(self, planes, side, target, average):
        self.planes, self.side, self.target = planes, side, target
        self.constant_error = error(torch.full_like(target, average), target)

    def learned(self, p):
        """0 for a constant answer, 1 for a perfect one."""
        return 1 - error(p, self.target) / self.constant_error

    @torch.no_grad()
    def judge(self, model):
        model.eval()
        # In pieces, so that the teacher does not need too much memory.
        output = torch.cat([
            model(planes.float(), side.float())
            for planes, side in zip(self.planes.split(8192), self.side.split(8192))
        ])
        p = torch.sigmoid(output)
        # How far the prediction is from the target, on average, in points.
        gap = 100 * (p - self.target).abs().mean().item()
        return self.learned(p), gap


def linear_prediction(planes, side, target, val_planes, val_side):
    """The best possible network with a single layer, for comparison."""

    def inputs(planes, side):
        ones = torch.ones(len(side), 1, device=side.device)
        return torch.cat([planes.flatten(1).float(), side[:, None].float(), ones], 1)

    x = inputs(planes, side)
    small = 1e-2 * torch.eye(x.shape[1], device=x.device)
    w = torch.linalg.solve(x.T @ x + small, x.T @ target)
    return inputs(val_planes, val_side) @ w


@torch.no_grad()
def teacher_answers(path, planes, side):
    """The teacher's chances of winning, averaged over the 8 symmetries."""
    saved = torch.load(path, map_location=device)
    if saved["n"] != planes.shape[-1]:
        raise SystemExit(f"{path} was trained on another variant")
    teacher = Teacher(saved["n"], saved["channels"], saved["blocks"]).to(device)
    teacher.load_state_dict(saved["model"])
    teacher.eval()

    total = torch.zeros(len(side), device=device)
    for mirrored in (planes, planes.flip(3)):
        for k in range(4):
            boards = torch.rot90(mirrored, k, dims=(2, 3))
            total += torch.cat([
                torch.sigmoid(teacher(some.float(), who.float()))
                for some, who in zip(boards.split(8192), side.split(8192))
            ])
    return total / 8


def train(options):
    torch.manual_seed(options.seed)
    data = load_all(options.data)
    check_winners(data)
    train_data, val_data = split_by_game(data)
    quiet = select(train_data, np.abs(train_data["scores"]) < FORCED_WIN)
    K, b = fit_scale(quiet["scores"].astype(np.float64), quiet["winner"])
    K, b = float(K), float(b)

    planes, side, target = to_tensors(train_data, K, b, options.lam, device)
    val_planes, val_side, val_target = to_tensors(val_data, K, b, options.lam, device)

    n = planes.shape[-1]
    model, name, size = make_model(options, n)
    output_path = Path(options.output or data_folder(n) / f"{name}.pt")
    output_path.parent.mkdir(parents=True, exist_ok=True)
    model.to(device)

    steps_per_epoch = math.ceil(len(target) / options.batch_size)
    optimizer = torch.optim.AdamW(model.parameters(), lr=options.lr,
                                  weight_decay=options.weight_decay)
    # The learning rate rises quickly to its maximum, then slowly goes to 0.
    scheduler = torch.optim.lr_scheduler.OneCycleLR(
        optimizer, max_lr=options.lr, total_steps=options.epochs * steps_per_epoch)

    average = target.mean().item()
    sample = torch.randperm(len(target), device=device)[: len(val_target)]
    on_train = Judge(planes[sample], side[sample], target[sample], average)
    on_val = Judge(val_planes, val_side, val_target, average)

    linear = linear_prediction(planes, side, target, val_planes, val_side)

    # From here on, target is what the model learns. The measurements above keep
    # the real targets, so a taught student compares with an untaught one.
    if options.teacher:
        w = options.teacher_weight
        target = w * teacher_answers(options.teacher, planes, side) + (1 - w) * target
        teacher_learned = on_val.learned(
            teacher_answers(options.teacher, val_planes, val_side))

    count = sum(p.numel() for p in model.parameters())
    print(f"{options.kind}: {count:,} parameters, on {device}")
    print(f"{len(target):,} training positions, {len(val_target):,} validation")
    print(f"K = {K:.1f}, b = {b:.1f}, lam = {options.lam}")
    print(f"{options.epochs} epochs of {steps_per_epoch} steps, "
          f"batch size {options.batch_size}, lr {options.lr}")
    print(f"to beat: a single layer has learned {on_val.learned(linear):.1%}")
    if options.teacher:
        print(f"the teacher has learned {teacher_learned:.1%}, weight {w}")
    print()
    print("epoch   train     val    average gap")

    best, best_epoch = -float("inf"), 0
    show_every = max(1, options.epochs // 15)
    bar = tqdm(range(1, options.epochs + 1), leave=False)
    for epoch in bar:
        model.train()
        order = torch.randperm(len(target), device=device)
        for idx in order.split(options.batch_size):
            output = model(augment(planes[idx]).float(), side[idx].float())
            loss = F.binary_cross_entropy_with_logits(output, target[idx])
            optimizer.zero_grad()
            loss.backward()
            optimizer.step()
            scheduler.step()

        train_learned, _ = on_train.judge(model)
        val_learned, gap = on_val.judge(model)
        if val_learned > best:
            best, best_epoch = val_learned, epoch
            torch.save({"model": model.state_dict(), "K": K, "b": b,
                        "lam": options.lam, "kind": options.kind, **size},
                       output_path)

        bar.set_postfix(val=f"{val_learned:.1%}", best=f"{best:.1%}")
        if epoch == 1 or epoch % show_every == 0 or epoch == options.epochs:
            bar.write(f"{epoch:5}  {train_learned:6.1%}  {val_learned:6.1%}"
                      f"    {gap:4.1f} points")

    print(f"\nbest: {best:.1%} at epoch {best_epoch}, saved in {output_path}")


if __name__ == "__main__":
    train(read_options())
