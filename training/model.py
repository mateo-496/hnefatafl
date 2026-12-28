import torch.nn as nn
import torch

class Model(nn.Module):
    def __init__(self, layers):
        super().__init__()
        self.layers = nn.ModuleList(
            nn.Linear(a, b) for a, b in zip(layers[:-1], layers[1:])
        )
    
    def forward(self, planes, side):
        batch, _, n, _ = planes.shape
        x = planes.reshape(batch, n * n * 3)
        x = torch.cat([x, side.unsqueeze(1)], dim=1)
        for layer in self.layers[:-1]:
            x = torch.clamp(layer(x), 0, 1)
        return self.layers[-1](x).squeeze(1)