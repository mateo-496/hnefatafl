#pragma once

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "board.hpp"

// The network trained in training/. This version is simple and slow: it is
// the reference that a faster one has to agree with.

struct Layer {
    int inputs;
    int outputs;
    std::vector<float> weights;  // from input i to output o: [o * inputs + i]
    std::vector<float> biases;   // one per output
};

struct Network {
    // The score that `evaluate` would give is about K * output + b.
    double K, b;
    std::vector<Layer> layers;
};

// Reads the file written by training/export.py.
inline Network load_network(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("cannot open " + path);

    Network network;
    int count = 0;
    file >> network.K >> network.b >> count;
    std::vector<int> sizes(count);
    for (int& size : sizes) file >> size;

    for (std::size_t l = 0; l + 1 < sizes.size(); l++) {
        Layer layer;
        layer.inputs = sizes[l];
        layer.outputs = sizes[l + 1];
        layer.weights.resize(layer.inputs * layer.outputs);
        for (float& weight : layer.weights) file >> weight;
        layer.biases.resize(layer.outputs);
        for (float& bias : layer.biases) file >> bias;
        network.layers.push_back(layer);
    }

    if (!file || network.layers.empty())
        throw std::runtime_error(path + " is incomplete");
    return network;
}

// The board as 0s and 1s, in the same order as training/dataset.py:
// plane * N * N + row * N + col, then 1 if the attackers are to move.
template <class V>
std::vector<float> network_inputs(const Board<V>& board) {
    constexpr int N = V::N;
    std::vector<float> x(3 * N * N + 1, 0.0f);

    for (int row = 0; row < N; row++) {
        for (int col = 0; col < N; col++) {
            const Cell cell = board.cells[board.index(row, col)];
            if (cell == Cell::Empty) continue;
            const int plane = cell == Cell::Attacker   ? 0
                              : cell == Cell::Defender ? 1
                                                       : 2;
            x[plane * N * N + row * N + col] = 1;
        }
    }
    x.back() = board.turn == Side::Attackers ? 1 : 0;
    return x;
}

// The raw output of the network. Higher is better for the attackers.
template <class V>
double evaluate_network(const Network& network, const Board<V>& board) {
    std::vector<float> x = network_inputs(board);

    for (std::size_t l = 0; l < network.layers.size(); l++) {
        const Layer& layer = network.layers[l];
        const bool last = l + 1 == network.layers.size();

        std::vector<float> y(layer.outputs);
        for (int o = 0; o < layer.outputs; o++) {
            float sum = layer.biases[o];
            for (int i = 0; i < layer.inputs; i++)
                sum += layer.weights[o * layer.inputs + i] * x[i];
            y[o] = last ? sum : std::clamp(sum, 0.0f, 1.0f);
        }
        x = y;  // the outputs of this layer are the inputs of the next
    }
    return x[0];
}
