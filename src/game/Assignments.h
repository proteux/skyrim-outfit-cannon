#pragma once

#include "game/Session.h"
#include "model/Assignment.h"

#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>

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

        // Pieces a save in progress should take from the player (FormRef keys). End returns the ones not taken.
        void BeginGiving(RE::FormID target, const std::unordered_set<std::string>& keys);
        std::unordered_set<std::string> EndGiving(RE::FormID target);
        // Move the player's item to `dest` (the target, or its NFF chest) if BeginGiving listed it or `force` is set.
        // False = nothing moved, so the caller has to add a copy. Game thread.
        bool GivePiece(RE::Actor* target, RE::TESObjectARMO* armor, RE::TESObjectREFR* dest, bool force = false);
        // Hand every copy of this piece the player gave them back. False if none was. Game thread.
        bool ReturnPiece(RE::Actor* target, RE::TESObjectARMO* armor);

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
        std::unordered_map<RE::FormID, std::unordered_set<std::string>> giving_;
        std::atomic<std::uint32_t> generation_{ 0 };  // bumped per load so queued work from the old game dies
        std::atomic<bool> enabled_{ true };
    };
}
