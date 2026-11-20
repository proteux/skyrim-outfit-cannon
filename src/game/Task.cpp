#include "game/Task.h"

namespace outfitcannon::game {
    void RunOnGame(std::function<void()> fn) {
        auto task = SKSE::GetTaskInterface();
        if (!task || !fn) {
            return;
        }
        task->AddTask([fn = std::move(fn)] { fn(); });
    }
}
