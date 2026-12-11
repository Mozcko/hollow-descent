#pragma once

#include <mge/core/Json.h>

#include <cstdint>
#include <filesystem>
#include <string>

// What survives between runs (a roguelike's meta save): records, and the echo – the souls you held when you
// died, waiting on the floor where you fell. Reach that depth in the next run to take them back; die before
// that and they are gone.
namespace hd {

    struct Echo {
        int depth = 0; // 0 = none
        int souls = 0;
        bool active() const { return depth > 0 && souls > 0; }
    };

    struct Progress {
        int runs = 0;
        int victories = 0;
        int bestDepth = 0;
        int totalKills = 0;
        Echo echo;

        mge::json::Value toJson() const;
        static bool fromJson(const mge::json::Value& value, Progress& out);
        bool save(const std::filesystem::path& file) const;
        // Missing or unreadable file → false (out untouched); a bad file is logged by the save layer
        static bool load(const std::filesystem::path& file, Progress& out, std::string* error = nullptr);
        // Seed of the next run, derived from the run counter (deterministic, different every run)
        std::uint32_t nextRunSeed() const;
    };

    inline constexpr int kProgressVersion = 1;

} // namespace hd
