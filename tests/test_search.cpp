#include <cmath>
#include <iostream>
#include <string>

#include "board.hpp"
#include "moves.hpp"
#include "play.hpp"
#include "search.hpp"
#include "variants.hpp"

int failures = 0;

void report(const std::string& name, bool ok, const std::string& details = "") {
    std::cout << (ok ? "ok    " : "FAIL  ") << name;
    if (!ok && !details.empty()) std::cout << "  (" << details << ")";
    std::cout << '\n';
    if (!ok) failures++;
}

void check_score(const std::string& name, const Board<Brandubh>& board,
                 int depth, double expected) {
    const double got = minimax(board, depth);
    report(name, std::abs(got - expected) < 0.001,
           "expected " + std::to_string(expected) + ", got " +
               std::to_string(got));
}

void check_same_score(const std::string& name, const Board<Brandubh>& board,
                      int depth) {
    const double expected = minimax(board, depth);
    const double got = alphabeta(board, depth, -INFINITY, INFINITY);
    report(name, got == expected,
           "minimax " + std::to_string(expected) + ", alphabeta " +
               std::to_string(got));
}

void check_move_is_best(const std::string& name, const Board<Brandubh>& board,
                        int depth) {
    const double expected = minimax(board, depth);
    const SearchResult best = find_best(board, depth);
    const double got = minimax(play(board, best.move), depth - 1);
    report(name, got == expected && best.score == expected,
           "the best score is " + std::to_string(expected) +
               ", the chosen move gives " + std::to_string(got) +
               ", find_best says " + std::to_string(best.score));
}

// find_best must reach a position with this result straight away.
void check_wins_now(const std::string& name, const Board<Brandubh>& board,
                    int depth, Result expected) {
    const Board<Brandubh> after = play(board, find_best(board, depth).move);
    report(name, result(after) == expected, "it played:\n" + print(after));
}

int main() {
    const auto start = parse<Brandubh>(Brandubh::START);

    // The king can slide to a corner.
    const auto escape = parse<Brandubh>(
        "...K...\n"
        ".......\n"
        ".......\n"
        ".......\n"
        ".......\n"
        ".......\n"
        "A.....A\n"
        "D\n");

    // The top attacker can drop next to the king and capture him.
    const auto capture = parse<Brandubh>(
        "...A...\n"
        ".......\n"
        ".AK....\n"
        ".......\n"
        ".......\n"
        ".......\n"
        ".....D.\n"
        "A\n");

    // Attackers to move. The king threatens to slide left into a corner, and
    // only a piece landing on the top row next to him or further left helps.
    const auto block = parse<Brandubh>(
        "...K..A\n"
        ".......\n"
        ".......\n"
        ".......\n"
        ".......\n"
        ".A.....\n"
        ".......\n"
        "A\n");

    std::cout << "minimax\n";
    check_score("start, depth 1", start, 1, 8.48528);
    check_score("start, depth 2", start, 2, 8.48528);
    check_score("start, depth 3", start, 3, 8.48528);
    check_score("start, depth 4", start, 4, 7.21110);
    check_score("king escapes, depth 1", escape, 1, -10000);
    check_score("king escapes, depth 2", escape, 2, -10001);
    check_score("king captured, depth 1", capture, 1, 10000);
    check_score("king captured, depth 2", capture, 2, 10001);

    // Pruning must never change the score.
    std::cout << "alphabeta\n";
    for (int depth = 1; depth <= 4; depth++) {
        const std::string suffix = ", depth " + std::to_string(depth);
        check_same_score("start" + suffix, start, depth);
        check_same_score("king escapes" + suffix, escape, depth);
        check_same_score("king captured" + suffix, capture, depth);
        check_same_score("king threatens to escape" + suffix, block, depth);
    }

    // The chosen move must be worth as much as the position itself. Two moves
    // can be equally good, so this compares scores and not moves.
    std::cout << "find_best\n";
    for (int depth = 1; depth <= 4; depth++) {
        const std::string suffix = ", depth " + std::to_string(depth);
        check_move_is_best("start" + suffix, start, depth);
        check_move_is_best("king threatens to escape" + suffix, block, depth);
        auto defenders = start;
        defenders.turn = Side::Defenders;
        check_move_is_best("start, defenders" + suffix, defenders, depth);
    }
    for (int depth = 1; depth <= 3; depth++) {
        const std::string suffix = ", depth " + std::to_string(depth);
        check_wins_now("defenders escape" + suffix, escape, depth,
                       Result::DefendersWin);
        check_wins_now("attackers capture" + suffix, capture, depth,
                       Result::AttackersWin);
    }

    // After the attackers' move, the king must not be able to win at once.
    const auto blocked = play(block, find_best(block, 2).move);
    report("attackers stop an escape, depth 2", minimax(blocked, 1) > -WIN,
           "it played:\n" + print(blocked));

    std::cout << (failures ? "\nSome tests failed\n" : "\nAll passed\n");
    return failures ? 1 : 0;
}
