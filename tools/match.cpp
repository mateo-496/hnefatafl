// Which of two evaluations plays better?
//
//   ./build/match              200 openings, depth 4
//   ./build/match 1000 3       1000 openings, depth 3
//   ./build/match 200 4 data/network.txt
//                              the network against evaluate
//
// Every opening is played twice, so that each player attacks once and defends
// once. The defenders have an easier job, so this keeps the match fair.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <iostream>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "avoid_repeats.hpp"
#include "evaluate.hpp"
#include "game.hpp"
#include "nnue.hpp"
#include "progress.hpp"
#include "random_move.hpp"
#include "search.hpp"
#include "variants.hpp"

using Variant = Brandubh;

constexpr int RANDOM_MOVES = 4;
constexpr int MAX_MOVES = 200;  // a longer game is a draw

template <class V>
Game<V> random_opening(std::mt19937& rng) {
    while (true) {
        Game<V> game;
        for (int i = 0; i < RANDOM_MOVES && game.status() == Result::Ongoing; i++)
            game.play_move(random_move(game.board, rng));
        if (game.status() == Result::Ongoing) return game;
    }
}

// 1 if the attackers win, 0 if they lose, 0.5 for a draw.
template <class V, class AttackerEval, class DefenderEval>
double play_out(Game<V> game, int depth, AttackerEval attacker,
                DefenderEval defender) {
    auto choose = [&](auto eval) {
        const Move best = find_best(game.board, depth, eval).move;
        return avoid_going_back(game, best, depth, eval);
    };
    while (game.status() == Result::Ongoing) {
        if (game.history.size() >= MAX_MOVES) return 0.5;
        const bool attacking = game.board.turn == Side::Attackers;
        game.play_move(attacking ? choose(attacker) : choose(defender));
    }
    return game.status() == Result::AttackersWin ? 1 : 0;
}

template <class EvalA, class EvalB>
void compare(const std::string& name_a, EvalA a, const std::string& name_b,
             EvalB b, int openings, int depth) {
    std::atomic<int> next = 0;
    std::mutex mutex;  // protects everything below
    int done = 0;
    double attacking = 0, defending = 0;  // points won by A on each side
    double squares = 0;

    auto worker = [&] {
        while (true) {
            const int id = next++;
            if (id >= openings) return;
            std::mt19937 rng(id);
            const Game<Variant> opening = random_opening<Variant>(rng);
            const double as_attacker = play_out(opening, depth, a, b);
            const double as_defender = 1 - play_out(opening, depth, b, a);

            const std::lock_guard lock(mutex);
            attacking += as_attacker;
            defending += as_defender;
            const double points = (as_attacker + as_defender) / 2;
            squares += points * points;
            progress(++done, openings);
        }
    };
    {
        const int threads = std::max(1u, std::thread::hardware_concurrency());
        std::vector<std::jthread> pool;
        for (int i = 0; i < threads; i++) pool.emplace_back(worker);
    }
    clear_progress();

    const double mean = (attacking + defending) / 2 / openings;
    const double error =
        std::sqrt(std::max(0.0, squares / openings - mean * mean) / openings);
    std::cout << name_a << " vs " << name_b << ", depth " << depth << ", "
              << 2 * openings << " games\n"
              << "  " << name_a << " scores " << 100 * mean << "% (+/- "
              << 200 * error << ")\n"
              << "  attacking " << 100 * attacking / openings
              << "%, defending " << 100 * defending / openings << "%\n"
              << "  " << name_b << " attacking "
              << 100 * (1 - defending / openings) << "%, defending "
              << 100 * (1 - attacking / openings) << "%" << std::endl;
}

int main(int argc, char** argv) {
    const int openings = argc > 1 ? std::stoi(argv[1]) : 200;
    const int depth = argc > 2 ? std::stoi(argv[2]) : 4;

    // Weights: pieces, distance, mobility, capture, near.
    auto old_eval = [](const Board<Variant>& board) {
        return evaluate(board, 10, 2, 0, 0, 0);
    };
    auto new_eval = [](const Board<Variant>& board) {
        return evaluate(board, 10, 2, 1, 1, 0.5);
    };

    if (argc > 3) {
        const Network network = load_network(argv[3]);
        // The lambda only holds a reference, so the search never copies the
        // weights.
        auto network_eval = [&](const Board<Variant>& board) {
            return evaluate_network(network, board);
        };
        compare("network", network_eval, "evaluate", new_eval, openings, depth);
    } else {
        compare("new", new_eval, "old", old_eval, openings, depth);
    }
}
