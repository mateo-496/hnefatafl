import sys
from pathlib import Path

import torch

from dataset import decode, load, split_by_game
from model import Model

def load_model(path):
    saved = torch.load(path, map_location="cpu")
    model = Model(saved["layers"])
    model.load_state_dict(saved["model"])
    model.eval()
    return saved, model

def export(path, output):
    saved, model = load_model(path)
    Path(output).parent.mkdir(parents=True, exist_ok=True)

    with open(output, "w") as file:
        print(saved["K"], saved["b"], file=file)
        print(len(saved["layers"]), *saved["layers"], file=file)
        for layer in model.layers:
            print(*layer.weight.flatten().tolist(), file=file)
            print(*layer.bias.flatten().tolist(), file=file)

def export_test(path, data_path, output, count=200):
    _, model = load_model(path)
    _, val = split_by_game(load(data_path))
    if 3 * val["planes"].shape[-1] ** 2 + 1 != model.layers[0].in_features:
        raise SystemExit(f"{data_path} and {path} are not the same variant")
    planes, side = val["planes"][:count], val["side"][:count]
    with torch.no_grad():
        answers = model(torch.from_numpy(planes).float(),
                        torch.from_numpy(side).float()).tolist()

    with open(output, "w") as file:
        for board, s, answer in zip(planes, side, answers):
            print(decode(board), "A" if s == 1 else "D", answer, file=file)

if __name__ == "__main__":
    if len(sys.argv) not in (3, 5):
        raise SystemExit("usage: export.py student.pt network.txt [games.txt network_test.txt]")

    student, network = sys.argv[1:3]
    export(student, network)
    print("exported", student, "to", network)

    if len(sys.argv) == 5:
        games, test = sys.argv[3:5]
        export_test(student, games, test)
        print("test positions in", test)
