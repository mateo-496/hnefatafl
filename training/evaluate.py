import sys

import numpy as np
import torch
import torch.nn.functional as F

from dataset import load, split_by_game
from model import Model
from train import to_tensors

LAM = 0.8   # the same as in training

data = load(sys.argv[1] if len(sys.argv) > 1 else "data/v2_d4.txt")
train, val = split_by_game(data)

saved = torch.load("data/model.pt", map_location="cpu")
model = Model([148, 64, 32, 1])
model.load_state_dict(saved["model"])
model.eval()

def tensors(part):
    planes, side, y = to_tensors(part, saved["K"], saved["b"], LAM, "cpu")
    return planes.float(), side.float(), y

def inputs(planes, side):   # the 148 inputs, plus a constant
    return torch.cat([planes.flatten(1), side[:, None], torch.ones(len(side), 1)], 1)

planes, side, y = tensors(train)
val_planes, val_side, val_y = tensors(val)
floor = F.binary_cross_entropy(val_y, val_y)

def show(name, p):
    p = p.clamp(1e-4, 1 - 1e-4)
    loss = F.binary_cross_entropy(p, val_y) - floor
    r = np.corrcoef(p, val_y)[0, 1] if p.std() > 0 else 0
    print(f"{name:10} loss {loss:.4f}   correlation {r:.2f}")

show("constant", torch.full_like(val_y, y.mean().item()))
w = torch.linalg.lstsq(inputs(planes, side), y[:, None], driver="gelsd").solution
show("linear", (inputs(val_planes, val_side) @ w).squeeze(1))
with torch.no_grad():
    show("network", torch.sigmoid(model(val_planes, val_side)))