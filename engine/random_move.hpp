#pragma once

#include <random>
#include <vector>

#include "board.hpp"
#include "moves.hpp"

template <class V>
Move random_move(const Board<V>& board, std::mt19937& rng) {
    const std::vector<Move> moves = legal_moves(board);
    std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
    return moves[pick(rng)];
}
