#undef NDEBUG  // keep assert active even in optimised builds
#include <cassert>
#include <iostream>

#include "game.hpp"

template <class V>
Move move(int r1, int c1, int r2, int c2) {
    using B = Board<V>;
    return {std::uint8_t(B::index(r1, c1)), std::uint8_t(B::index(r2, c2))};
}

// Each side moves a piece out and back, so the position returns after 4 moves.
template <class V>
void shuffle(Game<V>& game, Move a, Move a_back, Move d, Move d_back) {
    const bool attackers_first = game.board.turn == Side::Attackers;
    game.play_move(attackers_first ? a : d);
    game.play_move(attackers_first ? d : a);
    game.play_move(attackers_first ? a_back : d_back);
    game.play_move(attackers_first ? d_back : a_back);
}

// Repeats the first position three times and returns the outcome. The side
// that does not start is the one whose move completes the repetition.
template <class V>
Result repeat(Side first, Move a, Move a_back, Move d, Move d_back) {
    Game<V> game;
    game.board.turn = first;
    assert(game.repetitions() == 1);
    shuffle(game, a, a_back, d, d_back);
    assert(game.repetitions() == 2);
    assert(game.status() == Result::Ongoing);
    shuffle(game, a, a_back, d, d_back);
    assert(game.repetitions() == 3);
    return game.status();
}

int main() {
    using Br = Brandubh;
    using Co = Copenhagen;

    // Brandubh: whoever repeats loses.
    auto brandubh = [](Side first) {
        return repeat<Br>(first, move<Br>(0, 3, 0, 2), move<Br>(0, 2, 0, 3),
                          move<Br>(2, 3, 2, 2), move<Br>(2, 2, 2, 3));
    };
    assert(brandubh(Side::Attackers) == Result::AttackersWin);
    assert(brandubh(Side::Defenders) == Result::DefendersWin);

    // Copenhagen: the defenders lose, whoever repeats.
    auto copenhagen = [](Side first) {
        return repeat<Co>(first, move<Co>(0, 3, 0, 2), move<Co>(0, 2, 0, 3),
                          move<Co>(3, 5, 3, 4), move<Co>(3, 4, 3, 5));
    };
    assert(copenhagen(Side::Attackers) == Result::AttackersWin);
    assert(copenhagen(Side::Defenders) == Result::AttackersWin);

    // The only attacker is stuck: the corner is forbidden, defenders block
    // the rest.
    Game<Br> stuck;
    stuck.board = parse<Br>(
        ".AD....\n"
        ".D.....\n"
        ".......\n"
        ".......\n"
        ".......\n"
        ".......\n"
        ".....K.\n"
        "A\n");
    assert(stuck.status() == Result::DefendersWin);

    // Illegal moves are refused and change nothing.
    Game<Br> game;
    bool refused = false;
    try {
        game.play_move(move<Br>(0, 3, 0, 0));  // an attacker into a corner
    } catch (const std::invalid_argument&) {
        refused = true;
    }
    assert(refused);
    assert(game.history.empty());

    std::cout << "All game checks passed\n";
}
