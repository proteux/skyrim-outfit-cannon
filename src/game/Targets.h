#pragma once

#include <optional>
#include <string>
#include <vector>

namespace outfitcannon::game {
    struct ActorInfo {
        RE::FormID id = 0;
        std::string name;
        float distance = 0.0f;
        bool player = false;
        bool female = false;
    };

    std::optional<ActorInfo> CrosshairActor();
    std::vector<ActorInfo> NearbyActors(float radius = 2048.0f);
    RE::Actor* ActorById(RE::FormID id);
}
