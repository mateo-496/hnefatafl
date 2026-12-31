// Which of two players is stronger?
//
//   ./build/match 200 4    a.txt b.txt     both search 4 moves ahead
//   ./build/match 200 20ms a.txt b.txt     both think 20 ms per move
//   ./build/match 200 4    a.txt           a network against evaluate
//
// Add --variant copenhagen for the 11x11 game: brandubh if you don't say.
//
// The first number is the number of openings. Every opening is played twice,
// so that each player attacks once and defends once.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "avoid_repeats.hpp"
#include "game.hpp"
#include "nnue.hpp"
#include "progress.hpp"
#include "random_move.hpp"
#include "search.hpp"
#include "variants.hpp"

using Clock = std::chrono::steady_clock;

constexpr int RANDOM_MOVES = 4;
constexpr int MAX_MOVES = 200;  // a longer game is a draw
constexpr int MAX_DEPTH = 30;

// How long a player may think: a depth, or a time if ms > 0.
struct Limit {
    int depth = 4;
    double ms = 0;
};

struct Thought {
    Move move;
    int depth;  // the last one that was finished
};

struct OutOfTime {};

// The best of the given moves within the limit.
template <class V, class Eval>
Thought think(const Board<V>& board, const std::vector<Move>& moves,
              Limit limit, Eval eval) {
    if (limit.ms <= 0)
        return {find_best_among(board, moves, limit.depth, eval).move, limit.depth};

    const auto end = Clock::now() + std::chrono::duration<double, std::milli>(limit.ms);
    int calls = 0;
    // Looks at the clock now and then, and leaves the search when time is up.
    auto timed_eval = [&](const Board<V>& b) {
        if (++calls % 64 == 0 && Clock::now() >= end) throw OutOfTime{};
        return eval(b);
    };
    Thought best{moves[0], 0};
    try {
        for (int depth = 1; depth <= MAX_DEPTH; depth++) {
            const SearchResult found = find_best_among(board, moves, depth, timed_eval);
            best = {found.move, depth};
            if (std::abs(found.score) >= WIN) break;  // the end is in sight
        }
    } catch (const OutOfTime&) {
        // Keep the move of the last depth that was finished.
    }
    return best;
}

struct Effort {
    double ms = 0, depth = 0;
    long moves = 0;
};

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
double play_out(Game<V> game, Limit limit, AttackerEval attacker,
                Effort& attacker_effort, DefenderEval defender,
                Effort& defender_effort) {
    auto choose = [&](auto eval, Effort& effort) {
        const auto begin = Clock::now();
        std::vector<Move> moves = legal_moves(game.board);
        Thought best = think(game.board, moves, limit, eval);
        if (goes_back(game, best.move)) {
            std::erase_if(moves, [&](Move m) { return goes_back(game, m); });
            if (!moves.empty()) best = think(game.board, moves, limit, eval);
        }
        effort.ms += std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
        effort.depth += best.depth;
        effort.moves++;
        return best.move;
    };
    while (game.status() == Result::Ongoing) {
        if (game.history.size() >= MAX_MOVES) return 0.5;
        game.play_move(game.board.turn == Side::Attackers
                           ? choose(attacker, attacker_effort)
                           : choose(defender, defender_effort));
    }
    return game.status() == Result::AttackersWin ? 1 : 0;
}

template <class Variant, class EvalA, class EvalB>
void compare(const std::string& name_a, EvalA a, const std::string& name_b,
             EvalB b, int openings, Limit limit) {
    std::atomic<int> next = 0;
    std::mutex mutex;  // protects everything below
    int done = 0;
    double attacking = 0, defending = 0;  // points won by A on each side
    double squares = 0;
    Effort total_a, total_b;

    auto worker = [&] {
        while (true) {
            const int id = next++;
            if (id >= openings) return;
            std::mt19937 rng(id);
            const Game<Variant> opening = random_opening<Variant>(rng);
            Effort effort_a, effort_b;
            const double as_attacker =
                play_out(opening, limit, a, effort_a, b, effort_b);
            const double as_defender =
                1 - play_out(opening, limit, b, effort_b, a, effort_a);

            const std::lock_guard lock(mutex);
            attacking += as_attacker;
            defending += as_defender;
            const double points = (as_attacker + as_defender) / 2;
            squares += points * points;
            for (auto [total, effort] : {std::pair{&total_a, effort_a},
                                         std::pair{&total_b, effort_b}}) {
                total->ms += effort.ms;
                total->depth += effort.depth;
                total->moves += effort.moves;
            }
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
    auto row = [](const std::string& name, double attack, double defend,
                  const Effort& effort) {
        const long moves = std::max(1L, effort.moves);
        std::cout << std::left << std::setw(26) << name << std::right
                  << std::setw(8) << 100 * attack << "%" << std::setw(10)
                  << 100 * defend << "%" << std::setw(10) << effort.ms / moves
                  << std::setw(9) << effort.depth / moves << '\n';
    };
    std::cout << std::fixed << std::setprecision(1) << 2 * openings << " games\n\n"
              << "player                      attacks   defends   ms/move    depth\n";
    row(name_a, attacking / openings, defending / openings, total_a);
    row(name_b, 1 - defending / openings, 1 - attacking / openings, total_b);
    std::cout << '\n' << name_a << " scores " << 100 * mean << "% (+/- "
              << 200 * error << ")" << std::endl;
}

template <class Variant, int H1, class Function>
bool try_size(const Network& weights, Function function) {
    if (weights.layers[0].outputs != H1) return false;
    const FastNetwork<Variant, H1> network(weights);
    // The lambda only holds a reference: the search never copies the weights.
    function([&](const Board<Variant>& board) { return network.evaluate(board); });
    return true;
}

// Loads a network and calls function(evaluation). Without a path, uses
// evaluate. FastNetwork needs its size when compiling, so list them here.
template <class Variant, class Function>
void with_player(const std::string& path, Function function) {
    if (path.empty()) return function(DefaultEval{});
    const Network weights = load_network(path);
    if (try_size<Variant, 64>(weights, function) || try_size<Variant, 128>(weights, function) ||
        try_size<Variant, 256>(weights, function))
        return;
    throw std::runtime_error(path + ": add its size to with_player");
}

int main(int argc, char** argv) {
    std::string variant_name = "brandubh";
    std::vector<std::string> args;  // everything that is not a flag
    for (int i = 1; i < argc; i++) {
        const std::string arg = argv[i];
        if (arg == "--variant" && i + 1 < argc) variant_name = argv[++i];
        else args.push_back(arg);
    }
    if (args.size() < 3) {
        std::cerr << "usage: match openings (depth or time, like 4 or 20ms) "
                     "network [other network] [--variant copenhagen]\n";
        return 1;
    }
    const int openings = std::stoi(args[0]);
    const std::string limit_text = args[1];
    const std::string path_a = args[2], path_b = args.size() > 3 ? args[3] : "";

    Limit limit;
    if (limit_text.ends_with("ms")) limit.ms = std::stod(limit_text);
    else limit.depth = std::stoi(limit_text);

    try {
        with_variant(variant_name, [&](auto variant) {
            using Variant = decltype(variant);
            with_player<Variant>(path_a, [&](auto a) {
                with_player<Variant>(path_b, [&](auto b) {
                    compare<Variant>(path_a, a, path_b.empty() ? "evaluate" : path_b,
                                     b, openings, limit);
                });
            });
        });
    } catch (const std::exception& problem) {
        std::cerr << problem.what() << '\n';
        return 1;
    }
}
