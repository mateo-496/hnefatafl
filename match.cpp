#include <chrono>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "game.hpp"
#include "search.hpp"

using B = Board<Brandubh>;

// A player is any function that takes a board and returns a move.

auto random_player(std::mt19937& rng) {
    return [&rng](const B& board) {
        const std::vector<Move> moves = legal_moves(board);
        std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
        return moves[pick(rng)];
    };
}

auto minimax_player(int depth) {
    return [depth](const B& board) {
        // minimax has no use for alpha and beta, so they are ignored.
        return best_move(board, depth, [](const B& b, int d, double, double) {
            return minimax(b, d);
        });
    };
}

auto alphabeta_player(int depth) {
    return [depth](const B& board) {
        return best_move(board, depth, alphabeta<Brandubh>);
    };
}

// Draws a bar on one line. It goes to cerr, so "./match > file" skips it.
void progress(int done, int total) {
    const int width = 30;
    const int filled = width * done / total;
    std::cerr << "\r[" << std::string(filled, '#')
              << std::string(width - filled, '.') << "] " << done << "/"
              << total << std::flush;
}

template <class Attacker, class Defender>
void match(const std::string& name, Attacker attacker, Defender defender,
           int games) {
    int attacker_wins = 0;
    std::size_t moves = 0;
    const auto begin = std::chrono::steady_clock::now();

    for (int i = 0; i < games; i++) {
        Game<Brandubh> game;
        while (game.status() == Result::Ongoing) {
            const bool attacking = game.board.turn == Side::Attackers;
            game.play_move(attacking ? attacker(game.board)
                                     : defender(game.board));
        }
        if (game.status() == Result::AttackersWin) attacker_wins++;
        moves += game.history.size();
        progress(i + 1, games);
    }
    std::cerr << "\r" << std::string(60, ' ') << "\r";

    const std::chrono::duration<double> time =
        std::chrono::steady_clock::now() - begin;
    std::cout << name << ": attackers " << attacker_wins << ", defenders "
              << games - attacker_wins << ", average "
              << static_cast<double>(moves) / games << " moves, "
              << time.count() << " s" << std::endl;
}

// ./match           100 games per match, alphabeta depths 1 to 3
// ./match 200 4     200 games per match, alphabeta depths 1 to 4
int main(int argc, char** argv) {
    const int games = argc > 1 ? std::stoi(argv[1]) : 100;
    const int max_depth = argc > 2 ? std::stoi(argv[2]) : 3;

    std::mt19937 rng(42);
    const auto random = random_player(rng);

    match("random vs random", random, random, games);

    for (int depth = 1; depth <= max_depth; depth++) {
        const std::string name = "alphabeta " + std::to_string(depth);
        rng.seed(42);  // the same luck for every match
        match(name + " vs random", alphabeta_player(depth), random, games);
        rng.seed(42);
        match("random vs " + name, random, alphabeta_player(depth), games);
    }

    // Plays the same moves as alphabeta 2.
    rng.seed(42);
    match("minimax 2 vs random", minimax_player(2), random, games);
}