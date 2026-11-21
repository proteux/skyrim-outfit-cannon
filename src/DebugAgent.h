#pragma once

#include <chrono>
#include <cstdio>
#include <format>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>

namespace outfitcannon::debug {
    // #region agent log
    inline void AgentLog(std::string_view hypothesisId, std::string_view location, std::string_view message,
                         std::string_view dataJson = "{}") {
        static std::mutex mu;
        std::scoped_lock lock(mu);
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
        std::ofstream out(R"(m:\Repositories\personal (github)\skyrim-outfit-cannon\.cursor\debug-f95fbb.log)",
                          std::ios::app);
        if (!out) {
            return;
        }
        out << std::format(
            "{{\"sessionId\":\"f95fbb\",\"hypothesisId\":\"{}\",\"location\":\"{}\",\"message\":\"{}\","
            "\"data\":{},\"timestamp\":{}}}\n",
            hypothesisId, location, message, dataJson, ms);
    }
    // #endregion
}
