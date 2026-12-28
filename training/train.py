import sys
 
import numpy as np
import torch
import torch.nn.functional as F
from tqdm import tqdm
 
from dataset import load, select, split_by_game
from explore import FORCED_WIN, fit_scale
from model import Model
 
LAYERS = [148, 64, 32, 1]
LAM = 0.8  # 1: learn the score only, 0: learn the winner only
OUTPUT = "data/model.pt"
 
device = "cuda" if torch.cuda.is_available() else "cpu"
 
 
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
        p = torch.sigmoid(model(self.planes.float(), self.side.float()))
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
 
 
def train(model, path, epochs=100, batch_size=1024, lr=1e-3):
    data = load(path)
    train_data, val_data = split_by_game(data)
    quiet = select(train_data, np.abs(train_data["scores"]) < FORCED_WIN)
    K, b = fit_scale(quiet["scores"].astype(np.float64), quiet["winner"])
    K, b = float(K), float(b)
 
    planes, side, target = to_tensors(train_data, K, b, LAM, device)
    val_planes, val_side, val_target = to_tensors(val_data, K, b, LAM, device)
    model.to(device)
    optimizer = torch.optim.AdamW(model.parameters(), lr=lr)
 
    # As many training positions as validation positions are enough to judge.
    average = target.mean().item()
    sample = torch.randperm(len(target), device=device)[: len(val_target)]
    on_train = Judge(planes[sample], side[sample], target[sample], average)
    on_val = Judge(val_planes, val_side, val_target, average)
 
    linear = linear_prediction(planes, side, target, val_planes, val_side)
    print(f"{len(target)} training positions, {len(val_target)} validation")
    print(f"K = {K:.1f}, b = {b:.1f}, on {device}")
    print(f"to beat: a single layer has learned {on_val.learned(linear):.1%}\n")
    print("epoch   train     val    average gap")
 
    best, best_epoch = -float("inf"), 0
    bar = tqdm(range(1, epochs + 1), leave=False)
    for epoch in bar:
        model.train()
        for idx in torch.randperm(len(target), device=device).split(batch_size):
            output = model(augment(planes[idx]).float(), side[idx].float())
            loss = F.binary_cross_entropy_with_logits(output, target[idx])
            optimizer.zero_grad()
            loss.backward()
            optimizer.step()
 
        train_learned, _ = on_train.judge(model)
        val_learned, gap = on_val.judge(model)
        if val_learned > best:
            best, best_epoch = val_learned, epoch
            torch.save({"model": model.state_dict(), "K": K, "b": b,
                        "layers": LAYERS, "lam": LAM}, OUTPUT)
 
        bar.set_postfix(val=f"{val_learned:.1%}", best=f"{best:.1%}")
        if epoch == 1 or epoch % 10 == 0:
            bar.write(f"{epoch:5}  {train_learned:6.1%}  {val_learned:6.1%}"
                      f"    {gap:4.1f} points")
 
    print(f"\nbest: {best:.1%} at epoch {best_epoch}, saved in {OUTPUT}")
 
 
if __name__ == "__main__":
    train(Model(LAYERS), sys.argv[1] if len(sys.argv) > 1 else "data/v2_d4.txt")
 