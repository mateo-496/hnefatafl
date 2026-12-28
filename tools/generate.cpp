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

#include "game.hpp"
#include "progress.hpp"
#include "random_move.hpp"
#include "search.hpp"
#include "variants.hpp"

using Variant = Brandubh;

constexpr int RANDOM_MOVES = 6;  // makes every game different

template <class V>
struct Sample {
    Board<V> board;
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

// Returns the number of positions written.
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

    // Only now do we know who won.
    const int winner = game.status() == Result::AttackersWin ? 1 : 0;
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
    std::vector<std::string> args;  // everything that is not a flag
    for (int i = 1; i < argc; i++) {
        const std::string arg = argv[i];
        if (arg == "--append") append = true;
        else if (arg == "--overwrite") overwrite = true;
        else args.push_back(arg);
    }

    const std::string path = args.size() > 0 ? args[0] : "";
    const int games = args.size() > 1 ? std::stoi(args[1]) : 10;
    const int depth = args.size() > 2 ? std::stoi(args[2]) : 4;
    const unsigned seed = args.size() > 3 ? std::stoul(args[3]) : 42;
    const int threads = args.size() > 4
                            ? std::stoi(args[4])
                            : std::max(1u, std::thread::hardware_concurrency());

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
    std::mutex mutex;  // protects out, done and positions
    int done = 0;
    std::size_t positions = 0;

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
                play_one_game<Variant>(text, id, depth, rng);

            // 4. One thread at a time from here to the closing brace.
            const std::lock_guard lock(mutex);
            out << text.str();
            positions += count;
            done++;
            if (!path.empty())
                progress(done, games, std::to_string(positions) + " positions");
        }
    };

    {
        std::vector<std::jthread> pool;
        for (int i = 0; i < threads; i++) pool.emplace_back(worker);
    }  // waits here until every thread has finished

    if (!path.empty()) std::cerr << '\n';
}