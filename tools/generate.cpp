// Plays alphabeta against itself and saves every position, to train a network.
//
//   ./build/generate                              10 games on the screen
//   ./build/generate data/positions.txt 1000      1000 games in a file
//   ./build/generate data/positions.txt 1000 4 7 8
//                                                 depth 4, seed 7, 8 threads
//
// Anywhere on the line:
//   --variant copenhagen     brandubh if you don't say
//   --defender-depth 2       the defenders search less than the attackers, for
//                            a variant where they win too often
//   --network FILE           play with this network instead of evaluate
//
// If the file already exists, say what to do with it, anywhere on the line:
//   --append       keep it and add new games at the end
//   --overwrite    start again from nothing
//
// One line per position:
//   game  squares  side to move  score  winner
// The score is from the attackers' point of view. The winner is 1 if the
// attackers won the game, 0 if the defenders did.
//
// Players avoid going back to a position the game has already seen. Games
// longer than MAX_MOVES have no winner and are not saved.

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "avoid_repeats.hpp"
#include "game.hpp"
#include "progress.hpp"
#include "random_move.hpp"
#include "search.hpp"
#include "variants.hpp"
#include "nnue.hpp"

constexpr int RANDOM_MOVES = 6;  // makes every game different
constexpr int MAX_MOVES = 200;
constexpr double MISTAKES = 0.1; 

template <class V>
struct Sample {
    Board<V> board;
    double score;
};

template <class V>
void write_sample(std::ostream& out, int game_id, const Sample<V>& sample,
                  double winner) {
    const Board<V>& board = sample.board;
    out << game_id << ' ';
    for (int r = 0; r < board.N; r++)
        for (int c = 0; c < board.N; c++)
            out << to_char(board.cells[board.index(r, c)]);
    out << ' ' << (board.turn == Side::Attackers ? 'A' : 'D') << ' '
        << sample.score << ' ' << winner << '\n';
}

// Returns the number of positions written, 0 if the game was too long.
template <class V, class Eval>
std::size_t play_one_game(std::ostream& out, int game_id, int attacker_depth,
                          int defender_depth, std::mt19937& rng, Eval eval) {
    Game<V> game;
    for (int i = 0; i < RANDOM_MOVES && game.status() == Result::Ongoing; i++)
        game.play_move(random_move(game.board, rng));

    std::vector<Sample<V>> samples;
    while (game.status() == Result::Ongoing) {
        if (game.history.size() >= MAX_MOVES) break;
        const int depth = game.board.turn == Side::Attackers ? attacker_depth
                                                             : defender_depth;
        const SearchResult best = find_best(game.board, depth, eval);
        // The score belongs to the board, whatever happened before it.
        samples.push_back({game.board, best.score});
        if (std::uniform_real_distribution<>(0, 1)(rng) < MISTAKES)
            game.play_move(random_move(game.board, rng));
        else
            game.play_move(avoid_going_back(game, best.move, depth, eval));
    }

    // Only now do we know who won.
    const Result end = game.status();
    const double winner = end == Result::AttackersWin ? 1 
                        : end == Result::DefendersWin ? 0 : 0.5;
    for (const Sample<V>& sample : samples)
        write_sample(out, game_id, sample, winner);
    return samples.size();
}

// The number after the highest game number in the file, or 0 if it is empty.
int first_free_game(const std::string& path) {
    std::ifstream file(path);
    std::string line;
    int next = 0;
    while (std::getline(file, line))
        next = std::max(next, std::stoi(line) + 1);  // reads the first number
    return next;
}

int main(int argc, char** argv) {
    bool append = false, overwrite = false;
    std::string network_path = "";
    std::string variant_name = "brandubh";
    int defender_depth = 0;  // 0: the same as the attackers
    std::vector<std::string> args;  // everything that is not a flag
    for (int i = 1; i < argc; i++) {
        const std::string arg = argv[i];
        if (arg == "--append") append = true;
        else if (arg == "--overwrite") overwrite = true;
        else if (arg == "--network" && i + 1 < argc) network_path = argv[++i];
        else if (arg == "--defender-depth" && i + 1 < argc) defender_depth = std::stoi(argv[++i]);
        else if (arg == "--variant" && i + 1 < argc) variant_name = argv[++i];
        else args.push_back(arg);
    }

    const std::string path = args.size() > 0 ? args[0] : "";
    const int games = args.size() > 1 ? std::stoi(args[1]) : 10;
    const int depth = args.size() > 2 ? std::stoi(args[2]) : 4;
    if (defender_depth == 0) defender_depth = depth;
    const unsigned seed = args.size() > 3 ? std::stoul(args[3]) : 42;
    const int threads = args.size() > 4
                            ? std::stoi(args[4])
                            : std::max(1u, std::thread::hardware_concurrency());

    // Before touching any file: a wrong name stops here.
    try {
        with_variant(variant_name, [](auto) {});
    } catch (const std::invalid_argument& problem) {
        std::cerr << problem.what() << '\n';
        return 1;
    }
    if (append && overwrite) {
        std::cerr << "choose either --append or --overwrite\n";
        return 1;
    }
    if (!path.empty() && std::filesystem::exists(path) && !append && !overwrite) {
        std::cerr << path << " already exists: add --append or --overwrite\n";
        return 1;
    }

    // Appended games continue the numbering. The number is also part of the
    // random seed, so they are new games and not copies.
    const int first_game = append && !path.empty() ? first_free_game(path) : 0;
    const int end_game = first_game + games;

    std::ofstream file;
    if (!path.empty()) {
        file.open(path, append ? std::ios::app : std::ios::trunc);
        if (!file) {
            std::cerr << "cannot write to " << path << '\n';
            return 1;
        }
    }
    std::ostream& out = path.empty() ? std::cout : file;

    std::atomic<int> next_game = first_game;
    std::mutex mutex;  // protects everything below, and out
    int done = 0;
    int too_long = 0;
    std::size_t positions = 0;

    with_variant(variant_name, [&](auto variant) {
        using Variant = decltype(variant);

        auto run = [&](auto eval) {
            auto worker = [&] {
                while (true) {
                    // 1. Take the next game, or stop if there are none left.
                    const int id = next_game++;
                    if (id >= end_game) return;

                    // 2. A generator for this game only, so that game 57 is always
                    //    the same, however many threads there are.
                    std::seed_seq seeds{seed, static_cast<unsigned>(id)};
                    std::mt19937 rng(seeds);

                    // 3. Play without holding the lock. This is the slow part.
                    std::ostringstream text;
                    const std::size_t count =
                        play_one_game<Variant>(text, id, depth, defender_depth,
                                               rng, eval);

                    // 4. One thread at a time from here to the closing brace.
                    const std::lock_guard lock(mutex);
                    out << text.str();
                    positions += count;
                    if (count == 0) too_long++;
                    done++;
                    if (!path.empty())
                        progress(done, games, std::to_string(positions) + " positions");
                }
            };
            std::vector<std::jthread> pool;
            for (int i = 0; i < threads; i++) pool.emplace_back(worker);
        };

        if (network_path.empty()) {
            run(DefaultEval{});
        } else {
            const Network weights = load_network(network_path);
            const FastNetwork<Variant> network(weights);
            run([&](const Board<Variant>& board) {
                return weights.K * network.evaluate(board) + weights.b;
            });
        }
    });

    if (!path.empty())
        std::cerr << '\n' << too_long << " games not saved (too long)\n";
}
