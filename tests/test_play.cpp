#undef NDEBUG  // keep assert active even in optimised builds
#include <cassert>
#include <iostream>
#include <string>
#include "board.hpp"
#include "moves.hpp"
#include "play.hpp"
#include "variants.hpp"

using B = Board<Brandubh>;

int failures = 0;

// Plays (r1, c1) -> (r2, c2) and compares the result with what we expect.
void check(const std::string& name, const std::string& before,
           int r1, int c1, int r2, int c2, const std::string& after) {
    Move move{std::uint8_t(B::index(r1, c1)), std::uint8_t(B::index(r2, c2))};
    std::string got = print(play(parse<Brandubh>(before), move));
    if (got == after) {
        std::cout << "ok    " << name << '\n';
    } else {
        std::cout << "FAIL  " << name << "\nexpected:\n" << after
                  << "got:\n" << got;
        failures++;
    }
}

int main() {
    const std::string empty = ".......\n";
    const std::string end = empty + empty + empty + ".....K.\n";

    check("simple capture",
          "...A...\n" + empty + ".AD....\n" + end + "A\n", 0, 3, 2, 3,
          empty + empty + ".A.A...\n" + end + "D\n");

    check("double capture",
          "...A...\n" + empty + ".AD.DA.\n" + end + "A\n", 0, 3, 2, 3,
          empty + empty + ".A.A.A.\n" + end + "D\n");

    check("moving between two enemies is safe",
          "...D...\n" + empty + "..A.A..\n" + end + "D\n", 0, 3, 2, 3,
          empty + empty + "..ADA..\n" + end + "A\n");

    check("own pieces are not captured",
          "...A...\n" + empty + ".AA....\n" + end + "A\n", 0, 3, 2, 3,
          empty + empty + ".AAA...\n" + end + "D\n");

    check("the king helps capture",
          "...D...\n" + empty + ".KA....\n" + empty + empty + empty + empty + "D\n",
          0, 3, 2, 3,
          empty + empty + ".K.D...\n" + empty + empty + empty + empty + "A\n");

    // Hostile squares
    check("capture against a corner",
          ".D.....\n" + empty + empty + "..A....\n" + empty + empty + ".....K.\nA\n",
          3, 2, 0, 2,
          "..A....\n" + empty + empty + empty + empty + empty + ".....K.\nD\n");

    check("capture against the empty throne",
          empty + "A......\n...D...\n" + end + "A\n", 1, 0, 1, 3,
          empty + "...A...\n" + empty + end + "D\n");

    check("king on the throne protects his soldier",
          empty + "A......\n...D...\n...K...\n" + empty + empty + empty + "A\n",
          1, 0, 1, 3,
          empty + "...A...\n...D...\n...K...\n" + empty + empty + empty + "D\n");

    check("the edge is not hostile",
          "...D...\nA......\n" + empty + end + "A\n", 1, 0, 1, 3,
          "...D...\n...A...\n" + empty + end + "D\n");

    // King capture
    check("two attackers capture the king",
          "...A...\n" + empty + ".AK....\n" + empty + empty + empty + empty + "A\n",
          0, 3, 2, 3,
          empty + empty + ".A.A...\n" + empty + empty + empty + empty + "D\n");

    check("one attacker and a corner capture the king",
          ".K.....\n" + empty + empty + "..A....\n" + empty + empty + empty + "A\n",
          3, 2, 0, 2,
          "..A....\n" + empty + empty + empty + empty + empty + empty + "D\n");

    check("three attackers are not enough on the throne",
          empty + empty + empty + "..AK..A\n...A...\n" + empty + empty + "A\n",
          3, 6, 3, 4,
          empty + empty + empty + "..AKA..\n...A...\n" + empty + empty + "D\n");

    check("four attackers capture on the throne",
          empty + empty + "...A...\n..AK..A\n...A...\n" + empty + empty + "A\n",
          3, 6, 3, 4,
          empty + empty + "...A...\n..A.A..\n...A...\n" + empty + empty + "D\n");

    check("the king can walk between two attackers",
          "...K...\n" + empty + "..A.A..\n" + empty + empty + empty + empty + "D\n",
          0, 3, 2, 3,
          empty + empty + "..AKA..\n" + empty + empty + empty + empty + "A\n");

    // Results
    const std::string blank = empty + empty + empty + empty + empty + empty;
    assert(result(parse<Brandubh>(Brandubh::START)) == Result::Ongoing);
    assert(result(parse<Brandubh>("K......\n" + blank + "A\n")) == Result::DefendersWin);
    assert(result(parse<Brandubh>("...A...\n" + blank + "D\n")) == Result::AttackersWin);

    return failures ? 1 : 0;
}
