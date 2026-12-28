#pragma once

#include <cmath>
#include <algorithm>

#include "board.hpp"
#include "play.hpp"


template <class V>
double evaluate(
    const Board<V>& board, 
    double piece_weight = 10, 
    double distance_weight = 2,
    double mobility_weight = 1,
    double capture_weight = 1,
    double near_weight = 0.5
) {
    static constexpr int N = V::N;
    int attackers = 0;
    int defenders = 0;
    int available_squares = 0;
    int capture_attackers = 0;
    int near_attackers = 0;
    double distance = 0;

    for (int i = 0; i < board.CELLS; i++) {
        int row = i / board.W - 1;
        int col = i % board.W - 1;
        if (board.cells[i] == Cell::Defender) defenders++;
        if (board.cells[i] == Cell::Attacker) attackers++;
        if (board.cells[i] == Cell::King) {
            int dr = std::min(row, N - 1 - row);
            int dc = std::min(col, N - 1 - col);
            distance = std::hypot(dr, dc);
            for (int dir : board.DIRS) {
                if (board.cells[i + dir] == Cell::Attacker) capture_attackers++;
                for (int to = i + dir; board.cells[to] == Cell::Empty; to += dir) {
                    available_squares++;
                }
            }
            for (int diag : board.DIAGONALS) {
                if (board.cells[i + diag] == Cell::Attacker) near_attackers++;
            }
        }
    }
    return piece_weight * (attackers - 2 * defenders) 
            + distance_weight * distance
            - mobility_weight* available_squares
            + capture_weight * capture_attackers
            + near_weight * near_attackers;
}