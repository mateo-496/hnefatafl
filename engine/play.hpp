#pragma once
#include <cstdint>
#include <vector>
#include "board.hpp"
#include "moves.hpp"

enum class Result { Ongoing, AttackersWin, DefendersWin };

inline Side opponent(Side side) {
    return (side == Side::Attackers) ? Side::Defenders : Side::Attackers;
}

// Are the king and every defender shut inside a ring of attackers?
// Pours water in from the edge: it must never touch one of them.
template <class V>
bool surrounded(Board<V> board) {
    std::vector<int> to_visit;
    for (int i = 0; i < V::N; i++) {
        to_visit.push_back(board.index(0, i));
        to_visit.push_back(board.index(V::N - 1, i));
        to_visit.push_back(board.index(i, 0));
        to_visit.push_back(board.index(i, V::N - 1));
    }

    while (!to_visit.empty()) {
        const int square = to_visit.back();
        to_visit.pop_back();
        const Cell cell = board.cells[square];

        if (cell == Cell::Attacker || cell == Cell::Wall) continue;
        if (belongs_to(cell, Side::Defenders)) return false;

        board.cells[square] = Cell::Wall;
        for (const int& dir : board.DIRS) {
            to_visit.push_back(square + dir);
        }
    }
    return true;
}

// Is one of the four neighbours of this square a `cell`?
template <class V>
bool next_to(const Board<V>& board, int square, Cell cell) {
    for (int dir : board.DIRS)
        if (board.cells[square + dir] == cell) return true;
    return false;
}

// Can this square help the attackers capture a defender?
template <class V>
bool dangerous(const Board<V>& board, int square) {
    return board.cells[square] == Cell::Attacker || board.is_hostile(square);
}

// Is the king on the edge, with room to move, behind a wall of defenders that
// can never be broken? Fills our copy of the board with attackers everywhere
// they could go, capturing on the way, then looks at what is left of his room.
template <class V>
bool unbreakable_fort(Board<V> board, int king) {
    if (!next_to(board, king, Cell::Wall)) return false;    // not on the edge
    board.cells[king] = Cell::Empty;                        // his square is part of the room

    bool changed = true;
    while (changed) {
        changed = false;
        for (int i = 0; i < board.CELLS; i++) {
            // Attackers spread, but can't enter a corner.
            if (board.cells[i] == Cell::Empty && !board.is_corner(i)
                && next_to(board, i, Cell::Attacker)) {
                board.cells[i] = Cell::Attacker;
                changed = true;
            }
            // A defender between two dangerous squares can be captured.
            if (board.cells[i] == Cell::Defender) {
                for (int dir : board.DIRS) {
                    if (dangerous(board, i - dir) && dangerous(board, i + dir)) {
                        board.cells[i] = Cell::Attacker;
                        changed = true;
                        break;
                    }
                }
            }
        }
    }
    return board.cells[king] == Cell::Empty && next_to(board, king, Cell::Empty);
}

template <class V>
Result result(const Board<V>& board) {
    int king = -1;
    for (int i = 0; i < board.CELLS; i++)
        if (board.cells[i] == Cell::King) king = i;

    if (king == -1) return Result::AttackersWin;
    if (board.is_corner(king)) return Result::DefendersWin;

    // Only the side that just moved can have closed a ring or built a fort.
    if constexpr (V::ENCIRCLEMENT) {
        if (board.turn == Side::Defenders && surrounded(board))
            return Result::AttackersWin;
    }
    if constexpr (V::EXIT_FORT) {
        if (board.turn == Side::Attackers && unbreakable_fort(board, king))
            return Result::DefendersWin;
    }
    return Result::Ongoing;
}

template <class V>
bool king_captured(const Board<V>& board, int king, int dir, int arriving = -1) {
    if (V::KING_CAPTORS == 4 || board.is_throne(king)) {
        for (int d : board.DIRS) {
            const int side = king + d;
            const bool closed = board.cells[side] == Cell::Attacker
                             || board.is_throne(side)
                             || side == arriving;
            if (!closed) return false;
        }
        return true;
    }
    return board.cells[king + dir] == Cell::Attacker || board.is_corner(king + dir);
}

template <class V>
int walk_row(const Board<V>& board, int start, int dir, int front, int leaving = -1) {
    int k = 1;
    while (belongs_to(board.cells[start + k * dir], opponent(board.turn))
           && belongs_to(board.cells[start + k * dir + front], board.turn)
           && start + k * dir + front != leaving) {
        k++;
    }
    const int end = start + k * dir;
    const bool closed = belongs_to(board.cells[end], board.turn) || board.is_corner(end);
    return closed ? k - 1 : -1;
}

template <class V>
bool shieldwall_side(const Board<V>& board, int to, int dir) {
    for (int front : board.DIRS) {
        if (front == dir || front == -dir) continue;            // front is across the row
        if (board.cells[to - front] != Cell::Wall) continue;    // with the wall behind
        if (walk_row(board, to, dir, front) >= 2) return true;
    }
    return false;
}

template <class V>
bool shieldwall_front(const Board<V>& board, int to, int dir, int leaving = -1) {
    const int facing = to + dir;    // the enemy in front of us, anywhere in the row
    if (!belongs_to(board.cells[facing], opponent(board.turn))) return false;
    if (board.cells[facing + dir] != Cell::Wall) return false;

    int length = 1;                 // facing himself
    for (int along : board.DIRS) {
        if (along == dir || along == -dir) continue;
        const int more = walk_row(board, facing, along, -dir, leaving);
        if (more == -1) return false;
        length += more;
    }
    return length >= 2;
}

template <class V>
void remove_row(Board<V>& board, int start, int dir) {
    for (int i = start + dir; belongs_to(board.cells[i], opponent(board.turn)); i += dir)
        if (board.cells[i] != Cell::King) board.cells[i] = Cell::Empty;
}

template <class V>
Board<V> play(Board<V> board, Move move) {
    board.cells[move.to] = board.cells[move.from];
    board.cells[move.from] = Cell::Empty;
    const Cell enemy = (board.turn == Side::Attackers) ? Cell::Defender : Cell::Attacker;

    for (int dir : board.DIRS) {
        const int next = move.to + dir;
        if (board.cells[next] == enemy) {
            const int behind = next + dir;
            if (belongs_to(board.cells[behind], board.turn) || board.is_hostile(behind))
                board.cells[next] = Cell::Empty;
        } else if (board.turn == Side::Attackers && board.cells[next] == Cell::King) {
            if (king_captured(board, next, dir)) board.cells[next] = Cell::Empty;
        }
    }

    if constexpr (V::SHIELDWALL) {
        for (int dir : board.DIRS) {
            if (shieldwall_side(board, move.to, dir))
                remove_row(board, move.to, dir);

            if (shieldwall_front(board, move.to, dir)) {
                const int facing = move.to + dir;
                for (int along : board.DIRS)
                    if (along != dir && along != -dir) remove_row(board, facing, along);
                if (board.cells[facing] != Cell::King) board.cells[facing] = Cell::Empty;
            }
        }
    }

    board.turn = opponent(board.turn);
    return board;
}

template <class V>
bool captures(const Board<V>& board, Move move) {
    const bool attacking = board.turn == Side::Attackers;
    const Cell enemy = attacking ? Cell::Defender : Cell::Attacker;

    for (int dir : board.DIRS) {
        const int next = move.to + dir;
        if (board.cells[next] == enemy) {
            const int behind = next + dir;
            if (belongs_to(board.cells[behind], board.turn) || board.is_hostile(behind))
                return true;
        } else if (attacking && board.cells[next] == Cell::King) {
            if (king_captured(board, next, dir, move.to)) return true;
        }

        if constexpr (V::SHIELDWALL) {
            if (shieldwall_side(board, move.to, dir)) return true;
            if (shieldwall_front(board, move.to, dir, move.from)) return true;
        }
    }
    return false;
}
