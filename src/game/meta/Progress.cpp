#include "game/meta/Progress.h"

#include "game/core/Risk.h"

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

    bool Progress::onVictory(int descent) {
        ++victories;
        bestDescent = std::max(bestDescent, descent);
        const int before = descentUnlocked;
        descentUnlocked = std::min(kDescentLevels, std::max(descentUnlocked, descent + 1));
        return descentUnlocked > before;
    }

    mge::json::Value Progress::toJson() const {
        mge::json::Value::Object o;
        o["runs"] = runs;
        o["victories"] = victories;
        o["bestDepth"] = bestDepth;
        o["totalKills"] = totalKills;
        o["classes"] = int(classes);
        o["actsUnlocked"] = actsUnlocked;
        o["seenPrologue"] = seenPrologue;
        o["codexMask"] = int(codexMask);
        o["fusionMask"] = int(fusionMask);
        o["descentUnlocked"] = descentUnlocked;
        o["bestDescent"] = bestDescent;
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
        p.seenPrologue = value["seenPrologue"].isBool() ? value["seenPrologue"].asBool() : (p.runs > 0);
        p.codexMask = value["codexMask"].isNumber() ? std::uint32_t(value.integer("codexMask")) : 0u;
        p.fusionMask = value["fusionMask"].isNumber() ? std::uint32_t(value.integer("fusionMask")) : 0u;
        if (value["descentUnlocked"].isNumber())
            p.descentUnlocked = std::clamp(value.integer("descentUnlocked"), 0, kDescentLevels);
        if (value["bestDescent"].isNumber())
            p.bestDescent = std::clamp(value.integer("bestDescent"), -1, kDescentLevels);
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
        const mge::SaveMigration fromV2{2, [](mge::json::Value& v) {
                                            v.object()["seenPrologue"] = v.integer("runs") > 0;
                                            v.object()["codexMask"] = 0;
                                            return true;
                                        }};
        const mge::SaveMigration fromV3{3, [](mge::json::Value& v) {
                                            v.object()["fusionMask"] = 0;
                                            return true;
                                        }};
        // Whoever had won before the levels existed has the first one open
        const mge::SaveMigration fromV4{4, [](mge::json::Value& v) {
                                            const bool won = v.integer("victories") > 0;
                                            v.object()["descentUnlocked"] = won ? 1 : 0;
                                            v.object()["bestDescent"] = won ? 0 : -1;
                                            return true;
                                        }};
        const mge::SaveReadResult read =
            mge::readSaveFile(file, kProgressVersion, {fromV1, fromV2, fromV3, fromV4});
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
