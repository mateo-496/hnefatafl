// Python, evaluate_network and FastNetwork must give the same answers.
// Run training/export.py first.

#include <cmath>
#include <fstream>
#include <iostream>
#include <numeric>
#include <string>

#include "board.hpp"
#include "nnue.hpp"
#include "variants.hpp"

// "49 squares", 'A' or 'D' -> board
Board<Brandubh> read_board(const std::string& squares, char turn) {
    constexpr int N = Brandubh::N;
    std::string text;
    for (int row = 0; row < N; row++)
        text += squares.substr(row * N, N) + '\n';
    return parse<Brandubh>(text + turn + '\n');
}

int main() {
    const auto start = parse<Brandubh>(Brandubh::START);
    const auto x = network_inputs(start);
    const bool inputs_ok = x.size() == 148 && x[66] == 1 && x[122] == 1 &&
                           std::accumulate(x.begin(), x.end(), 0.0f) == 14;
    std::cout << (inputs_ok ? "ok    " : "FAIL  ") << "inputs of the start position\n";
    if (!inputs_ok) return 1;

    std::ifstream file("../data/network_test.txt");
    if (!file) {
        std::cout << "skipped: run training/export.py to compare with Python\n";
        return 0;
    }

    const Network network = load_network("../data/network.txt");
    const FastNetwork<Brandubh> fast(network);
    std::string squares;
    char turn;
    double expected, worst = 0, worst_fast = 0;
    int positions = 0;
    while (file >> squares >> turn >> expected) {
        const auto board = read_board(squares, turn);
        const double got = evaluate_network(network, board);
        const double gap = std::abs(got - expected);
        if (gap > 1e-3 && worst <= 1e-3)
            std::cout << "first difference: " << squares << ' ' << turn
                      << "  Python " << expected << ", C++ " << got << '\n';
        worst = std::max(worst, gap);
        worst_fast = std::max(worst_fast, std::abs(fast.evaluate(board) - got));
        positions++;
    }
    const bool ok = positions > 0 && worst <= 1e-3;
    std::cout << (ok ? "ok    " : "FAIL  ") << positions
              << " positions, largest difference " << worst << '\n';
    const bool fast_ok = positions > 0 && worst_fast <= 1e-3;
    std::cout << (fast_ok ? "ok    " : "FAIL  ")
              << "FastNetwork, largest difference " << worst_fast << '\n';
    return ok && fast_ok ? 0 : 1;
}
