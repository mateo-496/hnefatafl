// How much did each version of the engine improve, in Elo?
//
//   ./build/ladder ladder.txt 500 20 > ladder.json
//
// Every version plays the two before it: 500 openings, each played twice so
// that both attack once, with 20 ms per move. The first version counts as 0
// Elo. Adding a version changes the others a little, because all the results
// are fitted together.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <random>
#include <sstream>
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

using V = Brandubh;
using Clock = std::chrono::steady_clock;

constexpr int RANDOM_MOVES = 4;
constexpr int MAX_MOVES = 200;  // a longer game is a draw
constexpr int MAX_DEPTH = 30;

struct OutOfTime {};

struct Thought {
    Move move;
    int depth;       // the last one that was finished
    long positions;  // how many were judged
};

using Moves = std::vector<Move>;
using Think = std::function<Thought(const Board<V>&, const Moves&, double ms)>;

struct Player {
    std::string name, note;
    bool network = false;
    Think think;
    std::atomic<long> moves = 0, depth = 0, positions = 0;
};

// minimax from search.hpp, for any evaluation.
template <class Eval>
double plain_minimax(const Board<V>& board, int depth, Eval eval) {
    const Result r = result(board);
    if (r == Result::AttackersWin) return WIN + depth;
    if (r == Result::DefendersWin) return -WIN - depth;
    if (depth == 0) return eval(board);

    const bool attacking = board.turn == Side::Attackers;
    const Moves moves = legal_moves(board);
    if (moves.empty()) return attacking ? -WIN - depth : WIN + depth;

    double best = attacking ? -INFINITY : INFINITY;
    for (Move move : moves) {
        const double score = plain_minimax(play(board, move), depth - 1, eval);
        best = attacking ? std::max(best, score) : std::min(best, score);
    }
    return best;
}

// The best move with one of the simple searches, which remember nothing.
template <class Eval>
SearchResult simple_best(const Board<V>& board, const Moves& moves, int depth,
                         bool pruning, Eval eval) {
    const bool attacking = board.turn == Side::Attackers;
    SearchResult best{moves[0], attacking ? -INFINITY : INFINITY};
    for (Move move : moves) {
        const Board<V> next = play(board, move);
        const double score =
            !pruning    ? plain_minimax(next, depth - 1, eval)
            : attacking ? alphabeta(next, depth - 1, best.score, INFINITY, eval)
                        : alphabeta(next, depth - 1, -INFINITY, best.score, eval);
        if (attacking ? score > best.score : score < best.score)
            best = {move, score};
    }
    return best;
}

// Searches 1 move ahead, then 2, then 3... until the time is up.
template <class Eval>
Think timed(const std::string& search, Eval eval) {
    if (search != "minimax" && search != "alphabeta" && search != "full")
        throw std::runtime_error("unknown search: " + search);

    return [search, eval](const Board<V>& board, const Moves& moves, double ms) {
        const auto end = Clock::now() + std::chrono::duration<double, std::milli>(ms);
        long positions = 0;
        auto counted = [&](const Board<V>& b) {
            if (++positions % 64 == 0 && Clock::now() >= end) throw OutOfTime{};
            return eval(b);
        };
        Thought best{moves[0], 0, 0};
        try {
            for (int depth = 1; depth <= MAX_DEPTH; depth++) {
                const SearchResult found =
                    search == "full"
                        ? find_best_among(board, moves, depth, counted)
                        : simple_best(board, moves, depth, search == "alphabeta", counted);
                best.move = found.move;
                best.depth = depth;
                if (std::abs(found.score) >= WIN) break;  // the end is in sight
            }
        } catch (const OutOfTime&) {
            // Keep the move of the last depth that was finished.
        }
        best.positions = positions;
        return best;
    };
}

template <int H1>
Think with_network(const std::string& search, const Network& weights) {
    const auto network = std::make_shared<FastNetwork<V, H1>>(weights);
    const auto* fast = network.get();
    // `network` keeps the weights alive; the search only copies the pointer.
    return [network, think = timed(search, [fast](const Board<V>& board) {
                return fast->evaluate(board);
            })](const Board<V>& board, const Moves& moves, double ms) {
        return think(board, moves, ms);
    };
}

Think make_think(const std::string& search, const std::string& evaluation) {
    // Weights: pieces, distance, mobility, capture, near.
    if (evaluation == "simple")
        return timed(search, [](const Board<V>& b) { return evaluate(b, 10, 2, 0, 0, 0); });
    if (evaluation == "formula") return timed(search, DefaultEval{});

    const Network weights = load_network(evaluation);
    switch (weights.layers[0].outputs) {
        case 64: return with_network<64>(search, weights);
        case 128: return with_network<128>(search, weights);
        case 256: return with_network<256>(search, weights);
    }
    throw std::runtime_error(evaluation + ": add its size to make_think");
}

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

std::vector<std::unique_ptr<Player>> read_players(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("cannot open " + path);
    std::vector<std::unique_ptr<Player>> players;
    std::string line;
    while (std::getline(file, line)) {
        if (trim(line).empty() || trim(line)[0] == '#') continue;
        std::stringstream parts(line);
        std::string part;
        std::vector<std::string> fields;
        while (std::getline(parts, part, '|')) fields.push_back(trim(part));
        if (fields.size() != 4) throw std::runtime_error("4 fields expected: " + line);

        auto player = std::make_unique<Player>();
        player->name = fields[2];
        player->note = fields[3];
        player->network = fields[1] != "simple" && fields[1] != "formula";
        player->think = make_think(fields[0], fields[1]);
        players.push_back(std::move(player));
    }
    if (players.size() < 2) throw std::runtime_error("at least two versions are needed");
    return players;
}

Game<V> random_opening(std::mt19937& rng) {
    while (true) {
        Game<V> game;
        for (int i = 0; i < RANDOM_MOVES && game.status() == Result::Ongoing; i++)
            game.play_move(random_move(game.board, rng));
        if (game.status() == Result::Ongoing) return game;
    }
}

// 1 if the attackers win, 0 if they lose, 0.5 for a draw.
double play_out(Game<V> game, Player& attacker, Player& defender, double ms) {
    while (game.status() == Result::Ongoing) {
        if (game.history.size() >= MAX_MOVES) return 0.5;
        Player& player = game.board.turn == Side::Attackers ? attacker : defender;

        // Going back to an old position risks losing by repetition.
        Moves moves = legal_moves(game.board), fresh = moves;
        std::erase_if(fresh, [&](Move move) { return goes_back(game, move); });
        if (!fresh.empty()) moves = fresh;

        const Thought thought = player.think(game.board, moves, ms);
        player.moves++;
        player.depth += thought.depth;
        player.positions += thought.positions;
        game.play_move(thought.move);
    }
    return game.status() == Result::AttackersWin ? 1 : 0;
}

struct Pairing {
    int newer, older;
    std::vector<double> points;  // of the newer, per opening: 0 to 1
};

double mean(const std::vector<double>& values) {
    double sum = 0;
    for (double value : values) sum += value;
    return sum / values.size();
}

// The ratings that best explain the scores. A player 400 Elo higher is
// expected to score 10 times more points than the other.
std::vector<double> fit(const std::vector<Pairing>& pairings,
                        const std::vector<double>& scores, int players) {
    std::vector<double> elo(players, 0);
    for (int round = 0; round < 4000; round++) {
        std::vector<double> push(players, 0);
        for (std::size_t p = 0; p < pairings.size(); p++) {
            const auto& [newer, older, points] = pairings[p];
            // Half a point is added on each side: without it, a perfect score
            // would mean an infinite gap.
            const double games = 2.0 * points.size();
            const double score = (scores[p] * games + 0.5) / (games + 1);
            const double expected = 1 / (1 + std::pow(10, (elo[older] - elo[newer]) / 400));
            push[newer] += score - expected;
            push[older] -= score - expected;
        }
        for (int i = 0; i < players; i++) elo[i] += 200 * push[i];
        const double base = elo[0];
        for (double& value : elo) value -= base;
    }
    return elo;
}

void ladder(const std::string& path, int openings, double ms) {
    const auto players = read_players(path);
    const int count = static_cast<int>(players.size());

    std::vector<Pairing> pairings;
    for (int i = 1; i < count; i++)
        for (int j = std::max(0, i - 2); j < i; j++)
            pairings.push_back({i, j, std::vector<double>(openings)});

    const int total = static_cast<int>(pairings.size()) * openings;
    std::atomic<int> next = 0;
    int done = 0;
    std::mutex mutex;
    auto worker = [&] {
        for (int id = next++; id < total; id = next++) {
            Pairing& pairing = pairings[id % pairings.size()];
            const int number = id / static_cast<int>(pairings.size());
            Player& a = *players[pairing.newer];
            Player& b = *players[pairing.older];
            std::mt19937 rng(number);
            const Game<V> opening = random_opening(rng);
            pairing.points[number] =
                (play_out(opening, a, b, ms) + 1 - play_out(opening, b, a, ms)) / 2;

            const std::lock_guard lock(mutex);
            progress(++done, total);
        }
    };
    {
        const int threads = std::max(1u, std::thread::hardware_concurrency());
        std::vector<std::jthread> pool;
        for (int i = 0; i < threads; i++) pool.emplace_back(worker);
    }
    std::cerr << "\r" << std::string(78, ' ') << "\r";

    std::vector<double> scores;
    for (const Pairing& pairing : pairings) scores.push_back(mean(pairing.points));
    const std::vector<double> elo = fit(pairings, scores, count);

    // Error bars: fit again on openings drawn at random from the ones played.
    // 95% of these ratings are within the bar. `gains` is the step from the
    // version before, whose error is smaller than that of the rating itself.
    std::mt19937 rng(2026);
    std::uniform_int_distribution<int> pick(0, openings - 1);
    std::vector<std::vector<double>> ratings(count), gains(count);
    for (int sample = 0; sample < 400; sample++) {
        std::vector<double> drawn;
        for (const Pairing& pairing : pairings) {
            double sum = 0;
            for (int i = 0; i < openings; i++) sum += pairing.points[pick(rng)];
            drawn.push_back(sum / openings);
        }
        const std::vector<double> again = fit(pairings, drawn, count);
        for (int i = 0; i < count; i++) {
            ratings[i].push_back(again[i]);
            gains[i].push_back(i ? again[i] - again[i - 1] : 0);
        }
    }
    auto range = [](std::vector<double> values) {
        std::sort(values.begin(), values.end());
        return std::pair{std::lround(values[values.size() / 40]),
                         std::lround(values[values.size() - 1 - values.size() / 40])};
    };

    std::cout << "{\n  \"openings\": " << openings << ", \"ms\": " << ms
              << ",\n  \"versions\": [\n";
    for (int i = 0; i < count; i++) {
        const Player& p = *players[i];
        const double moves = std::max(1L, p.moves.load());
        const auto [low, high] = range(ratings[i]);
        const auto [gain_low, gain_high] = range(gains[i]);
        double score = 0;
        for (std::size_t k = 0; k < pairings.size(); k++)
            if (pairings[k].newer == i && pairings[k].older == i - 1) score = scores[k];

        std::cout << "    {\"name\": \"" << p.name << "\", \"note\": \"" << p.note
                  << "\", \"network\": " << (p.network ? "true" : "false")
                  << ", \"elo\": " << std::lround(elo[i]) << ", \"low\": " << low
                  << ", \"high\": " << high;
        if (i)
            std::cout << ", \"gain\": " << std::lround(elo[i] - elo[i - 1])
                      << ", \"gain_low\": " << gain_low << ", \"gain_high\": " << gain_high
                      << ", \"score\": " << std::lround(1000 * score) / 10.0;
        std::cout << ", \"depth\": " << std::lround(10 * p.depth / moves) / 10.0
                  << ", \"positions\": " << std::lround(p.positions / moves) << "}"
                  << (i + 1 < count ? "," : "") << '\n';
        std::cerr << p.name << ": " << std::lround(elo[i]) << " Elo (" << low
                  << " to " << high << ")\n";
    }
    std::cout << "  ]\n}\n";
}

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "usage: ladder ladder.txt openings milliseconds > ladder.json\n";
        return 1;
    }
    try {
        ladder(argv[1], std::stoi(argv[2]), std::stod(argv[3]));
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}