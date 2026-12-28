#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "board.hpp"
#include "play.hpp"
#include "evaluate.hpp"
#include "moves.hpp"

constexpr double WIN = 10000;

template <class V>
double minimax(const Board<V>& board, int depth) {
    Result r = result(board);
    if (r == Result::AttackersWin) return WIN + depth;
    if (r == Result::DefendersWin) return -WIN - depth;
    if (depth == 0) return evaluate(board);

    std::vector<Move> moves = legal_moves(board);

    if (board.turn == Side::Attackers) {
        if (moves.empty()) return -WIN - depth;

        double best = -INFINITY;
        for (Move move : moves) {
            Board<V> next = play(board, move);
            double score = minimax(next, depth - 1);
            best = std::max(best, score);
        }
        return best;
    } else {
        if (moves.empty()) return WIN + depth;

        double best = INFINITY;
        for (Move move : moves) {
            Board<V> next = play(board, move);
            double score = minimax(next, depth - 1);
            best = std::min(best, score);
        }
        return best;
    }
}

template <class V>
Move best_move(const Board<V>& board, int depth) {
    std::vector<Move> moves = legal_moves(board);
    Move best = moves[0];
    bool attacking = board.turn == Side::Attackers;
    double best_score = attacking ? -INFINITY : INFINITY;

    for (Move move : moves) {
        double score = minimax(play(board, move), depth - 1);
        if (attacking ? score > best_score : score < best_score) {
            best = move;
            best_score = score;
        }
    }
    return best;
}