#include <iostream>
#include <string>

#include "board.hpp"
#include "moves.hpp"
#include "variants.hpp"

int failures = 0;

void check(const std::string& name, const Board<Brandubh>& board,
           std::size_t expected) {
    const std::size_t got = legal_moves(board).size();
    const bool ok = got == expected;
    std::cout << (ok ? "ok    " : "FAIL  ") << name;
    if (!ok) {
        std::cout << "  (expected " << expected << ", got " << got << ")";
        failures++;
    }
    std::cout << '\n';
}

int main() {
    auto start = parse<Brandubh>(Brandubh::START);
    check("start, attackers", start, 40);
    start.turn = Side::Defenders;
    check("start, defenders", start, 24);

    const std::string empty = ".......\n";
    check("a soldier passes over the empty throne but cannot stop on it",
          parse<Brandubh>(empty + empty + empty + "A......\n" + empty + empty +
                          ".....K.\nA\n"),
          9);
    check("the king can stop on the throne and corners",
          parse<Brandubh>(empty + empty + empty + empty + empty + empty +
                          "...K...\nD\n"),
          12);
    return failures ? 1 : 0;
}
