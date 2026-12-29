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

// The same calculation as evaluate_network, much faster. The sizes are fixed
// when compiling: change H1 and H2 if you train a network of another size.
template <class V, int H1 = 64, int H2 = 32>
struct FastNetwork {
    static constexpr int N = V::N;
    static constexpr int IN = 3 * N * N + 1;

    // The weights that leave one input are next to each other in memory:
    // [input][output], the opposite of Layer.
    alignas(64) float w1[IN][H1];
    alignas(64) float w2[H1][H2];
    alignas(64) float w3[H2];
    alignas(64) float b1[H1];
    alignas(64) float b2[H2];
    float b3;

    explicit FastNetwork(const Network& network) {
        const std::vector<Layer>& layers = network.layers;
        if (layers.size() != 3 || layers[0].inputs != IN ||
            layers[0].outputs != H1 || layers[1].outputs != H2 ||
            layers[2].outputs != 1)
            throw std::runtime_error("the network has the wrong size");

        for (int i = 0; i < IN; i++)
            for (int o = 0; o < H1; o++)
                w1[i][o] = layers[0].weights[o * IN + i];
        for (int i = 0; i < H1; i++)
            for (int o = 0; o < H2; o++)
                w2[i][o] = layers[1].weights[o * H1 + i];
        for (int i = 0; i < H2; i++) w3[i] = layers[2].weights[i];

        std::copy(layers[0].biases.begin(), layers[0].biases.end(), b1);
        std::copy(layers[1].biases.begin(), layers[1].biases.end(), b2);
        b3 = layers[2].biases[0];
    }

    double evaluate(const Board<V>& board) const {
        // Layer 1: the inputs are 0 or 1, so add the weights of the pieces on
        // the board and ignore everything else.
        alignas(64) float h1[H1];
        std::copy(b1, b1 + H1, h1);
        for (int row = 0; row < N; row++) {
            for (int col = 0; col < N; col++) {
                const Cell cell = board.cells[board.index(row, col)];
                if (cell == Cell::Empty) continue;
                const int plane = cell == Cell::Attacker   ? 0
                                  : cell == Cell::Defender ? 1
                                                           : 2;
                add(h1, w1[plane * N * N + row * N + col]);
            }
        }
        if (board.turn == Side::Attackers) add(h1, w1[IN - 1]);
        for (float& h : h1) h = std::clamp(h, 0.0f, 1.0f);

        // Layer 2: one input at a time, so that the inner loop updates all
        // the outputs together.
        alignas(64) float h2[H2];
        std::copy(b2, b2 + H2, h2);
        for (int i = 0; i < H1; i++) {
            if (h1[i] == 0) continue;  // often true after the clamp
            for (int o = 0; o < H2; o++) h2[o] += w2[i][o] * h1[i];
        }
        for (float& h : h2) h = std::clamp(h, 0.0f, 1.0f);

        // Layer 3
        float output = b3;
        for (int i = 0; i < H2; i++) output += w3[i] * h2[i];
        return output;
    }

private:
    static void add(float (&sum)[H1], const float (&weights)[H1]) {
        for (int o = 0; o < H1; o++) sum[o] += weights[o];
    }
};
