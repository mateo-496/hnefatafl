#include <chrono>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "game.hpp"
#include "search.hpp"

Move random_move(const Board<Brandubh>& board, std::mt19937& rng) {
    const std::vector<Move> moves = legal_moves(board);
    std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
    return moves[pick(rng)];
}

// Depth 0 means a random player.
Move choose(const Board<Brandubh>& board, int depth, std::mt19937& rng) {
    return depth == 0 ? random_move(board, rng) : best_move(board, depth);
}

void match(const std::string& name, int attacker_depth, int defender_depth,
           int games) {
    std::mt19937 rng(42);
    int attacker_wins = 0;
    std::size_t moves = 0;
    const auto begin = std::chrono::steady_clock::now();

    for (int i = 0; i < games; i++) {
        Game<Brandubh> game;
        while (game.status() == Result::Ongoing) {
            const bool attacking = game.board.turn == Side::Attackers;
            game.play_move(choose(
                game.board, attacking ? attacker_depth : defender_depth, rng));
        }
        if (game.status() == Result::AttackersWin) attacker_wins++;
        moves += game.history.size();
    }

    const std::chrono::duration<double> time =
        std::chrono::steady_clock::now() - begin;
    std::cout << name << ": attackers " << attacker_wins << ", defenders "
              << games - attacker_wins << ", average "
              << static_cast<double>(moves) / games << " moves, "
              << time.count() << " s" << std::endl;
}

// ./match           100 games per match, minimax depths 1 and 2
// ./match 200 3     200 games per match, minimax depths 1 to 3
int main(int argc, char** argv) {
    const int games = argc > 1 ? std::stoi(argv[1]) : 100;
    const int max_depth = argc > 2 ? std::stoi(argv[2]) : 2;

    match("random attackers  vs random defenders ", 0, 0, games);
    for (int depth = 1; depth <= max_depth; depth++) {
        const std::string d = std::to_string(depth);
        match("minimax " + d + " attackers vs random defenders ", depth, 0, games);
        match("random attackers  vs minimax " + d + " defenders", 0, depth, games);
    }
}