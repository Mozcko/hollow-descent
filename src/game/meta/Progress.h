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
        std::uint32_t classes = 1u;    // Bit per PlayerClass; the Knight is always there
        int actsUnlocked = 1;          // Acts you may start a run in (1 = only the first)
        bool seenPrologue = false;     // Plays automatically on first launch
        std::uint32_t codexMask = 0u;  // Bit per unlocked Codex entry (0..9)
        std::uint32_t fusionMask = 0u; // Bit per fusion made at least once (kFusions order): the Codex

        int descentUnlocked = 0; // The highest descent level that may be chosen
        int bestDescent = -1;    // The highest one won (-1: none)

        bool classUnlocked(PlayerClass c) const { return (classes >> unsigned(c)) & 1u; }
        bool hasCodex(int id) const { return id >= 0 && id < 32 && ((codexMask >> unsigned(id)) & 1u) != 0; }
        bool unlockCodex(int id) {
            if (id < 0 || id >= 32 || hasCodex(id)) return false;
            codexMask |= 1u << unsigned(id);
            return true;
        }
        bool knowsFusion(int index) const { return (fusionMask >> unsigned(index)) & 1u; }
        int codexCount() const {
            int n = 0;
            for (int i = 0; i < 32; ++i)
                if ((codexMask >> unsigned(i)) & 1u) ++n;
            return n;
        }
        // How each class is unlocked (for the class screen)
        static const char* unlockHint(PlayerClass c);
        // Records a defeated boss at `depth`; returns the classes newly unlocked (bits) – acts unlock too
        std::uint32_t onBossDefeated(int depth);
        void onDepthReached(int depth);
        // Winning on a level opens the next; true when it did
        bool onVictory(int descent);

        mge::json::Value toJson() const;
        static bool fromJson(const mge::json::Value& value, Progress& out);
        bool save(const std::filesystem::path& file) const;
        // Missing or unreadable file → false (out untouched)
        static bool load(const std::filesystem::path& file, Progress& out, std::string* error = nullptr);
        // Seed of the next run, derived from the run counter (deterministic, different every run)
        std::uint32_t nextRunSeed() const;
    };

    inline constexpr int kProgressVersion = 5;

} // namespace hd
