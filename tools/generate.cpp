#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "game.hpp"
#include "progress.hpp"
#include "random_move.hpp"
#include "search.hpp"

using Variant = Brandubh;

constexpr int RANDOM_MOVES = 6;

template <class V>
struct Sample {
    Board<Brandubh> board;
    double score;
};

template <class V>
void write_sample(std::ostream& out, int game_id, const Sample<V>& sample,
                  int winner) {
    const Board<V>& board = sample.board;
    out << game_id << ' ';
    for (int r = 0; r < board.N; r++)
        for (int c = 0; c < board.N; c++)
            out << to_char(board.cells[board.index(r, c)]);
    out << ' ' << (board.turn == Side::Attackers ? 'A' : 'D') << ' '
        << sample.score << ' ' << winner << '\n';
}

template <class V>
std::size_t play_one_game(std::ostream& out, int game_id, int depth,
                          std::mt19937& rng) {
    Game<V> game;
    for (int i = 0; i < RANDOM_MOVES && game.status() == Result::Ongoing; i++)
        game.play_move(random_move(game.board, rng));

    std::vector<Sample<V>> samples;
    while (game.status() == Result::Ongoing) {
        const SearchResult best = find_best(game.board, depth);
        samples.push_back({game.board, best.score});
        game.play_move(best.move);
    }

    const int winner = game.status() == Result::AttackersWin ? 1 : 0;
    for (const Sample<V>& sample : samples)
        write_sample(out, game_id, sample, winner);
    return samples.size();
}

int main(int argc, char** argv) {
    const std::string path = argc > 1 ? argv[1] : "";
    const int games = argc > 2 ? std::stoi(argv[2]) : 10;
    const int depth = argc > 3 ? std::stoi(argv[3]) : 4;
    const unsigned seed = argc > 4 ? std::stoul(argv[4]) : 42;

    std::ofstream file;
    if (!path.empty()) {
        file.open(path);
        if (!file) {
            std::cerr << "cannot write to " << path << '\n';
            return 1;
        }
    }
    std::ostream& out = path.empty() ? std::cout : file;

    std::mt19937 rng(seed);
    std::size_t positions = 0;
    for (int i = 0; i < games; i++) {
        positions += play_one_game<Variant>(out, i, depth, rng);
        if (!path.empty())
            progress(i + 1, games, std::to_string(positions) + " positions");
    }
    if (!path.empty()) std::cerr << '\n';
}
