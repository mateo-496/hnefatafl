#include <cmath>
#include <iostream>
#include <string>

#include "board.hpp"
#include "evaluate.hpp"
#include "variants.hpp"

int failures = 0;

// These numbers assume the default weights: 10 for pieces, 2 for the distance,
// 1 for the mobility, 1 for capture attackers and 0.5 for near attackers.
void check(const std::string& name, const Board<Brandubh>& board,
           double expected) {
    const double got = evaluate(board);
    const bool ok = std::abs(got - expected) < 0.001;
    std::cout << (ok ? "ok    " : "FAIL  ") << name;
    if (!ok) {
        std::cout << "  (expected " << expected << ", got " << got << ")";
        failures++;
    }
    std::cout << '\n';
}

int main() {
    using B = Board<Brandubh>;
    const auto start = parse<Brandubh>(Brandubh::START);
    check("start", start, 8.48528);

    auto board = start;
    board.cells[B::index(0, 3)] = Cell::Empty;
    check("one attacker missing", board, -1.51472);

    board = start;
    board.cells[B::index(2, 3)] = Cell::Empty;
    check("one defender missing", board, 27.48528);

    board = start;
    board.cells[B::index(3, 3)] = Cell::Empty;
    board.cells[B::index(0, 2)] = Cell::King;
    check("king near a corner", board, 1.5);
    return failures ? 1 : 0;
}
