#include <iostream>
#include <random>
#include "game.hpp"

template <class V>
Game <V> random_game(std::mt19937& rng) {
    Game<V> game;
    while (game.status() == Result::Ongoing) {
        std::vector<Move> moves = legal_moves(game.board);
        std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
        std::size_t move_idx = pick(rng);
        Move move = moves[move_idx];
        game.play_move(move);
    }
    return game;
}

int main() {
    std::mt19937 rng(402);
    int attackers = 0, defenders = 0;
    std::size_t total_moves = 0;

    for (int i = 0; i < 10000; i++){
        auto game = random_game<Brandubh>(rng);
        if (game.status() == Result::AttackersWin) {
            attackers++;
        } else {
            defenders++;
        }
        total_moves += game.history.size();
    }
    
    
    std::cout << "Attackers win: " << attackers <<std::endl;
    std::cout << "Defenders win: " << defenders <<std::endl;
    std::cout << "Average game length: " << total_moves / 10000.0 <<std::endl;
}