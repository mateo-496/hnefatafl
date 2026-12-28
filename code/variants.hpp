#pragma once

#include <string_view>

// One struct per variant: everything that differs between games goes here.
// Add rule settings (throne, king capture, ...) as you implement each rule.

// What happens when a position occurs for the third time.
enum class Repetition { MoverLoses, DefendersLose };

struct Brandubh {
    static constexpr int N = 7;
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