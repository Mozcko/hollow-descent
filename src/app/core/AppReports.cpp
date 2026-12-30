// What a tester can send when something goes wrong: a log of the last session (log.txt) and the engine's
// crash reports, both in the player's folder. Nothing leaves the computer by itself
#include "app/core/App.h"

#include <mge/core/CrashReport.h>

#include <iostream>

namespace hd::app {

    void HollowDescentApp::startReports(const std::filesystem::path& folder) {
        std::error_code error;
        std::filesystem::create_directories(folder, error);
        std::filesystem::rename(folder / "log.txt", folder / "log_previous.txt", error); // Kept once
        static std::ofstream file;
        file.open(folder / "log.txt");
        if (file)
            mge::Log::setSink([](const mge::LogRecord& r) { // Runs under the log's mutex
                char head[48];
                std::snprintf(head, sizeof head, "[%9.3f] [%-5s] [", r.seconds, mge::Log::levelName(r.level));
                for (std::ostream* out : {static_cast<std::ostream*>(&file), &std::clog})
                    *out << head << r.category << "] " << r.message << '\n';
                file.flush(); // A crash loses nothing
            });
        m_crashFolder = folder / "crashes";
        mge::installCrashReports({m_crashFolder, std::string("Hollow Descent ") + HD_VERSION});
        MGE_LOG_INFO("Game", "Hollow Descent ", HD_VERSION);
        // One since the last time it was told
        const std::vector<std::filesystem::path> reports = mge::findCrashReports(m_crashFolder);
        if (reports.empty()) return;
        const std::string newest = reports.front().filename().string();
        std::string told;
        std::ifstream(m_crashFolder / "told.txt") >> told;
        if (told == newest) return;
        std::ofstream(m_crashFolder / "told.txt") << newest;
        m_crashNotice = "It closed by itself last time. The report: " + reports.front().string();
    }

    // What helps to repeat a crash, in its report
    void HollowDescentApp::noteRun() {
        if (!m_game) return;
        mge::setCrashNote("seed", std::to_string(m_game->seed()));
        mge::setCrashNote("depth", std::to_string(m_game->depth()));
        mge::setCrashNote("class", hd::classDef(m_game->player().playerClass()).name);
        mge::setCrashNote("descent", std::to_string(m_game->descent()));
    }

} // namespace hd::app
