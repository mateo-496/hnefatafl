#pragma once
 
#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

enum class Cell : std::uint8_t { Empty, Attacker, Defender, King, Wall };
enum class Side : std::uint8_t { Attackers, Defenders };

template <class V>
struct Board {
    static constexpr int N = V::N;
    static constexpr int W = N + 2;
    static constexpr int CELLS = W * W;
    static constexpr std::array<int, 4> DIRS = {+1, -1, +W, -W};
    static constexpr std::array<int, 4> DIAGONALS = {+W + 1, +W - 1, -W + 1, -W - 1};

    static constexpr int index(int a, int b) {
        return (a+1) * W + b+1;
    }
    
    static constexpr bool is_throne(int i) {
        return i == index(N/2, N/2);
    }

    static constexpr bool is_corner(int i) {
        return i == index(0, 0) || i == index(0, N-1) 
            || i == index(N-1, 0) || i == index(N-1, N-1);
    }

    bool is_hostile(int i) const {
        return cells[i] == Cell::Empty && (is_throne(i) || is_corner(i));
    }

    std::array<Cell, CELLS> cells;
    Board() { 
        cells.fill(Cell::Wall);
        for (int r = 0; r < N; r++) {
            for (int c = 0; c < N; c++) {
                cells[index(r, c)] = Cell::Empty;
            }
        }
    }
    Side turn = Side::Attackers;

    bool operator==(const Board&) const = default;
};

inline char to_char(Cell cell) {
    switch (cell) {
        case Cell::Empty: return '.';
        case Cell::Attacker: return 'A';
        case Cell::Defender: return 'D';
        case Cell::King: return 'K';
        case Cell::Wall: return 'W';
    }
    throw std::logic_error("invalid cell");
}

inline Cell to_cell(char ch) {
    switch (ch) {
        case '.': return Cell::Empty;
        case 'A': return Cell::Attacker;
        case 'D': return Cell::Defender;
        case 'K': return Cell::King;
    }
    throw std::invalid_argument(std::string("unknown piece: ") + ch);
}

inline bool belongs_to(Cell cell, Side side) {
    return (side == Side::Attackers && cell == Cell::Attacker) 
           || (side == Side::Defenders && (cell == Cell::Defender || cell == Cell::King));
}

template <class V>
std::string print(const Board<V>& board) {
    constexpr int N = V::N;
    std::string text;
    for (int r = 0; r < N; r++) {
        for (int c = 0; c < N; c++) {
            text += to_char(board.cells[board.index(r, c)]);
        }
        text += "\n";
    }
    text += board.turn == Side::Attackers ? "A\n" : "D\n";
    return text;
}

template <class V> 
Board<V> parse(std::string_view text) {
    constexpr int N = V::N;
    if (text.size() != N*(N+1) + 2) {
        throw std::invalid_argument("wrong text length");
    }

    Board<V> board;
    std::size_t pos = 0;

    for (int r = 0; r < N; r++) {
        for (int c = 0; c < N; c++) {
            board.cells[board.index(r, c)] = to_cell(text[pos]);
            pos++;
        }
        if (text[pos] != '\n') {
            throw std::invalid_argument("must have a new line");
        }
        pos++;
    }
    if (text[pos] == 'A') {
        board.turn = Side::Attackers;
    } else if (text[pos] == 'D') {
        board.turn = Side::Defenders;
    } else {
    throw std::invalid_argument("side to move must be A or D");
    }
    return board;
}