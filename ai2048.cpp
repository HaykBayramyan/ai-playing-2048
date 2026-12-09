#include "ai2048.h"
#include <cmath>
#include <algorithm>
#include <random>
#include <future>
#include <limits>
#include <thread>

static int countEmpty(const Game2048& g) {
    int n = g.size();
    int cnt = 0;
    for (int r = 0; r < n; ++r)
        for (int c = 0; c < n; ++c)
            if (g.at(r, c) == 0) ++cnt;
    return cnt;
}

static bool maxInCorner(const Game2048& g) {
    int n = g.size();
    int maxVal = 0;
    for (int r = 0; r < n; ++r)
        for (int c = 0; c < n; ++c)
            maxVal = std::max(maxVal, g.at(r, c));

    return
        g.at(0, 0)       == maxVal ||
        g.at(0, n-1)     == maxVal ||
        g.at(n-1, 0)     == maxVal ||
        g.at(n-1, n-1)   == maxVal;
}

static double monotonicityScore(const Game2048& g) {
    int n = g.size();
    double score = 0.0;

    for (int r = 0; r < n; ++r) {
        for (int c = 0; c + 1 < n; ++c) {
            int a = g.at(r, c);
            int b = g.at(r, c + 1);
            if (a != 0 && b != 0) {
                if (a >= b) score += 1.0;
                else        score -= 1.0;
            }
        }
    }

    for (int c = 0; c < n; ++c) {
        for (int r = 0; r + 1 < n; ++r) {
            int a = g.at(r, c);
            int b = g.at(r + 1, c);
            if (a != 0 && b != 0) {
                if (a >= b) score += 1.0;
                else        score -= 1.0;
            }
        }
    }

    return score;
}

static double smoothnessScore(const Game2048& g) {
    int n = g.size();
    double penalty = 0.0;

    auto logVal = [](int v) {
        return (v > 0) ? std::log2((double)v) : 0.0;
    };

    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) {
            int v = g.at(r, c);
            if (v == 0) continue;

            if (c + 1 < n) {
                int v2 = g.at(r, c + 1);
                if (v2 != 0) penalty += std::abs(logVal(v) - logVal(v2));
            }
            if (r + 1 < n) {
                int v2 = g.at(r + 1, c);
                if (v2 != 0) penalty += std::abs(logVal(v) - logVal(v2));
            }
        }
    }

    return -penalty;
}

static int mergePotential(const Game2048& g) {
    int n = g.size();
    int cnt = 0;

    for (int r = 0; r < n; ++r) {
        for (int c = 0; c + 1 < n; ++c) {
            if (g.at(r,c) != 0 && g.at(r,c) == g.at(r,c+1)) ++cnt;
        }
    }
    for (int c = 0; c < n; ++c) {
        for (int r = 0; r + 1 < n; ++r) {
            if (g.at(r,c) != 0 && g.at(r,c) == g.at(r+1,c)) ++cnt;
        }
    }
    return cnt;
}

double evaluateBoard(const Game2048& game, const Weights& w)
{
    int empty = countEmpty(game);
    bool corner = maxInCorner(game);
    double mono = monotonicityScore(game);
    double smooth = smoothnessScore(game);
    int merges = mergePotential(game);

    double score = 0.0;
    score += w.wEmpty     * empty;
    score += w.wMonotonic * mono;
    score += w.wSmooth    * smooth;
    score += w.wMerge     * merges;
    score += w.wCornerMax * (corner ? 1.0 : -1.0);

    return score;
}

Direction chooseMove(const Game2048& game, const Weights& w)
{
    constexpr Direction dirs[] = {
        Direction::Left, Direction::Right, Direction::Up, Direction::Down
    };

    double bestScore = -std::numeric_limits<double>::infinity();
    Direction bestDir = Direction::Left;
    bool foundMove = false;

    for (Direction direction : dirs) {
        const auto preview = game.previewMove(direction);
        if (!preview) {
            continue;
        }

        const double score = evaluateBoard(*preview, w);
        if (!foundMove || score > bestScore) {
            bestScore = score;
            bestDir = direction;
            foundMove = true;
        }
    }
    return bestDir;
}

static bool isCancelled(const std::atomic_bool* cancelled) {
    return cancelled && cancelled->load(std::memory_order_relaxed);
}

static int runGame(Game2048& game, const Weights& w, int maxMoves, int& moves,
                   const std::atomic_bool* cancelled = nullptr)
{
    moves = 0;
    while (!isCancelled(cancelled) && moves < maxMoves && !game.isGameOver()) {
        if (!game.move(chooseMove(game, w))) {
            break;
        }
        ++moves;
    }
    return game.score();
}

double playOneGame(const Weights& w, int maxMoves, int* outMoves)
{
    Game2048 game;
    int moves = 0;
    const int score = runGame(game, w, maxMoves, moves);
    if (outMoves) {
        *outMoves = moves;
    }
    return score;
}

GameSeeds randomGameSeeds(int games)
{
    std::random_device source;
    GameSeeds seeds;
    for (int i = 0; i < games; ++i) {
        // The upper half of the seed space is reserved for validation.
        seeds.push_back(source() & 0x7fffffffU);
    }
    return seeds;
}

struct Fitness {
    double total = 0.0;
    double bestScore = 0.0;
    int bestMoves = 0;

    void updateBest(double score, int moves) {
        if (score > bestScore || (score == bestScore && moves > bestMoves)) {
            bestScore = score;
            bestMoves = moves;
        }
    }
};

static Fitness scoreGames(const Weights& w, const GameSeeds& seeds, int maxMoves,
                          std::size_t start, std::size_t end,
                          const std::atomic_bool* cancelled = nullptr)
{
    Fitness fitness;
    for (std::size_t i = start; i < end && !isCancelled(cancelled); ++i) {
        Game2048 game(4, seeds[i]);
        int moves = 0;
        const int score = runGame(game, w, maxMoves, moves, cancelled);
        fitness.total += score;
        fitness.updateBest(score, moves);
    }
    return fitness;
}

static Fitness scoreGamesParallel(const Weights& w, const GameSeeds& seeds, int maxMoves,
                                  int threadCount)
{
    const std::size_t workers = threadCount > 0
        ? static_cast<unsigned>(threadCount)
        : std::max(1u, std::thread::hardware_concurrency());
    const std::size_t tasks = std::min(seeds.size(), workers);
    if (tasks <= 1) {
        return scoreGames(w, seeds, maxMoves, 0, seeds.size());
    }

    std::vector<std::future<Fitness>> futures;
    futures.reserve(tasks);
    for (std::size_t i = 0; i < tasks; ++i) {
        const std::size_t start = seeds.size() * i / tasks;
        const std::size_t end = seeds.size() * (i + 1) / tasks;
        futures.emplace_back(std::async(std::launch::async, [&, start, end] {
            return scoreGames(w, seeds, maxMoves, start, end);
        }));
    }

    Fitness fitness;
    for (auto& future : futures) {
        const auto result = future.get();
        fitness.total += result.total;
        fitness.updateBest(result.bestScore, result.bestMoves);
    }
    return fitness;
}

double evaluateFitness(const Weights& w, int games, int maxMoves,
                       double& outBestScore, int& outBestMoves, int threadCount)
{
    const auto seeds = randomGameSeeds(games);
    const auto result = scoreGamesParallel(w, seeds, maxMoves, threadCount);
    outBestScore = result.bestScore;
    outBestMoves = result.bestMoves;
    return seeds.empty() ? 0.0 : result.total / static_cast<double>(seeds.size());
}

static std::mt19937& evolutionRng() {
    static thread_local std::mt19937 rng(std::random_device{}());
    return rng;
}

static double rnd(double a, double b) {
    return std::uniform_real_distribution<double>(a, b)(evolutionRng());
}

Weights randomWeights() {
    Weights w;
    w.wEmpty     = rnd(50, 300);
    w.wMonotonic = rnd(10, 100);
    w.wSmooth    = rnd(1, 10);
    w.wCornerMax = rnd(5000, 20000);
    w.wMerge     = rnd(10, 200);
    return w;
}

void mutateWeights(Weights& w, double rate)
{
    if (rnd(0,1) < rate) w.wEmpty     += rnd(-20, 20);
    if (rnd(0,1) < rate) w.wMonotonic += rnd(-10, 10);
    if (rnd(0,1) < rate) w.wSmooth     = std::max(0.0, w.wSmooth + rnd(-3, 3));
    if (rnd(0,1) < rate) w.wCornerMax += rnd(-2000, 2000);
    if (rnd(0,1) < rate) w.wMerge     += rnd(-20, 20);
}

Weights crossover(const Weights& a, const Weights& b)
{
    Weights c;
    c.wEmpty     = (rnd(0,1) < 0.5 ? a.wEmpty     : b.wEmpty);
    c.wMonotonic = (rnd(0,1) < 0.5 ? a.wMonotonic : b.wMonotonic);
    c.wSmooth    = (rnd(0,1) < 0.5 ? a.wSmooth    : b.wSmooth);
    c.wCornerMax = (rnd(0,1) < 0.5 ? a.wCornerMax : b.wCornerMax);
    c.wMerge     = (rnd(0,1) < 0.5 ? a.wMerge     : b.wMerge);
    return c;
}

Population createInitialPopulation(int size)
{
    Population pop(size);
    for (auto& ind : pop) {
        ind.w = randomWeights();
        ind.fitness = 0.0;
        ind.bestScore = 0.0;
        ind.bestMoves = 0;
    }
    return pop;
}

Population evolve(const Population& pop, double eliteRate, double mutationRate)
{
    if (pop.size() <= 1) {
        return pop;
    }
    const std::size_t size = pop.size();
    const double rate = std::isfinite(eliteRate) ? std::clamp(eliteRate, 0.0, 1.0) : 0.0;
    const auto eliteCount = std::max(std::size_t{1},
        static_cast<std::size_t>(static_cast<double>(size) * rate));

    Population newPop;
    newPop.reserve(size);

    Population sorted = pop;
    std::sort(sorted.begin(), sorted.end(),
              [](const auto& a, const auto& b) { return a.fitness > b.fitness; });

    for (std::size_t i = 0; i < eliteCount; ++i) {
        newPop.push_back(sorted[i]);
    }

    std::uniform_int_distribution<std::size_t> otherParent(1, size - 1);
    const auto pickParent = [&]() -> const Individual& {
        return sorted[rnd(0, 1) < 0.5 ? 0 : otherParent(evolutionRng())];
    };

    while (newPop.size() < size) {
        const Individual& p1 = pickParent();
        const Individual& p2 = pickParent();

        Individual child;
        child.w = crossover(p1.w, p2.w);
        mutateWeights(child.w, mutationRate);
        child.fitness   = 0.0;
        child.bestScore = 0.0;
        child.bestMoves = 0;

        newPop.push_back(child);
    }

    return newPop;
}

static void storeFitness(Individual& individual, const Fitness& result, const GameSeeds& seeds) {
    individual.fitness = seeds.empty() ? 0.0 : result.total / static_cast<double>(seeds.size());
    individual.bestScore = result.bestScore;
    individual.bestMoves = result.bestMoves;
}

void evaluatePopulation(Population& pop, int games, int maxMoves, int threadCount)
{
    const auto seeds = randomGameSeeds(games);
    for (auto& individual : pop) {
        storeFitness(individual, scoreGamesParallel(individual.w, seeds, maxMoves, threadCount), seeds);
    }
}

void evaluatePopulation(Population& pop, const GameSeeds& seeds, int maxMoves,
                        const std::atomic_bool* cancelled)
{
    for (auto& individual : pop) {
        const auto result = scoreGames(individual.w, seeds, maxMoves, 0, seeds.size(), cancelled);
        if (isCancelled(cancelled)) {
            return;
        }
        storeFitness(individual, result, seeds);
    }
}
