#pragma once

#include "game/core/Types.h"

#include <mge/core/Json.h>

#include <cstdint>
#include <filesystem>
#include <string>

// What survives between runs. Hollow Descent stays a roguelike: no power carries over, only *options* –
// classes and later starting acts are unlocked by what you achieved. Plus records.
namespace hd {

    struct Progress {
        int runs = 0;
        int victories = 0;
        int bestDepth = 0;
        int totalKills = 0;
        std::uint32_t classes = 1u; // Bit per PlayerClass; the Knight is always there
        int actsUnlocked = 1;       // Acts you may start a run in (1 = only the first)

        bool classUnlocked(PlayerClass c) const { return (classes >> unsigned(c)) & 1u; }
        // How each class is unlocked (for the class screen)
        static const char* unlockHint(PlayerClass c);
        // Records a defeated boss at `depth`; returns the classes newly unlocked (bits) – acts unlock too
        std::uint32_t onBossDefeated(int depth);
        void onDepthReached(int depth);

        mge::json::Value toJson() const;
        static bool fromJson(const mge::json::Value& value, Progress& out);
        bool save(const std::filesystem::path& file) const;
        // Missing or unreadable file → false (out untouched)
        static bool load(const std::filesystem::path& file, Progress& out, std::string* error = nullptr);
        // Seed of the next run, derived from the run counter (deterministic, different every run)
        std::uint32_t nextRunSeed() const;
    };

    inline constexpr int kProgressVersion = 2;

} // namespace hd
