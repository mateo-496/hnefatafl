#include <cassert>
#include <iostream>
#include "board.hpp"
#include "variants.hpp"

int main() {
    static_assert(Board<Brandubh>::index(3, 3) == 40);

    auto b = parse<Brandubh>(Brandubh::START);
    assert(print(b) == Brandubh::START);
    assert(parse<Brandubh>(print(b)) == b);
    std::cout << print(b);
}