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
    // False for animals and creatures.
    bool CanWearOutfit(RE::Actor* actor);
    // House / Hylios mannequin (base FormID, Manakin race, or MannequinActivatorSCRIPT).
    bool IsHouseMannequin(RE::Actor* actor);
    // Nearest house / Hylios mannequin near a ref (activate trig, etc.).
    RE::Actor* FindNearbyMannequin(RE::TESObjectREFR* center, float radius = 512.0f);
    // Camera look-cone pick for Self spells past crosshair range (~units; 4096 ≈ 192 ft).
    RE::Actor* LookPickActor(float maxDistance = 4096.0f);
}
