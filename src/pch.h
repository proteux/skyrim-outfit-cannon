#pragma once

#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"

#include <Windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <format>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#ifdef interface
#    undef interface
#endif
#ifdef GetObject
#    undef GetObject
#endif

#include <nlohmann/json.hpp>
#include <spdlog/sinks/basic_file_sink.h>

#include "SKSEMenuFramework.h"

using namespace std::literals;

namespace logger = SKSE::log;
