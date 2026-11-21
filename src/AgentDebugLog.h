#pragma once

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

// #region agent log
namespace outfitcannon::agentlog {
    inline void Write(const char* hypothesisId, const char* location, const char* message,
                      const std::string& dataJson) {
        namespace fs = std::filesystem;
        const auto path =
            fs::path(R"(m:\Repositories\personal (github)\skyrim-outfit-cannon\.cursor\debug-520975.log)");
        std::error_code ec;
        fs::create_directories(path.parent_path(), ec);
        std::ofstream out(path, std::ios::app);
        if (!out) {
            return;
        }
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
        out << "{\"sessionId\":\"520975\",\"runId\":\"post-fix\",\"hypothesisId\":\"" << hypothesisId
            << "\",\"location\":\"" << location << "\",\"message\":\"" << message << "\",\"data\":" << dataJson
            << ",\"timestamp\":" << ms << "}\n";
    }
}
// #endregion
