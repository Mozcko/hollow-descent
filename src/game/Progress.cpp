#include "game/Progress.h"

#include <mge/core/Random.h>
#include <mge/core/serial/SaveFile.h>

namespace hd {

    mge::json::Value Progress::toJson() const {
        mge::json::Value::Object o;
        o["runs"] = runs;
        o["victories"] = victories;
        o["bestDepth"] = bestDepth;
        o["totalKills"] = totalKills;
        mge::json::Value::Object e;
        e["depth"] = echo.depth;
        e["souls"] = echo.souls;
        o["echo"] = std::move(e);
        return o;
    }

    bool Progress::fromJson(const mge::json::Value& value, Progress& out) {
        if (!value.isObject() || !value["runs"].isNumber()) return false;
        Progress p;
        p.runs = value.integer("runs");
        p.victories = value.integer("victories");
        p.bestDepth = value.integer("bestDepth");
        p.totalKills = value.integer("totalKills");
        p.echo.depth = value["echo"].integer("depth");
        p.echo.souls = value["echo"].integer("souls");
        out = p;
        return true;
    }

    bool Progress::save(const std::filesystem::path& file) const {
        return mge::writeSaveFile(file, toJson(), kProgressVersion);
    }

    bool Progress::load(const std::filesystem::path& file, Progress& out, std::string* error) {
        const mge::SaveReadResult read = mge::readSaveFile(file, kProgressVersion);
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

    std::uint32_t Progress::nextRunSeed() const {
        return mge::hash2i(runs, bestDepth, 0x401107u);
    }

} // namespace hd
