#pragma once
#include <cstdint>
#include <vector>
#include "board.hpp"
#include "moves.hpp"

enum class Result { Ongoing, AttackersWin, DefendersWin };

template <class V>
Result result(const Board<V>& board) {
    Result res = Result::AttackersWin;
    for (int i = 0; i < board.CELLS; i++) {
        if (board.cells[i] == Cell::King) {
            if (board.is_corner(i)) {
                res = Result::DefendersWin;
                break;
            }
            res = Result::Ongoing;
        }
    }
    return res;
}

template <class V>
bool king_captured(const Board<V>& board, int king, int dir) {
    if (board.is_throne(king)) {
        for (const int& dir : board.DIRS) {
            if (board.cells[king + dir] != Cell::Attacker) return false;
        }
        return true;
    }
    return board.cells[king + dir] == Cell::Attacker || board.is_corner(king + dir);
}

template <class V>
Board<V> play(Board<V> board, Move move) {
    board.cells[move.to] = board.cells[move.from];
    board.cells[move.from] = Cell::Empty;
    Cell enemy = (board.turn == Side::Attackers) ? Cell::Defender : Cell::Attacker; 
    for (const int& dir : Board<V>::DIRS) {
        
        if (board.cells[move.to + dir] == enemy && 
            (belongs_to(board.cells[move.to + 2 * dir], board.turn) || board.is_hostile(move.to + 2 * dir))) {
            board.cells[move.to + dir] = Cell::Empty;
        }
        if (board.turn == Side::Attackers
            && board.cells[move.to + dir] == Cell::King
            && king_captured(board, move.to + dir, dir)) {
            board.cells[move.to + dir] = Cell::Empty;
        }
    }
    board.turn = (board.turn == Side::Attackers) ? Side::Defenders : Side::Attackers;
    return board;
}

