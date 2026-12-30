// hd_bot: the Bot plays many runs without a window and tells where and how they end. It is for finding unfair
// floors and combinations that do nothing, not for making everything equal.
//   hd_bot [runs = 200] [descent = 0] [skill = 0.75] [floor = 0 | the starting act]
#include "game/run/Bot.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace {
    struct Result {
        hd::PlayerClass playerClass = hd::PlayerClass::Knight;
        int depth = 1, kills = 0, relics = 0, fusions = 0;
        bool won = false, lost = false; // Neither: it ran out of time
        float minutes = 0.0f;
        std::string killer;
        std::vector<hd::Relic> held;
    };

    Result play(std::uint32_t seed, int descent, float skill, int act) {
        Result r;
        r.playerClass = hd::PlayerClass(seed % std::uint32_t(hd::kClassCount));
        hd::Game game(seed,
                      {r.playerClass, act, hd::Race(seed / 4 % std::uint32_t(hd::kRaceCount)), descent});
        hd::Bot bot(skill);
        const int limit = 60 * 60 * 90; // An hour and a half of play
        int step = 0;
        for (; step < limit && game.outcome() == hd::RunOutcome::Running; ++step) {
            bot.manage(game);
            game.step(bot.think(game));
            game.events().clear();
        }
        r.depth = game.depth();
        r.kills = game.kills();
        r.won = game.outcome() == hd::RunOutcome::Victory;
        r.lost = game.outcome() == hd::RunOutcome::Died;
        r.minutes = game.time() / 60.0f;
        r.killer = r.lost ? game.deathCause() : "";
        r.held = game.player().relics();
        r.relics = int(r.held.size());
        for (const hd::Relic relic : r.held)
            r.fusions += hd::relicInfo(relic).rarity == hd::Rarity::Fusion ? 1 : 0;
        return r;
    }

    void table(const char* title, const std::map<std::string, int>& counts, int total, std::size_t most) {
        std::vector<std::pair<std::string, int>> rows(counts.begin(), counts.end());
        std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
        std::printf("\n%s\n", title);
        for (std::size_t i = 0; i < std::min(most, rows.size()); ++i)
            std::printf("  %-28s %4d  %3d%%\n", rows[i].first.c_str(), rows[i].second,
                        rows[i].second * 100 / std::max(1, total));
    }
} // namespace

int main(int argc, char** argv) {
    const int runs = argc > 1 ? std::max(1, std::atoi(argv[1])) : 200;
    const int descent = argc > 2 ? std::atoi(argv[2]) : 0;
    const float skill = argc > 3 ? float(std::atof(argv[3])) : 0.75f;
    const int act = argc > 4 ? std::atoi(argv[4]) : 0;
    std::vector<Result> results(std::size_t(runs), Result{});
    std::atomic<int> next{0};
    std::vector<std::thread> workers;
    const unsigned threads = std::max(1u, std::thread::hardware_concurrency() * 3 / 4);
    for (unsigned t = 0; t < threads; ++t)
        workers.emplace_back([&] {
            for (int i = next++; i < runs; i = next++)
                results[std::size_t(i)] = play(std::uint32_t(i + 1), descent, skill, act);
        });
    for (std::thread& w : workers) w.join();

    int won = 0, stuck = 0, lost = 0;
    double minutes = 0.0, relics = 0.0, fusions = 0.0;
    std::map<std::string, int> killers;
    int ends[hd::kFinalDepth + 1] = {}, reached[hd::kFinalDepth + 1] = {};
    int classRuns[hd::kClassCount] = {}, classDepth[hd::kClassCount] = {};
    std::map<std::string, int> fusionRuns;
    std::map<hd::Relic, std::pair<int, int>> relicDepth; // Runs with it, and the sum of their depths
    for (const Result& r : results) {
        won += r.won;
        lost += r.lost;
        stuck += !r.won && !r.lost;
        minutes += r.minutes;
        relics += r.relics;
        fusions += r.fusions;
        if (r.lost) {
            ++ends[r.depth];
            ++killers[r.killer];
        }
        for (int d = 1; d <= r.depth; ++d) ++reached[d];
        ++classRuns[int(r.playerClass)];
        classDepth[int(r.playerClass)] += r.depth;
        for (const hd::Relic relic : r.held) {
            ++relicDepth[relic].first;
            relicDepth[relic].second += r.depth;
            if (hd::relicInfo(relic).rarity == hd::Rarity::Fusion)
                ++fusionRuns[std::string(hd::relicInfo(relic).name)];
        }
    }
    std::printf("%d runs, descent %d, skill %.2f: %d won (%d%%), %d died, %d out of time\n", runs, descent,
                double(skill), won, won * 100 / runs, lost, stuck);
    std::printf("mean: %.1f min, %.1f relics, %.2f fusions\n", minutes / runs, relics / runs, fusions / runs);
    std::printf("\nfloor  reached  died there\n");
    for (int d = 1; d <= hd::kFinalDepth; ++d)
        std::printf("  %d     %5d   %5d  %3d%%\n", d, reached[d], ends[d],
                    ends[d] * 100 / std::max(1, reached[d]));
    std::printf("\nmean floor by class\n");
    for (int c = 0; c < hd::kClassCount; ++c)
        std::printf("  %-12s %.2f\n", std::string(hd::classDef(hd::PlayerClass(c)).name).c_str(),
                    double(classDepth[c]) / std::max(1, classRuns[c]));
    table("what ended them", killers, lost, 12);
    table("fusions made (runs)", fusionRuns, runs, 8);
    return 0;
}
