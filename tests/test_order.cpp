#include <algorithm>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>

#include "board.hpp"
#include "moves.hpp"
#include "play.hpp"
#include "search.hpp"
#include "variants.hpp"

using B = Board<Brandubh>;

int failures = 0;

void report(const std::string& name, bool ok) {
    std::cout << (ok ? "ok    " : "FAIL  ") << name << '\n';
    if (!ok) failures++;
}

int pieces(const B& board) {
    return static_cast<int>(
        std::count_if(board.cells.begin(), board.cells.end(), [](Cell cell) {
            return cell != Cell::Empty && cell != Cell::Wall;
        }));
}

bool promising(const B& board, Move move) {
    return board.is_corner(move.to) || pieces(play(board, move)) < pieces(board);
}

// `expected` is the number of captures and corner moves in this position.
void check(const std::string& name, const B& board, int expected) {
    const std::vector<Move> before = legal_moves(board);
    std::vector<Move> after = before;
    order_moves(board, after);

    // No move may be lost, added or repeated.
    auto same = [](Move a, Move b) { return a.from == b.from && a.to == b.to; };
    report(name + ": same moves as before",
           after.size() == before.size() &&
               std::is_permutation(after.begin(), after.end(), before.begin(),
                                   same));

    auto good = [&](Move move) { return promising(board, move); };
    report(name + ": the promising moves come first",
           std::count_if(after.begin(), after.end(), good) == expected &&
               std::is_partitioned(after.begin(), after.end(), good));
}

int main() {
    const auto start = parse<Brandubh>(Brandubh::START);
    check("start", start, 0);

    // One attacker can drop next to the defender and capture him.
    check("soldier capture",
          parse<Brandubh>("...A...\n.......\n.AD....\n.......\n.......\n"
                          ".......\n.....K.\nA\n"),
          1);

    // The same, with the king as the victim.
    check("king capture",
          parse<Brandubh>("...A...\n.......\n.AK....\n.......\n.......\n"
                          ".......\n.....D.\nA\n"),
          1);

    // The king can slide to both top corners, and the defender can slide down
    // and capture an attacker against the bottom left corner.
    check("escape and capture",
          parse<Brandubh>("...K...\n.......\n.......\n.......\n..D....\n"
                          ".......\n.A...A.\nD\n"),
          3);

    // Not a pass or fail: how long one move takes.
    std::cout << "\nTime for find_best from the start position\n";
    for (int depth = 4; depth <= 6; depth++) {
        const auto begin = std::chrono::steady_clock::now();
        find_best(start, depth);
        const std::chrono::duration<double> time =
            std::chrono::steady_clock::now() - begin;
        std::cout << "depth " << depth << ": " << time.count() << " s\n";
    }
    return failures ? 1 : 0;
}
