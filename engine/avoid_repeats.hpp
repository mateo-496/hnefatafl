#pragma once

#include <algorithm>
#include <vector>

#include "game.hpp"
#include "search.hpp"

// Has the game already been in the position that this move leads to?
template <class V>
bool goes_back(const Game<V>& game, Move move) {
    const Board<V> next = play(game.board, move);
    return std::find(game.history.begin(), game.history.end(), next) !=
           game.history.end();
}

// The best move that does not go back to an old position, or `best` if every
// move does.
template <class V, class Eval = DefaultEval>
Move avoid_going_back(const Game<V>& game, Move best, int depth,
                      Eval eval = {}) {
    if (!goes_back(game, best)) return best;

    std::vector<Move> moves = legal_moves(game.board);
    std::erase_if(moves, [&](Move move) { return goes_back(game, move); });
    if (moves.empty()) return best;
    return find_best_among(game.board, moves, depth, eval).move;
}
