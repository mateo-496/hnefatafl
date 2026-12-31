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

// All the squares, 'A' or 'D' -> board
template <class V>
Board<V> read_board(const std::string& squares, char turn) {
    constexpr int N = V::N;
    std::string text;
    for (int row = 0; row < N; row++)
        text += squares.substr(row * N, N) + '\n';
    return parse<V>(text + turn + '\n');
}

// Compares the files written by export.py. Without them, there is nothing to do.
template <class V>
bool compare(const std::string& name, const std::string& folder) {
    std::ifstream file(folder + "network_test.txt");
    if (!file) {
        std::cout << "skipped " << name << ": no " << folder << "network_test.txt\n";
        return true;
    }
    const Network network = load_network(folder + "network.txt");
    const FastNetwork<V> fast(network);
    std::string squares;
    char turn;
    double expected, worst = 0, worst_fast = 0;
    int positions = 0;
    while (file >> squares >> turn >> expected) {
        const auto board = read_board<V>(squares, turn);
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
    std::cout << (ok ? "ok    " : "FAIL  ") << name << ": " << positions
              << " positions, largest difference " << worst << '\n';
    const bool fast_ok = positions > 0 && worst_fast <= 1e-3;
    std::cout << (fast_ok ? "ok    " : "FAIL  ")
              << name << ": FastNetwork, largest difference " << worst_fast << '\n';
    return ok && fast_ok;
}

template <class V>
bool check_start(const std::string& name) {
    constexpr int SQUARES = V::N * V::N;
    const auto start = parse<V>(V::START);
    const auto x = network_inputs(start);
    int pieces = 0;
    for (const Cell cell : start.cells)
        if (cell != Cell::Empty && cell != Cell::Wall) pieces++;
    const int king = 2 * SQUARES + SQUARES / 2;  // third plane, in the centre
    const bool ok = x.size() == 3 * SQUARES + 1 && x[king] == 1 &&
                    std::accumulate(x.begin(), x.end(), 0.0f) == pieces + 1;
    std::cout << (ok ? "ok    " : "FAIL  ") << name << ": inputs of the start position\n";
    return ok;
}

int main() {
    bool ok = check_start<Brandubh>("brandubh");
    ok &= check_start<Copenhagen>("copenhagen");
    ok &= compare<Brandubh>("brandubh", "../data/");
    ok &= compare<Copenhagen>("copenhagen", "../data/copenhagen/");
    return ok ? 0 : 1;
}
