#pragma once

#include <functional>

namespace outfitcannon::game {
    void RunOnGame(std::function<void()> fn);
}
