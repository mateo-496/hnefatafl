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

    with open(output, "w") as file:
        print(saved["K"], saved["b"], file=file)
        print(len(saved["layers"]), *saved["layers"], file=file)
        for layer in model.layers:
            print(*layer.weight.flatten().tolist(), file=file)
            print(*layer.bias.flatten().tolist(), file=file)

def export_test(path, data_path, output, count=200):
    _, model = load_model(path)
    _, val = split_by_game(load(data_path))
    planes, side = val["planes"][:count], val["side"][:count]
    with torch.no_grad():
        answers = model(torch.from_numpy(planes).float(),
                        torch.from_numpy(side).float()).tolist()

    with open(output, "w") as file:
        for board, s, answer in zip(planes, side, answers):
            print(decode(board), "A" if s == 1 else "D", answer, file=file)

if __name__ == "__main__":
    MODEL = "data/model.pt"
    DATA = "data/v2_d4.txt"

    export(MODEL, "data/network.txt")
    export_test(MODEL, DATA, "data/network_test.txt")
    print("written: data/network.txt and data/network_test.txt")