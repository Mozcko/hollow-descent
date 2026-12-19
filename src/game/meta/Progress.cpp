#include "game/meta/Progress.h"

#include <mge/core/Random.h>
#include <mge/core/serial/SaveFile.h>

#include <algorithm>

namespace hd {

    const char* Progress::unlockHint(PlayerClass c) {
        switch (c) {
        case PlayerClass::Knight: return "";
        case PlayerClass::Barbarian: return "Defeat the Warden of the Barracks of the Pact";
        case PlayerClass::Rogue: return "Reach depth 5";
        case PlayerClass::Mage: return "Defeat the Warden of the Containment Galleries";
        default: return "";
        }
    }

    // Unlocks earned by beating a boss (the next act, classes); returns what was new
    std::uint32_t Progress::onBossDefeated(int depth) {
        const std::uint32_t before = classes;
        if (isLastFloorOfAct(depth)) {
            const int act = actOf(depth);
            actsUnlocked = std::min(kStartingActs, std::max(actsUnlocked, act + 2));
            if (act == 0) classes |= 1u << unsigned(PlayerClass::Barbarian);
            if (act == 1) classes |= 1u << unsigned(PlayerClass::Mage);
        }
        return classes & ~before;
    }

    // Remembers the deepest floor reached
    void Progress::onDepthReached(int depth) {
        bestDepth = std::max(bestDepth, depth);
        if (depth >= 5) classes |= 1u << unsigned(PlayerClass::Rogue);
    }

    mge::json::Value Progress::toJson() const {
        mge::json::Value::Object o;
        o["runs"] = runs;
        o["victories"] = victories;
        o["bestDepth"] = bestDepth;
        o["totalKills"] = totalKills;
        o["classes"] = int(classes);
        o["actsUnlocked"] = actsUnlocked;
        return o;
    }

    bool Progress::fromJson(const mge::json::Value& value, Progress& out) {
        if (!value.isObject() || !value["runs"].isNumber()) return false;
        Progress p;
        p.runs = value.integer("runs");
        p.victories = value.integer("victories");
        p.bestDepth = value.integer("bestDepth");
        p.totalKills = value.integer("totalKills");
        p.classes = std::uint32_t(value.integer("classes")) | 1u;
        p.actsUnlocked = std::clamp(value.integer("actsUnlocked"), 1, kStartingActs);
        out = p;
        return true;
    }

    bool Progress::save(const std::filesystem::path& file) const {
        return mge::writeSaveFile(file, toJson(), kProgressVersion);
    }

    // Reads the save, upgrading older versions (SaveMigration)
    bool Progress::load(const std::filesystem::path& file, Progress& out, std::string* error) {
        // Version 1 saves (with the old soul echo) still carry the records
        const mge::SaveMigration fromV1{1, [](mge::json::Value& v) {
                                            v.object().erase("echo");
                                            v.object()["classes"] = 1;
                                            v.object()["actsUnlocked"] = 1;
                                            return true;
                                        }};
        const mge::SaveReadResult read = mge::readSaveFile(file, kProgressVersion, {fromV1});
        if (!read) {
            if (error) *error = read.error;
            return false;
        }
        if (!fromJson(*read.data, out)) {
            if (error) *error = "not a Hollow Descent save";
            return false;
        }
        return true;
    }

    // A new seed for every run
    std::uint32_t Progress::nextRunSeed() const {
        return mge::hash2i(runs, bestDepth, 0x401107u);
    }

} // namespace hd
