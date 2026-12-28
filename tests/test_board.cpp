#undef NDEBUG  // keep assert active even in optimised builds
#include <algorithm>
#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>

#include "board.hpp"
#include "variants.hpp"

template <class V>
void check(int attackers, int defenders) {
    const auto board = parse<V>(V::START);
    auto count = [&](Cell cell) {
        return std::count(board.cells.begin(), board.cells.end(), cell);
    };

    assert(print(board) == V::START);
    assert(parse<V>(print(board)) == board);
    assert(count(Cell::Attacker) == attackers);
    assert(count(Cell::Defender) == defenders);
    assert(count(Cell::King) == 1);
    assert(count(Cell::Wall) == board.CELLS - V::N * V::N);
    assert(board.cells[board.index(V::N / 2, V::N / 2)] == Cell::King);
    assert(board.turn == Side::Attackers);

    // The side to move must survive the round trip too.
    auto other = board;
    other.turn = Side::Defenders;
    assert(parse<V>(print(other)) == other);
    assert(!(other == board));
}

void check_refused(const std::string& text) {
    bool refused = false;
    try {
        parse<Brandubh>(text);
    } catch (const std::invalid_argument&) {
        refused = true;
    }
    assert(refused);
}

int main() {
    using B = Board<Brandubh>;
    static_assert(B::index(0, 0) == 10);
    static_assert(B::index(0, 1) == 11);
    static_assert(B::index(1, 0) == 19);
    static_assert(B::index(3, 3) == 40);
    static_assert(B::index(6, 6) == 70);

    static_assert(B::is_throne(40));
    static_assert(!B::is_throne(41));
    static_assert(B::is_corner(B::index(0, 0)));
    static_assert(B::is_corner(B::index(0, 6)));
    static_assert(B::is_corner(B::index(6, 0)));
    static_assert(B::is_corner(B::index(6, 6)));
    static_assert(!B::is_corner(B::index(0, 3)));

    check<Brandubh>(8, 4);
    check<Copenhagen>(24, 12);

    // Broken texts must be refused.
    const std::string good(Brandubh::START);
    check_refused("");
    check_refused(good.substr(0, good.size() - 2));  // no side to move
    std::string bad = good;
    bad[0] = '?';
    check_refused(bad);
    bad = good;
    bad[good.size() - 2] = 'X';
    check_refused(bad);

    // Hostile squares: corners and throne, only when empty.
    auto board = parse<Brandubh>(Brandubh::START);
    assert(board.is_hostile(B::index(0, 0)));
    assert(!board.is_hostile(B::index(3, 3)));  // the king is on it
    assert(!board.is_hostile(B::index(0, 1)));
    board.cells[B::index(3, 3)] = Cell::Empty;
    assert(board.is_hostile(B::index(3, 3)));

    std::cout << "All board checks passed\n";
}
