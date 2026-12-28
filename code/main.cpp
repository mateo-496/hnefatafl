#include <cassert>
#include <iostream>
#include "board.hpp"
#include "variants.hpp"
#include "moves.hpp"

int main() {
    static_assert(Board<Brandubh>::index(3, 3) == 40);

    auto b = parse<Brandubh>(Brandubh::START);
    assert(print(b) == Brandubh::START);
    assert(parse<Brandubh>(print(b)) == b);
    std::cout << print(b);
    std::cout << legal_moves(b).size() << '\n';
    auto k = parse<Brandubh>(
        ".......\n"
        ".......\n"
        ".......\n"
        ".......\n"
        ".......\n"
        ".......\n"
        "...K...\n"
        "D\n");
    assert(legal_moves(k).size() == 12);
}