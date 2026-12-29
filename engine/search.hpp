#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "board.hpp"
#include "evaluate.hpp"
#include "moves.hpp"
#include "play.hpp"
#include "table.hpp"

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

// Puts captures and king moves to a corner first, so that alphabeta finds a
// good score early and can skip more. With a table, the other moves are sorted
// by how often they were good elsewhere in this search.
template <class V>
void order_moves(const Board<V>& board, std::vector<Move>& moves,
                 const Table* table = nullptr) {
    const auto quiet =
        std::stable_partition(moves.begin(), moves.end(), [&](Move move) {
            return board.is_corner(move.to) || captures(board, move);
        });
    if (table)
        std::stable_sort(quiet, moves.end(), [&](Move a, Move b) {
            return table->how_good(board.turn, a) > table->how_good(board.turn, b);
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
// With a table, positions reached a second time are not searched again.
template <class V, class Eval = DefaultEval>
double alphabeta(const Board<V>& board, int depth, double alpha, double beta,
                 Eval eval = {}, Table* table = nullptr) {
    const Result r = result(board);
    if (r == Result::AttackersWin) return WIN + depth;
    if (r == Result::DefendersWin) return -WIN - depth;
    if (depth == 0) return eval(board);

    // The last level is so cheap that looking it up would cost more.
    const bool use_table = table != nullptr && depth > 1;
    std::uint64_t key = 0;
    const Entry* known = nullptr;
    if (use_table) {
        key = position_key(board);
        known = table->find(key);
        // Only the same depth, so that the table never changes a score.
        if (known && known->depth == depth) {
            if (known->bound == Bound::Exact) return known->score;
            if (known->bound == Bound::AtLeast && known->score >= beta)
                return known->score;
            if (known->bound == Bound::AtMost && known->score <= alpha)
                return known->score;
        }
    }

    std::vector<Move> moves = legal_moves(board);
    const bool attacking = board.turn == Side::Attackers;
    if (moves.empty()) return attacking ? -WIN - depth : WIN + depth;

    if (depth > 1) order_moves(board, moves, table);
    if (known) {
        // The best move of another search of this position is a good first try.
        const Move first = known->best;
        const auto it = std::find_if(moves.begin(), moves.end(), [&](Move m) {
            return m.from == first.from && m.to == first.to;
        });
        if (it != moves.end()) std::rotate(moves.begin(), it, it + 1);
    }

    const double first_alpha = alpha, first_beta = beta;
    SearchResult best{moves[0], attacking ? -INFINITY : INFINITY};
    for (Move move : moves) {
        const double score = alphabeta(play(board, move), depth - 1, alpha,
                                       beta, eval, table);
        if (attacking ? score > best.score : score < best.score)
            best = {move, score};
        if (attacking) alpha = std::max(alpha, score);
        else beta = std::min(beta, score);
        if (beta <= alpha) {
            if (use_table) table->was_good(board.turn, move, depth);
            break;
        }
    }

    if (use_table) {
        const Bound bound = best.score >= first_beta    ? Bound::AtLeast
                            : best.score <= first_alpha ? Bound::AtMost
                                                        : Bound::Exact;
        table->store(key, depth, best.score, bound, best.move);
    }
    return best.score;
}

// The best of the given moves and its score, looking `depth` moves ahead.
// `moves` must not be empty.
template <class V, class Eval = DefaultEval>
SearchResult find_best_among(const Board<V>& board, std::vector<Move> moves,
                             int depth, Eval eval = {}) {
    // The table starts empty: scores from another evaluation would be wrong.
    Table& table = thread_table();
    table.new_search();

    order_moves(board, moves);

    // Search 1 move ahead, then 2, then 3... The short searches cost little,
    // and they tell the next one which moves to try first.
    const bool attacking = board.turn == Side::Attackers;
    SearchResult best{moves[0], 0};
    for (int d = 1; d <= depth; d++) {
        best = {moves[0], attacking ? -INFINITY : INFINITY};
        for (Move move : moves) {
            const Board<V> next = play(board, move);
            const double score =
                attacking
                    ? alphabeta(next, d - 1, best.score, INFINITY, eval, &table)
                    : alphabeta(next, d - 1, -INFINITY, best.score, eval, &table);
            if (attacking ? score > best.score : score < best.score)
                best = {move, score};
        }
        const auto it = std::find_if(moves.begin(), moves.end(), [&](Move m) {
            return m.from == best.move.from && m.to == best.move.to;
        });
        std::rotate(moves.begin(), it, it + 1);
    }
    return best;
}

// The same, among all the legal moves.
template <class V, class Eval = DefaultEval>
SearchResult find_best(const Board<V>& board, int depth, Eval eval = {}) {
    return find_best_among(board, legal_moves(board), depth, eval);
}
