#pragma once

#include "game/Session.h"
#include "model/Assignment.h"

#include <filesystem>
#include <mutex>

namespace outfitcannon::game {
    // Outfits applied straight to an NPC (not NFF, not mannequins). Stored in the SKSE co-save and
    // put back whenever the NPC's 3D loads, because the engine re-dresses them in their default outfit.
    class Assignments {
    public:
        static Assignments& Get();

        void RegisterSerialization();  // SKSEPluginLoad
        void RegisterEvents();         // kDataLoaded
        void OnGameLoaded(const std::filesystem::path& dataDir);
        void OnNewGame();

        // Dress the NPC and remember the outfit. Game thread.
        void Assign(RE::Actor* actor, const OutfitMap& outfit);
        // Forget the outfit, remove what we added, put the default outfit back on. Game thread.
        bool Release(RE::Actor* actor);
        void Forget(RE::FormID id);
        bool Has(RE::FormID id) const;

        // MCM "Mod active": off stops re-dressing but keeps the assignments.
        void SetEnabled(bool on) { enabled_ = on; }

        void OnActorLoaded(RE::FormID id);

    private:
        static void OnSave(SKSE::SerializationInterface* io);
        static void OnLoad(SKSE::SerializationInterface* io);
        static void OnRevert(SKSE::SerializationInterface* io);
        static void OnFormDelete(RE::VMHandle handle);

        void Queue(std::vector<RE::FormID> ids);
        void Reapply(RE::FormID id, const char* reason);

        mutable std::mutex lock_;
        model::AssignmentState state_;
        std::atomic<std::uint32_t> generation_{ 0 };  // bumped per load so queued work from the old game dies
        std::atomic<bool> enabled_{ true };
    };
}
