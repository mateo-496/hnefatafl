#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include <vector>

#include "board.hpp"
#include "moves.hpp"

// Remembers the positions already searched, because different orders of moves
// often lead to the same one. This is called a transposition table.

// What a stored score means. alphabeta stops early, so it often only knows
// that the real score is at least, or at most, some value.
enum class Bound : std::uint8_t { Exact, AtLeast, AtMost };

struct Entry {
    std::uint64_t key = 0;
    double score = 0;
    std::uint32_t search = 0;  // the search that wrote it, 0 if none
    Move best{0, 0};
    std::uint8_t depth = 0;
    Bound bound = Bound::Exact;
};

// A number that identifies a position. Every (piece, square) has a random
// number, and a position combines those of its pieces with xor.
template <class V>
std::uint64_t position_key(const Board<V>& board) {
    using Keys = std::array<std::array<std::uint64_t, 3>, Board<V>::CELLS>;
    static const Keys keys = [] {
        Keys all;
        std::mt19937_64 rng(2026);
        for (auto& square : all)
            for (auto& key : square) key = rng();
        return all;
    }();

    std::uint64_t key = board.turn == Side::Attackers ? 0x9e3779b97f4a7c15 : 0;
    for (int i = 0; i < board.CELLS; i++) {
        const Cell cell = board.cells[i];
        if (cell != Cell::Empty && cell != Cell::Wall)
            key ^= keys[i][static_cast<int>(cell) - 1];
    }
    return key;
}

class Table {
public:
    // Forgets everything. The positions don't have to be erased: entries from
    // an older search are ignored.
    void new_search() {
        search++;
        std::fill(history.begin(), history.end(), 0);
    }

    // Moves that were too good for the opponent to allow are often good in
    // similar positions too, so alphabeta tries them early.
    void was_good(Side side, Move move, int depth) {
        history[place(side, move)] += depth * depth;
    }
    int how_good(Side side, Move move) const {
        return history[place(side, move)];
    }

    // The entry of this position, or nullptr.
    const Entry* find(std::uint64_t key) const {
        const Entry& entry = entries[key % SIZE];
        return entry.search == search && entry.key == key ? &entry : nullptr;
    }

    void store(std::uint64_t key, int depth, double score, Bound bound, Move best) {
        entries[key % SIZE] = {key, score, search, best,
                               static_cast<std::uint8_t>(depth), bound};
    }

private:
    static constexpr std::size_t SIZE = 1 << 16;
    std::vector<Entry> entries = std::vector<Entry>(SIZE);
    std::uint32_t search = 0;
    // Vectors keep this large memory out of the stack, which is small.
    std::vector<int> history = std::vector<int>(2 * 256 * 256);

    static std::size_t place(Side side, Move move) {
        return (static_cast<std::size_t>(side) * 256 + move.from) * 256 + move.to;
    }
};

// Each thread has its own table, so that they never have to wait.
inline Table& thread_table() {
    thread_local Table table;
    return table;
}
