#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "board.hpp"
#include "evaluate.hpp"
#include "moves.hpp"
#include "play.hpp"

// Scores are always from the attackers' point of view: they want the highest,
// the defenders want the lowest. A quicker win scores more, because `depth`
// counts down.
constexpr double WIN = 10000;

// The evaluation used unless you pass another one. An evaluation is anything
// that can be called with a board and returns a score.
struct DefaultEval {
    template <class V>
    double operator()(const Board<V>& board) const {
        return evaluate(board);
    }
};

struct SearchResult {
    Move move;
    double score;
};

template <class V>
int count_pieces(const Board<V>& board) {
    int count = 0;
    for (Cell cell : board.cells)
        if (cell != Cell::Empty && cell != Cell::Wall) count++;
    return count;
}

// Puts captures and king moves to a corner first, so that alphabeta finds a
// good score early and can skip more.
template <class V>
void order_moves(const Board<V>& board, std::vector<Move>& moves) {
    const int pieces_before = count_pieces(board);
    std::stable_partition(moves.begin(), moves.end(), [&](Move move) {
        return board.is_corner(move.to) ||
               count_pieces(play(board, move)) < pieces_before;
    });
}

// Slow but simple. Kept to check alphabeta, which must give the same scores.
template <class V>
double minimax(const Board<V>& board, int depth) {
    const Result r = result(board);
    if (r == Result::AttackersWin) return WIN + depth;
    if (r == Result::DefendersWin) return -WIN - depth;
    if (depth == 0) return evaluate(board);

    const std::vector<Move> moves = legal_moves(board);

    if (board.turn == Side::Attackers) {
        if (moves.empty()) return -WIN - depth;

        double best = -INFINITY;
        for (Move move : moves)
            best = std::max(best, minimax(play(board, move), depth - 1));
        return best;
    } else {
        if (moves.empty()) return WIN + depth;

        double best = INFINITY;
        for (Move move : moves)
            best = std::min(best, minimax(play(board, move), depth - 1));
        return best;
    }
}

// alpha: the score the attackers are already sure of.
// beta:  the score the defenders are already sure of.
template <class V, class Eval = DefaultEval>
double alphabeta(const Board<V>& board, int depth, double alpha, double beta,
                 Eval eval = {}) {
    const Result r = result(board);
    if (r == Result::AttackersWin) return WIN + depth;
    if (r == Result::DefendersWin) return -WIN - depth;
    if (depth == 0) return eval(board);

    std::vector<Move> moves = legal_moves(board);
    if (depth > 1) order_moves(board, moves);

    if (board.turn == Side::Attackers) {
        if (moves.empty()) return -WIN - depth;

        double best = -INFINITY;
        for (Move move : moves) {
            const double score =
                alphabeta(play(board, move), depth - 1, alpha, beta, eval);
            best = std::max(best, score);
            alpha = std::max(alpha, score);
            if (beta <= alpha) break;
        }
        return best;
    } else {
        if (moves.empty()) return WIN + depth;

        double best = INFINITY;
        for (Move move : moves) {
            const double score =
                alphabeta(play(board, move), depth - 1, alpha, beta, eval);
            best = std::min(best, score);
            beta = std::min(beta, score);
            if (beta <= alpha) break;
        }
        return best;
    }
}

// The best of the given moves and its score, looking `depth` moves ahead.
// `moves` must not be empty.
template <class V, class Eval = DefaultEval>
SearchResult find_best_among(const Board<V>& board, std::vector<Move> moves,
                             int depth, Eval eval = {}) {
    order_moves(board, moves);

    const bool attacking = board.turn == Side::Attackers;
    SearchResult best{moves[0], attacking ? -INFINITY : INFINITY};

    for (Move move : moves) {
        const Board<V> next = play(board, move);
        const double score =
            attacking
                ? alphabeta(next, depth - 1, best.score, INFINITY, eval)
                : alphabeta(next, depth - 1, -INFINITY, best.score, eval);
        if (attacking ? score > best.score : score < best.score)
            best = {move, score};
    }
    return best;
}

// The same, among all the legal moves.
template <class V, class Eval = DefaultEval>
SearchResult find_best(const Board<V>& board, int depth, Eval eval = {}) {
    return find_best_among(board, legal_moves(board), depth, eval);
}
