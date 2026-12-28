#pragma once

#include <algorithm>
#include <stdexcept>
#include <vector>

#include "board.hpp"
#include "moves.hpp"
#include "play.hpp"
#include "variants.hpp"

inline Result loss_for(Side side) {
    return side == Side::Attackers ? Result::DefendersWin : Result::AttackersWin;
}

// A board plus its past, which is needed for the repetition rule.
template <class V>
struct Game {
    Board<V> board = parse<V>(V::START);
    std::vector<Board<V>> history;  // every position before this one

    void play_move(Move move) {
        const auto moves = legal_moves(board);
        const bool legal = std::any_of(moves.begin(), moves.end(), [&](Move m) {
            return m.from == move.from && m.to == move.to;
        });
        if (!legal) throw std::invalid_argument("illegal move");

        history.push_back(board);
        board = play(board, move);
    }

    // How many times this position has occurred, now included. Board's ==
    // also compares the side to move.
    int repetitions() const {
        return 1 + static_cast<int>(
                       std::count(history.begin(), history.end(), board));
    }

    Result status() const {
        const Result on_board = result(board);
        if (on_board != Result::Ongoing) return on_board;

        if (repetitions() >= 3) {
            if constexpr (V::REPETITION == Repetition::DefendersLose)
                return loss_for(Side::Defenders);
            // The turn has already passed, so the mover is the other side.
            return loss_for(board.turn == Side::Attackers ? Side::Defenders
                                                          : Side::Attackers);
        }

        if (legal_moves(board).empty()) return loss_for(board.turn);
        return Result::Ongoing;
    }
};