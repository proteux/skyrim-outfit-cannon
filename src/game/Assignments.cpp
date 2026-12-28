#include "game/Assignments.h"

#include "Debug.h"
#include "game/Nff.h"
#include "game/PlayerItems.h"
#include "game/PreviewStage.h"
#include "game/Targets.h"
#include "game/Task.h"

#include <thread>

namespace outfitcannon::game {
    namespace {
        constexpr std::uint32_t kUniqueId = 'OCAN';
        constexpr std::uint32_t kRecord = 'ASGN';
        constexpr std::uint32_t kRecordVersion = 1;
        constexpr std::uint32_t kCopiesRecord = 'COPY';  // preview clones; older versions skip it
        constexpr std::uint32_t kCopiesVersion = 1;

        // The engine can re-dress an NPC some time after their 3D attaches; check again to catch a late one.
        constexpr auto kFirstCheck = std::chrono::milliseconds{ 500 };
        constexpr auto kSecondCheck = std::chrono::milliseconds{ 2000 };

        const char* NameOf(RE::Actor* actor) {
            const char* name = actor ? actor->GetDisplayFullName() : nullptr;
            return name && *name ? name : "?";
        }

        void SaveCopies(SKSE::SerializationInterface* io) {
            const auto words = PreviewStage::Get().LedgerWords();
            if (!words.empty() && !io->WriteRecord(kCopiesRecord, kCopiesVersion, words.data(),
                                                   static_cast<std::uint32_t>(words.size() * sizeof(words[0])))) {
                logger::error("Could not write the preview clone list to the co-save");
            }
        }

        void LoadCopies(SKSE::SerializationInterface* io, std::uint32_t length) {
            if (length > model::CopyLedger::kMax * sizeof(model::CopyRecord)) {
                logger::error("Preview clone list rejected ({} bytes)", length);
                return;
            }
            std::vector<std::uint32_t> words(length / sizeof(std::uint32_t));
            const auto bytes = static_cast<std::uint32_t>(words.size() * sizeof(std::uint32_t));
            if (bytes == 0 || io->ReadRecordData(words.data(), bytes) != bytes) {
                return;
            }
            // The load order may have changed. An NPC whose mod is gone becomes 0, and its record is dropped.
            for (auto& id : words) {
                RE::FormID now = 0;
                id = io->ResolveFormID(id, now) ? now : 0;
            }
            PreviewStage::Get().LoadLedger(words);
        }

        class LoadedSink : public RE::BSTEventSink<RE::TESObjectLoadedEvent> {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent* event,
                                                  RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override {
                if (event && event->loaded) {
                    Assignments::Get().OnActorLoaded(event->formID);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
    }

    Assignments& Assignments::Get() {
        static Assignments a;
        return a;
    }

    void Assignments::RegisterSerialization() {
        auto* io = SKSE::GetSerializationInterface();
        if (!io) {
            logger::error("No SKSE serialization; NPC outfits will not be remembered");
            return;
        }
        io->SetUniqueID(kUniqueId);
        io->SetSaveCallback(OnSave);
        io->SetLoadCallback(OnLoad);
        io->SetRevertCallback(OnRevert);
        io->SetFormDeleteCallback(OnFormDelete);
    }

    void Assignments::RegisterEvents() {
        static LoadedSink sink;
        if (auto* events = RE::ScriptEventSourceHolder::GetSingleton()) {
            events->AddEventSink<RE::TESObjectLoadedEvent>(&sink);
        }
    }

    void Assignments::OnSave(SKSE::SerializationInterface* io) {
        SaveCopies(io);
        auto& self = Get();
        std::scoped_lock lock(self.lock_);
        const auto text = model::SerializeAssignments(self.state_);
        if (!io->WriteRecord(kRecord, kRecordVersion, text.data(), static_cast<std::uint32_t>(text.size()))) {
            logger::error("Could not write {} outfit assignment(s) to the co-save", self.state_.actors.size());
        }
    }

    void Assignments::OnLoad(SKSE::SerializationInterface* io) {
        auto& self = Get();
        std::uint32_t type = 0;
        std::uint32_t version = 0;
        std::uint32_t length = 0;
        while (io->GetNextRecordInfo(type, version, length)) {
            if (type == kCopiesRecord && version == kCopiesVersion) {
                LoadCopies(io, length);
                continue;
            }
            if (type != kRecord || version != kRecordVersion) {
                logger::warn("Skipping unknown co-save record {:08X} v{}", type, version);
                continue;
            }
            std::string text(length, '\0');
            text.resize(io->ReadRecordData(text.data(), length));
            model::AssignmentState saved;
            std::string err;
            if (!model::ParseAssignments(text, saved, err)) {
                logger::error("Could not read outfit assignments: {}", err);
                continue;
            }
            model::AssignmentState resolved;
            resolved.legacyImported = saved.legacyImported;
            for (auto& [oldId, a] : saved.actors) {
                RE::FormID id = 0;
                if (io->ResolveFormID(oldId, id)) {
                    resolved.actors[id] = std::move(a);
                } else {
                    logger::warn("Assignment {:08X}: plugin no longer loaded, dropped", oldId);
                }
            }
            for (auto& [oldId, pieces] : saved.given) {
                if (RE::FormID id = 0; io->ResolveFormID(oldId, id)) {
                    resolved.given[id] = std::move(pieces);
                }
            }
            std::scoped_lock lock(self.lock_);
            self.state_ = std::move(resolved);
            logger::info("Loaded {} outfit assignment(s)", self.state_.actors.size());
        }
    }

    void Assignments::OnRevert(SKSE::SerializationInterface*) {
        PreviewStage::Get().Revert();
        auto& self = Get();
        ++self.generation_;
        std::scoped_lock lock(self.lock_);
        self.state_ = {};
        self.giving_.clear();
    }

    void Assignments::OnFormDelete(RE::VMHandle handle) {
        // Temp IDs get reused; a later stranger must not inherit the outfit.
        const auto id = static_cast<RE::FormID>(handle & 0xFFFFFFFFu);
        if ((id >> 24) == 0xFF) {
            Get().Forget(id);
            std::scoped_lock lock(Get().lock_);
            Get().state_.given.erase(id);
        }
    }

    void Assignments::OnNewGame() {
        // Old global files belong to existing characters.
        std::scoped_lock lock(lock_);
        state_ = {};
        state_.legacyImported = true;
    }

    void Assignments::OnGameLoaded(const std::filesystem::path& dataDir) {
        std::vector<RE::FormID> ids;
        {
            std::scoped_lock lock(lock_);
            if (!state_.legacyImported) {
                state_.legacyImported = true;
                for (auto& [id, slots] : model::ReadLegacyAssignments(dataDir)) {
                    // Non-persistent NPCs in unloaded cells have no form yet, so only reject a wrong type.
                    auto* form = RE::TESForm::LookupByID(id);
                    auto* actor = form ? form->As<RE::Actor>() : nullptr;
                    if (form && !actor) {
                        logger::warn("Legacy import {:08X}: not an NPC in this load order, skipped", id);
                        continue;
                    }
                    if (state_.actors.try_emplace(id, model::Assignment{ std::move(slots), {} }).second) {
                        logger::info("Legacy import {:08X} {}", id, actor ? NameOf(actor) : "(not loaded yet)");
                    }
                }
            }
            for (const auto& [id, a] : state_.actors) {
                ids.push_back(id);
            }
        }
        Queue(std::move(ids));
    }

    void Assignments::Assign(RE::Actor* actor, const OutfitMap& outfit) {
        if (!actor) {
            return;
        }
        const auto id = actor->GetFormID();
        std::unordered_set<std::string> keep;
        for (const auto& [ck, ref] : outfit) {
            if (!ref.empty() && keep.insert(ref.key()).second) {
                GivePiece(actor, Session::Get().ResolveArmor(ref), actor);
            }
        }
        const auto added = Session::Get().DressActor(actor, outfit);
        std::vector<model::FormRef> unused;
        {
            std::scoped_lock lock(lock_);
            auto& a = state_.actors[id];
            a.slots = outfit;
            model::MergeRefs(a.added, added);
            if (const auto it = state_.given.find(id); it != state_.given.end()) {
                for (const auto& ref : it->second) {
                    if (!keep.contains(ref.key())) {
                        unused.push_back(ref);
                    }
                }
            }
        }
        for (const auto& ref : unused) {
            ReturnPiece(actor, Session::Get().ResolveArmor(ref));
        }
    }

    void Assignments::BeginGiving(RE::FormID target, const std::unordered_set<std::string>& keys) {
        if (!keys.empty()) {
            std::scoped_lock lock(lock_);
            giving_[target].insert(keys.begin(), keys.end());
        }
    }

    std::unordered_set<std::string> Assignments::EndGiving(RE::FormID target) {
        std::scoped_lock lock(lock_);
        auto node = giving_.extract(target);
        return node ? std::move(node.mapped()) : std::unordered_set<std::string>{};
    }

    bool Assignments::GivePiece(RE::Actor* target, RE::TESObjectARMO* armor, RE::TESObjectREFR* dest, bool force) {
        if (!target || !armor || !dest) {
            return false;
        }
        const auto id = target->GetFormID();
        const auto ref = Session::Get().RefOf(armor);
        {
            std::scoped_lock lock(lock_);
            const auto it = giving_.find(id);
            const bool listed = it != giving_.end() && it->second.erase(ref.key()) > 0;
            if (!listed && !force) {
                return false;
            }
        }
        if (!GiveFromPlayer(armor, dest)) {
            logger::warn("{} is no longer in the player's inventory, using a copy", ref.key());
            return false;
        }
        // An NFF chest is the player's to open, so only items on the NPC need remembering.
        if (dest == target) {
            std::scoped_lock lock(lock_);
            state_.given[id].push_back(ref);
        }
        return true;
    }

    bool Assignments::ReturnPiece(RE::Actor* target, RE::TESObjectARMO* armor) {
        if (!target || !armor) {
            return false;
        }
        const auto ref = Session::Get().RefOf(armor);
        std::size_t count = 0;
        {
            std::scoped_lock lock(lock_);
            const auto it = state_.given.find(target->GetFormID());
            if (it == state_.given.end()) {
                return false;
            }
            count = std::erase(it->second, ref);
            if (it->second.empty()) {
                state_.given.erase(it);
            }
        }
        bool returned = false;
        while (count-- > 0 && ReturnToPlayer(armor, target)) {
            returned = true;
        }
        return returned;
    }

    bool Assignments::Release(RE::Actor* actor) {
        if (!actor) {
            return false;
        }
        model::Assignment a;
        std::vector<model::FormRef> given;
        {
            std::scoped_lock lock(lock_);
            const auto it = state_.actors.find(actor->GetFormID());
            if (it == state_.actors.end()) {
                return false;
            }
            a = std::move(it->second);
            state_.actors.erase(it);
            if (auto node = state_.given.extract(actor->GetFormID())) {
                given = std::move(node.mapped());
            }
        }
        Session::Get().RestoreDefaultOutfit(actor, a.slots, a.added, given);
        logger::info("Released {} ({:08X}), {} added piece(s) to remove, {} to return", NameOf(actor),
                     actor->GetFormID(), a.added.size(), given.size());
        return true;
    }

    void Assignments::Forget(RE::FormID id) {
        std::scoped_lock lock(lock_);
        state_.actors.erase(id);
    }

    bool Assignments::Has(RE::FormID id) const {
        std::scoped_lock lock(lock_);
        return state_.actors.contains(id);
    }

    void Assignments::OnActorLoaded(RE::FormID id) {
        if (Has(id)) {
            Queue({ id });
        }
    }

    void Assignments::Queue(std::vector<RE::FormID> ids) {
        if (ids.empty()) {
            return;
        }
        std::thread([this, ids = std::move(ids), gen = generation_.load()] {
            const auto check = [&](const char* reason) {
                RunOnGame([this, ids, gen, reason] {
                    if (gen != generation_) {
                        return;
                    }
                    for (const auto id : ids) {
                        Reapply(id, reason);
                    }
                });
            };
            std::this_thread::sleep_for(kFirstCheck);
            check("after load");
            std::this_thread::sleep_for(kSecondCheck);
            check("on second check");
        }).detach();
    }

    void Assignments::Reapply(RE::FormID id, const char* reason) {
        if (!enabled_) {
            return;
        }
        OutfitMap want;
        {
            std::scoped_lock lock(lock_);
            const auto it = state_.actors.find(id);
            if (it == state_.actors.end()) {
                return;
            }
            want = it->second.slots;
        }
        auto* actor = ActorById(id);
        if (!actor || !actor->Is3DLoaded()) {
            return;  // the loaded event brings us back
        }
        // NFF owns its followers' outfits; the editor owns whoever it has open.
        if (actor->IsPlayerRef() || actor->IsDead() || Session::Get().targetId() == id ||
            PreviewStage::Get().IsAnyCopy(actor) || IsNffOutfitEligible(actor) || IsHouseMannequin(actor)) {
            OC_DEBUG("Reapply {:08X} {}: skipped", id, NameOf(actor));
            return;
        }
        const auto added = Session::Get().RedressIfChanged(actor, want);
        if (!added) {
            OC_DEBUG("Reapply {:08X} {}: nothing to do", id, NameOf(actor));
            return;
        }
        logger::info("Reapplied outfit to {} ({:08X}) {}, {} piece(s) re-added", NameOf(actor), id, reason,
                     added->size());
        std::scoped_lock lock(lock_);
        if (const auto it = state_.actors.find(id); it != state_.actors.end()) {
            model::MergeRefs(it->second.added, *added);
        }
    }
}
