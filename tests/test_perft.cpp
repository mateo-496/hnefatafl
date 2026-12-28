#include <cstdint>
#include <iostream>
#include <string>

#include "board.hpp"
#include "moves.hpp"
#include "play.hpp"
#include "variants.hpp"

// Number of move sequences of exactly `depth` moves from this position.
template <class V>
std::uint64_t perft(const Board<V>& board, int depth) {
    if (depth == 0) return 1;
    if (result(board) != Result::Ongoing) return 0;

    std::uint64_t total = 0;
    for (Move move : legal_moves(board))
        total += perft(play(board, move), depth - 1);
    return total;
}

// "3,0" for row 3, column 0.
template <class V>
std::string square(int i) {
    constexpr int W = Board<V>::W;
    return std::to_string(i / W - 1) + "," + std::to_string(i % W - 1);
}

// The same count, split by first move. Helps to find a bug.
template <class V>
void divide(const Board<V>& board, int depth) {
    for (Move move : legal_moves(board))
        std::cout << square<V>(move.from) << " -> " << square<V>(move.to)
                  << "  " << perft(play(board, move), depth - 1) << '\n';
}

// ./perft      compare depths 1 to 5 with the expected counts
// ./perft 3    show the depth 3 count for each first move
int main(int argc, char** argv) {
    const auto start = parse<Brandubh>(Brandubh::START);

    if (argc > 1) {
        const int depth = std::stoi(argv[1]);
        if (depth < 1) {
            std::cerr << "depth must be at least 1\n";
            return 1;
        }
        divide(start, depth);
        return 0;
    }

    const std::uint64_t expected[] = {40, 960, 39512, 1007392, 41843336};
    for (int depth = 1; depth <= 5; depth++) {
        const std::uint64_t got = perft(start, depth);
        const std::uint64_t want = expected[depth - 1];
        std::cout << (got == want ? "ok    " : "FAIL  ") << "depth " << depth
                  << ": " << got;
        if (got != want) std::cout << "  (expected " << want << ")";
        std::cout << std::endl;
        if (got != want) return 1;
    }
}
