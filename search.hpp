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
int count_pieces(const Board<V>& board) {
    int count = 0;
    for (int i = 0; i < board.CELLS; i++) {
        if (board.cells[i] != Cell::Empty && board.cells[i] != Cell::Wall) count++;
    }
    return count;
}

template <class V>
void order_moves(const Board<V>& board, std::vector<Move>& moves) {
    int pieces_before = count_pieces(board);
    std::stable_partition(moves.begin(), moves.end(), [&](Move move){
        return (board.is_corner(move.to) || pieces_before > count_pieces(play(board, move)));
    });
}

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
double alphabeta(const Board<V>& board, int depth, double alpha, double beta) {
    Result r = result(board);
    if (r == Result::AttackersWin) return WIN + depth;
    if (r == Result::DefendersWin) return -WIN - depth;
    if (depth == 0) return evaluate(board);

    std::vector<Move> moves = legal_moves(board);
    if (depth > 1) order_moves(board, moves);
    
    if (board.turn == Side::Attackers) {
        if (moves.empty()) return -WIN - depth;

        double best = -INFINITY;
        for (Move move : moves) {
            Board<V> next = play(board, move);
            double score = alphabeta(next, depth - 1, alpha, beta);
            best = std::max(best, score);
            alpha = std::max(alpha, score);
            if (beta <= alpha) break;
        }
        return best;
    } else {
        if (moves.empty()) return WIN + depth;

        double best = INFINITY;
        for (Move move : moves) {
            Board<V> next = play(board, move);
            double score = alphabeta(next, depth - 1, alpha, beta);
            best = std::min(best, score);
            beta = std::min(beta, score);
            if (beta <= alpha) break;
        }
        return best;
    }
}

template <class V, class Search>
Move best_move(const Board<V>& board, int depth, Search search) {
    std::vector<Move> moves = legal_moves(board);
    order_moves(board, moves);
    Move best = moves[0];
    bool attacking = board.turn == Side::Attackers;
    double best_score = attacking ? -INFINITY : INFINITY;

    for (Move move : moves) {
        double score = attacking 
                        ? search(play(board, move), depth - 1, best_score, INFINITY) 
                        : search(play(board, move), depth - 1, -INFINITY, best_score);
        if (attacking ? score > best_score : score < best_score) {
            best = move;
            best_score = score;
        }
    }
    return best;
}

template <class V>
Move best_move(const Board<V>& board, int depth) {
    return best_move(board, depth, alphabeta<V>);
}