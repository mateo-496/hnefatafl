#pragma once

#include <cmath>
#include <algorithm>

#include "board.hpp"
#include "play.hpp"
#include "search.hpp"


template <class V>
double evaluate(const Board<V>& board, double piece_weight = 10, double king_weight = 2) {
    static constexpr int N = V::N;
    int attackers = 0, defenders = 0;
    float distance = 0;

    for (int i = 0; i < board.CELLS; i++) {
        int row = i / board.W - 1;
        int col = i % board.W - 1;
        if (board.cells[i] == Cell::Defender) defenders++;
        if (board.cells[i] == Cell::Attacker) attackers++;
        if (board.cells[i] == Cell::King) {
            int dr = std::min(row, N - 1 - row);
            int dc = std::min(col, N - 1 - col);
            distance = std::hypot(dr, dc);
        }
    }
    return piece_weight * (attackers - 2 * defenders) + king_weight * distance;
}