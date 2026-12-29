"""A large network for the GPU, to teach the small one.

    python training/teacher.py data/v2_d4.txt
"""

import sys

import torch
import torch.nn as nn


class Block(nn.Module):
    """Two convolutions, added to what came in."""

    def __init__(self, channels):
        super().__init__()
        self.body = nn.Sequential(
            nn.Conv2d(channels, channels, 3, padding=1, bias=False),
            nn.BatchNorm2d(channels),
            nn.ReLU(),
            nn.Conv2d(channels, channels, 3, padding=1, bias=False),
            nn.BatchNorm2d(channels),
        )

    def forward(self, x):
        return torch.relu(x + self.body(x))


class Teacher(nn.Module):
    def __init__(self, n=7, channels=128, blocks=8):
        super().__init__()
        self.start = nn.Sequential(
            nn.Conv2d(4, channels, 3, padding=1, bias=False),
            nn.BatchNorm2d(channels),
            nn.ReLU(),
        )
        self.middle = nn.Sequential(*[Block(channels) for _ in range(blocks)])
        self.end = nn.Sequential(
            nn.Conv2d(channels, 8, 1, bias=False),
            nn.BatchNorm2d(8),
            nn.ReLU(),
            nn.Flatten(),
            nn.Linear(8 * n * n, 128),
            nn.ReLU(),
            nn.Linear(128, 1),
        )

    def forward(self, planes, side):
        # planes: (batch, 3, n, n), side: (batch,). Same answer as Model.
        batch, _, n, _ = planes.shape
        side = side[:, None, None, None].expand(batch, 1, n, n)
        x = torch.cat([planes, side], dim=1)
        return self.end(self.middle(self.start(x))).squeeze(1)


if __name__ == "__main__":
    import train as training

    teacher = Teacher()
    out = teacher(torch.zeros(5, 3, 7, 7), torch.zeros(5))
    assert out.shape == (5,), out.shape
    print(f"{sum(p.numel() for p in teacher.parameters()):,} parameters")

    training.OUTPUT = "data/teacher.pt"
    path = sys.argv[1] if len(sys.argv) > 1 else "data/v2_d4.txt"
    training.train(teacher, path, lr=1e-3)