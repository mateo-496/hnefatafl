#pragma once
#include <cstdint>
#include <vector>
#include "board.hpp"

struct Move {
    std::uint8_t from, to;
};

template <class V>
std::vector<Move> legal_moves(const Board<V>& board) {
    std::vector<Move> moves;
    moves.reserve(64);  // one request for memory instead of several

    for (int from = 0; from < Board<V>::CELLS; from++) {
        if (!belongs_to(board.cells[from], board.turn)) continue;
        for (const int& dir : Board<V>::DIRS) {
            int k = 1;
            while (board.cells[from + k * dir] == Cell::Empty) { 
                int to = from + k * dir;
                bool special = board.is_corner(to) || board.is_throne(to);
                bool is_king = board.cells[from] == Cell::King;
                if (!special || is_king) {                
                    moves.push_back({
                        std::uint8_t(from),
                        std::uint8_t(from + k * dir)
                    });
                }
                k++;
            }
        }
    }
    return moves;
}