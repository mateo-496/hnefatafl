#pragma once

#include <algorithm>
#include <array>
#include <cmath>

#include "board.hpp"
#include "play.hpp"

// How many moves the king needs to reach a corner if nobody else moves:
// 1, 2 or 3, and 4 if he needs more or can't.
template <class V>
int moves_to_corner(const Board<V>& board, int king) {
    std::array<bool, Board<V>::CELLS> seen{};
    std::array<int, Board<V>::CELLS> squares;  // in the order he reaches them
    int first = 0, last = 0;
    squares[last++] = king;
    seen[king] = true;

    for (int moves = 1; moves <= 3; moves++) {
        const int end = last;  // the squares he reaches in fewer moves
        for (; first < end; first++) {
            for (int dir : board.DIRS) {
                for (int to = squares[first] + dir; board.cells[to] == Cell::Empty; to += dir) {
                    if (board.is_corner(to)) return moves;
                    if (seen[to]) continue;
                    seen[to] = true;
                    squares[last++] = to;
                }
            }
        }
    }
    return 4;
}

// Attackers on the three squares that close each corner diagonally.
template <class V>
int corner_guards(const Board<V>& board) {
    constexpr int LAST = V::N - 1;
    int guards = 0;
    for (int r = 0; r <= 2; r++) {
        const int c = 2 - r;
        for (int square : {board.index(r, c), board.index(r, LAST - c),
                           board.index(LAST - r, c), board.index(LAST - r, LAST - c)})
            if (board.cells[square] == Cell::Attacker) guards++;
    }
    return guards;
}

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
    int king = -1;

    for (int i = 0; i < board.CELLS; i++) {
        int row = i / board.W - 1;
        int col = i % board.W - 1;
        if (board.cells[i] == Cell::Defender) defenders++;
        if (board.cells[i] == Cell::Attacker) attackers++;
        if (board.cells[i] == Cell::King) {
            king = i;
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
    // On a large board the king needs several moves to escape, and the search
    // doesn't see that far.
    double corners = 0;
    if constexpr (V::WATCH_CORNERS) {
        constexpr double DANGER[] = {0, 100, 40, 10, 0};  // by number of moves
        corners = 10 * corner_guards(board);
        if (king != -1) corners -= DANGER[moves_to_corner(board, king)];
    }
    return corners + piece_weight * (attackers - 2 * defenders) 
            + distance_weight * distance
            - mobility_weight* available_squares
            + capture_weight * capture_attackers
            + near_weight * near_attackers;
}
