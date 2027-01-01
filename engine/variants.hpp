#pragma once

#include <stdexcept>
#include <string>
#include <string_view>

// One struct per variant: everything that differs between games goes here.
// Add rule settings (throne, king capture, ...) as you implement each rule.

// What happens when a position occurs for the third time.
enum class Repetition { MoverLoses, DefendersLose };

struct Brandubh {
    static constexpr int N = 7;
    static constexpr int KING_CAPTORS = 2;
    static constexpr bool SHIELDWALL = false;
    static constexpr bool ENCIRCLEMENT = false;
    static constexpr bool EXIT_FORT = false;
    static constexpr bool WATCH_CORNERS = false;  // in evaluate
    static constexpr Repetition REPETITION = Repetition::MoverLoses;
    static constexpr std::string_view START =
        "...A...\n"
        "...A...\n"
        "...D...\n"
        "AADKDAA\n"
        "...D...\n"
        "...A...\n"
        "...A...\n"
        "A\n";
};

struct Copenhagen {
    static constexpr int N = 11;
    static constexpr int KING_CAPTORS = 4;
    static constexpr bool SHIELDWALL = true;
    static constexpr bool ENCIRCLEMENT = true;
    static constexpr bool EXIT_FORT = true;
    static constexpr bool WATCH_CORNERS = true;  // in evaluate
    static constexpr Repetition REPETITION = Repetition::DefendersLose;
    static constexpr std::string_view START =
        "...AAAAA...\n"
        ".....A.....\n"
        "...........\n"
        "A....D....A\n"
        "A...DDD...A\n"
        "AA.DDKDD.AA\n"
        "A...DDD...A\n"
        "A....D....A\n"
        "...........\n"
        ".....A.....\n"
        "...AAAAA...\n"
        "A\n";
};

// Calls function(variant) with the variant of that name, so that a program can
// choose it when it starts:
//   with_variant(name, [&](auto variant) { using V = decltype(variant); ... });
template <class Function>
void with_variant(const std::string& name, Function function) {
    if (name == "brandubh") function(Brandubh{});
    else if (name == "copenhagen") function(Copenhagen{});
    else throw std::invalid_argument("unknown variant: " + name);
}
