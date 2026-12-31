#include <cstdint>
#include <iostream>
#include <string>
#include "board.hpp"
#include "moves.hpp"
#include "play.hpp"
#include "variants.hpp"

using B = Board<Copenhagen>;

int failures = 0;

Move make_move(int r1, int c1, int r2, int c2) {
    return Move{std::uint8_t(B::index(r1, c1)), std::uint8_t(B::index(r2, c2))};
}

// Plays the move, then checks that play and captures agree on the king.
void check_king(const std::string& name, const std::string& before,
                int r1, int c1, int r2, int c2, bool taken) {
    const auto board = parse<Copenhagen>(before);
    const Move move = make_move(r1, c1, r2, c2);
    const bool ok = (result(play(board, move)) == Result::AttackersWin) == taken
                    && captures(board, move) == taken;
    std::cout << (ok ? "ok    " : "FAIL  ") << name << '\n';
    if (!ok) failures++;
}

// Plays the move and compares the whole board. `taken`: should captures say yes?
void check_board(const std::string& name, const std::string& before,
                 int r1, int c1, int r2, int c2,
                 const std::string& after, bool taken) {
    const auto board = parse<Copenhagen>(before);
    const Move move = make_move(r1, c1, r2, c2);
    const std::string got = print(play(board, move));
    const bool same_board = got == after;
    const bool same_answer = captures(board, move) == taken;
    std::cout << (same_board && same_answer ? "ok    " : "FAIL  ") << name << '\n';
    if (!same_board)
        std::cout << "expected:\n" << after << "got:\n" << got;
    if (!same_answer)
        std::cout << "captures should say " << (taken ? "yes" : "no") << '\n';
    if (!same_board || !same_answer) failures++;
}

// Who has won in this position?
void check_result(const std::string& name, const std::string& position, Result expected) {
    const bool ok = result(parse<Copenhagen>(position)) == expected;
    std::cout << (ok ? "ok    " : "FAIL  ") << name << '\n';
    if (!ok) failures++;
}

int main() {
    const std::string e = "...........\n";   // one empty row
    const std::string e3 = e + e + e;
    const std::string e6 = e3 + e3;

    // King capture
    check_king("four attackers capture the king",
               e + e + "...A.......\n..AK..A....\n...A.......\n" + e6 + "A\n",
               3, 6, 3, 4, true);
    check_king("three attackers are not enough",
               e + e + "...A.......\n...K..A....\n...A.......\n" + e6 + "A\n",
               3, 6, 3, 4, false);
    check_king("three attackers and the throne",
               e3 + ".....A.....\n....AK..A..\n" + e6 + "A\n",
               4, 8, 4, 6, true);
    check_king("three attackers on the edge",
               "...AK..A...\n....A......\n" + e6 + e3 + "A\n",
               0, 7, 0, 5, false);

    // Shieldwall. `rest`: rows 3 to 10, with the king far from the action.
    const std::string rest = e6 + e + ".....K.....\n";

    check_board("shieldwall",
                "..ADDD.....\n...AAA.....\n......A....\n" + rest + "A\n",
                2, 6, 0, 6,
                "..A...A....\n...AAA.....\n" + e + rest + "D\n", true);
    check_board("shieldwall against a corner",
                ".DD........\n.AA........\n...A.......\n" + rest + "A\n",
                2, 3, 0, 3,
                "...A.......\n.AA........\n" + e + rest + "D\n", true);
    check_board("the king in the row stays",
                "..ADKD.....\n...AAA.....\n......A....\n" + e6 + e + e + "A\n",
                2, 6, 0, 6,
                "..A.K.A....\n...AAA.....\n" + e + e6 + e + e + "D\n", true);
    check_board("a missing front saves the row",
                "..ADDD.....\n...A.A.....\n......A....\n" + rest + "A\n",
                2, 6, 0, 6,
                "..ADDDA....\n...A.A.....\n" + e + rest + "D\n", false);
    check_board("an open end saves the row",
                "...DDD.....\n...AAA.....\n......A....\n" + rest + "A\n",
                2, 6, 0, 6,
                "...DDDA....\n...AAA.....\n" + e + rest + "D\n", false);
    check_board("closing a front captures too",
                "..ADDDA....\n...A.A.....\n....A......\n" + rest + "A\n",
                2, 4, 1, 4,
                "..A...A....\n...AAA.....\n" + e + rest + "D\n", true);
    check_board("closing the front of the king",
                "..ADKDA....\n...A.A.....\n....A......\n" + e6 + e + e + "A\n",
                2, 4, 1, 4,
                "..A.K.A....\n...AAA.....\n" + e + e6 + e + e + "D\n", true);
    check_board("closing a front with an open end",
                "..ADDD.....\n...A.A.....\n....A......\n" + rest + "A\n",
                2, 4, 1, 4,
                "..ADDD.....\n...AAA.....\n" + e + rest + "D\n", false);
    check_board("closing a front by opening another",
                "..ADDDA....\n...AA......\n" + e + rest + "A\n",
                1, 4, 1, 5,
                "..ADDDA....\n...A.A.....\n" + e + rest + "D\n", false);
    check_board("one soldier alone is not a row",
                "...ADA.....\n" + e + "....A......\n" + rest + "A\n",
                2, 4, 1, 4,
                "...ADA.....\n....A......\n" + e + rest + "D\n", false);
    check_board("defenders can do it too, on the side edge",
                e + e + "D..........\nAD.........\nAD.........\n..D........\n"
                      + e3 + e + ".....K.....\nD\n",
                5, 2, 5, 0,
                e + e + "D..........\n.D.........\n.D.........\nD..........\n"
                      + e3 + e + ".....K.....\nA\n", true);

    // Encirclement, after an attacker's move
    check_result("a closed ring",
                 "...........\n"
                 ".....A.....\n"
                 "....A.A....\n"
                 "...A.D.A...\n"
                 "..A..D..A..\n"
                 ".A..DKD..A.\n"
                 "..A..D..A..\n"
                 "...A...A...\n"
                 "....A.A....\n"
                 ".....A.....\n"
                 "...........\n"
                 "D\n", Result::AttackersWin);
    check_result("a hole in the ring",
                 "...........\n"
                 "...........\n"
                 "....A.A....\n"
                 "...A.D.A...\n"
                 "..A..D..A..\n"
                 ".A..DKD..A.\n"
                 "..A..D..A..\n"
                 "...A...A...\n"
                 "....A.A....\n"
                 ".....A.....\n"
                 "...........\n"
                 "D\n", Result::Ongoing);
    check_result("a defender outside the ring",
                 "...........\n"
                 "..D..A.....\n"
                 "....A.A....\n"
                 "...A.D.A...\n"
                 "..A..D..A..\n"
                 ".A..DKD..A.\n"
                 "..A..D..A..\n"
                 "...A...A...\n"
                 "....A.A....\n"
                 ".....A.....\n"
                 "...........\n"
                 "D\n", Result::Ongoing);
    check_result("a defender on the edge",
                 "....D......\n"
                 ".....A.....\n"
                 "....A.A....\n"
                 "...A.D.A...\n"
                 "..A..D..A..\n"
                 ".A..DKD..A.\n"
                 "..A..D..A..\n"
                 "...A...A...\n"
                 "....A.A....\n"
                 ".....A.....\n"
                 "...........\n"
                 "D\n", Result::Ongoing);
    check_result("an attacker inside the ring changes nothing",
                 "...........\n"
                 ".....A.....\n"
                 "....A.A....\n"
                 "...A.D.A...\n"
                 "..A..D..A..\n"
                 ".A..DKD..A.\n"
                 "..A..D..A..\n"
                 "...A.A.A...\n"
                 "....A.A....\n"
                 ".....A.....\n"
                 "...........\n"
                 "D\n", Result::AttackersWin);

    // Exit fort, after a defender's move
    check_result("an unbreakable fort",
                 "A.........A\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "..ADDA.....\n"
                 ".ADK.DA....\n"
                 "A\n", Result::DefendersWin);
    check_result("the top of the fort can be captured",
                 "A.........A\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "....D......\n"
                 "...D.D.....\n"
                 "...DKD.....\n"
                 "A\n", Result::Ongoing);
    check_result("a hole in the fort",
                 "A.........A\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...D.......\n"
                 "..DK.D.....\n"
                 "A\n", Result::Ongoing);
    check_result("the king has no room",
                 "A.........A\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...D.......\n"
                 "..DKD......\n"
                 "A\n", Result::Ongoing);
    check_result("an attacker inside the fort",
                 "A.........A\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...DDD.....\n"
                 "..DKA.D....\n"
                 "A\n", Result::Ongoing);
    check_result("the king is not on the edge",
                 "A.........A\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...DDD.....\n"
                 "..D.K.D....\n"
                 "...DDD.....\n"
                 "...........\n"
                 "A\n", Result::Ongoing);
    check_result("the king is part of the wall",
                 "A.........A\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...AD......\n"
                 "..DK.D.....\n"
                 "A\n", Result::Ongoing);
    check_result("two defenders in a row on the edge still hold",
                 "A.........A\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...DD......\n"
                 ".DDK.D.....\n"
                 "A\n", Result::DefendersWin);
    check_result("fort on the side edge",
                 "A..........\n"
                 "...........\n"
                 "D..........\n"
                 "KD.........\n"
                 ".D.........\n"
                 "D..........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "...........\n"
                 "A..........\n"
                 "A\n", Result::DefendersWin);

    if (failures == 0) std::cout << "\nAll passed\n";
    else std::cout << '\n' << failures << " failed\n";
    return failures > 0;
}
