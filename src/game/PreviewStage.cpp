#include "game/PreviewStage.h"

#include "Debug.h"
#include "game/BodySync.h"
#include "game/Papyrus.h"

#include <cmath>
#include <thread>

namespace outfitcannon::game {
    namespace {
        constexpr float kPi = std::numbers::pi_v<float>;
        constexpr float kBodyFill = 0.85F;
        // Slightly above mid-body so the default frame sits a bit higher.
        constexpr float kBodyMiddle = 0.55F;
        constexpr float kMaxOccluderSize = 2.5F;
        constexpr float kMinPitch = -0.25F;
        constexpr float kMaxPitch = 1.3F;
        constexpr float kOrbitPerScreen = kPi;
        constexpr float kPitchPerScreen = kPi * 0.75F;
        constexpr float kEaseRate = 12.0F;
        constexpr float kMinZoom = 0.35F;
        constexpr float kMaxZoom = 1.5F;
        constexpr float kZoomStep = 0.08F;
        constexpr std::int64_t kDeletedCopyMs = 5000;
        constexpr std::int64_t kDisabledCopyDeleteMs = 1000;
        constexpr auto kOrphanPumpInterval = std::chrono::seconds{3};
        // Menu pause delays 3D attach; wait before giving up on the clone.
        constexpr auto kCopy3DTimeout = std::chrono::seconds{5};
        // Forcing a load the frame the clone spawns can race the engine's own background load and crash.
        constexpr auto kForce3DDelay = std::chrono::seconds{1};
        // OBody often assigns presets shortly after a new temp actor loads — re-sync once past that window.
        constexpr auto kBodyResyncDelay = std::chrono::milliseconds{400};
        // Persists on the ref so Cancel/menu-close leaks can be swept after load.
        constexpr const char* kCloneKey = "oc_preview_clone";

        // After a delete, how many orphan pumps check that the save still knows about it.
        constexpr int kMarkChecks = 5;

        std::int64_t NowMs() {
            return std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now().time_since_epoch())
                .count();
        }

        float ActorHeight(RE::Actor* actor) {
            const float height = actor->GetHeight();
            return height > 10.0F ? height : 128.0F;
        }

        struct FOV {
            float tanHalfWidth = 0.9F;
            float tanHalfHeight = 0.55F;
        };

        FOV FieldOfView() {
            FOV fov;
            if (auto* niCamera = RE::Main::WorldRootCamera()) {
                const auto& frustum = niCamera->GetRuntimeData2().viewFrustum;
                if (frustum.fRight > 0.0F) {
                    fov.tanHalfWidth = frustum.fRight;
                }
                if (frustum.fTop > 0.0F) {
                    fov.tanHalfHeight = frustum.fTop;
                }
            }
            return fov;
        }

        RE::FreeCameraState* GetActiveFreeCameraState(RE::PlayerCamera* camera) {
            if (!camera || REL::Module::IsVR() || !camera->IsInFreeCameraMode()) {
                return nullptr;
            }
            return static_cast<RE::FreeCameraState*>(camera->currentState.get());
        }

        RE::ThirdPersonState* GetActiveThirdPersonState(RE::PlayerCamera* camera) {
            if (!camera || !camera->currentState) {
                return nullptr;
            }
            const auto state = camera->currentState->id;
            if (state != RE::CameraState::kThirdPerson && state != RE::CameraState::kMount) {
                return nullptr;
            }
            return static_cast<RE::ThirdPersonState*>(camera->currentState.get());
        }

        void ToggleFreeCamera(RE::PlayerCamera* camera) {
            auto& mainData = RE::Main::GetSingleton()->GetRuntimeData();
            const bool frozen = mainData.freezeTime;
            camera->ToggleFreeCameraMode(false);
            mainData.freezeTime = frozen;
        }

        RE::NiPoint3 Direction(float yaw, float pitch) {
            return {std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch), -std::sin(pitch)};
        }

        template <class OnHit>
        void ForEachHit(RE::bhkWorld* world, RE::NiPoint3 from, const RE::NiPoint3& to, OnHit&& onHit) {
            const float scale = RE::bhkWorld::GetWorldScale();
            for (int i = 0; i < 8; ++i) {
                const auto segment = to - from;
                const float length = segment.Length();
                if (length < 1.0F) {
                    return;
                }
                RE::bhkPickData pick{};
                pick.rayInput.from = RE::hkVector4{from * scale};
                pick.rayInput.to = RE::hkVector4{to * scale};
                pick.rayInput.filterInfo.SetCollisionLayer(RE::COL_LAYER::kLOS);
                world->PickObject(pick);
                if (!pick.rayOutput.HasHit()) {
                    return;
                }
                const auto* collidable = pick.rayOutput.rootCollidable;
                if (!onHit(collidable ? RE::TESHavokUtilities::FindCollidableRef(*collidable) : nullptr)) {
                    return;
                }
                from = from + segment * pick.rayOutput.hitFraction + segment * (4.0F / length);
            }
        }

        bool IsClear(RE::bhkWorld* world, const RE::NiPoint3& from, const RE::NiPoint3& to) {
            bool clear = true;
            ForEachHit(world, from, to, [&](RE::TESObjectREFR* ref) {
                if (ref && ref->As<RE::Actor>()) {
                    return true;
                }
                clear = false;
                return false;
            });
            return clear;
        }

        bool IsInPlayersSpace(const RE::Actor* actor, const RE::PlayerCharacter* player) {
            const auto* worldspace = actor->GetWorldspace();
            if (worldspace != player->GetWorldspace()) {
                return false;
            }
            return worldspace || actor->GetParentCell() == player->GetParentCell();
        }

        RE::TESNPC* PermanentNPC(RE::TESActorBase* base) {
            auto* npc = base ? base->As<RE::TESNPC>() : nullptr;
            return npc && !npc->IsDynamicForm() ? npc : nullptr;
        }

        // An NPC made from a leveled list (mannequins with Hylios Female Mannequins, most bandits) has a base the
        // game made up when it loaded them. That one isn't saved, so a clone of it that got into a save crashed
        // the game on load. Use the record that decides their looks instead. Null = there is none.
        RE::TESNPC* SpawnBaseFor(RE::Actor* target) {
            auto* base = target->GetActorBase();
            if (!base || !base->IsDynamicForm()) {
                return base;
            }
            const auto* leveled = target->extraList.GetByType<RE::ExtraLeveledCreature>();
            if (!leveled) {
                return nullptr;
            }
            auto* original = PermanentNPC(leveled->originalBase);
            auto* rolled = PermanentNPC(leveled->templateBase);
            const bool ownLooks =
                original && !original->actorData.templateUseFlags.any(RE::ACTOR_BASE_DATA::TEMPLATE_USE_FLAG::kTraits);
            return rolled && !ownLooks ? rolled : original;
        }

        // The record an actor was spawned from, also when the game gave them a made-up base since. 0 = unknown.
        RE::FormID SpawnedFrom(RE::Actor* actor) {
            auto* base = actor->GetActorBase();
            if (base && base->IsDynamicForm()) {
                const auto* leveled = actor->extraList.GetByType<RE::ExtraLeveledCreature>();
                base = leveled ? PermanentNPC(leveled->originalBase) : nullptr;
            }
            return base ? base->GetFormID() : 0;
        }

        // Deleting an actor the engine still moves crashes in its movement controller.
        bool StillProcessed(const RE::Actor* actor) {
            auto* lists = RE::ProcessLists::GetSingleton();
            if (!lists) {
                return false;
            }
            const auto holds = [actor](const RE::BSTArray<RE::ActorHandle>& handles) {
                return std::ranges::any_of(handles, [actor](const auto& h) { return h.get().get() == actor; });
            };
            return holds(lists->highActorHandles) || holds(lists->middleHighActorHandles);
        }

        // Whether the save will write this form's flags, deleted among them.
        bool FlagsMarked(RE::Actor* actor) {
            auto* saves = RE::BGSSaveLoadGame::GetSingleton();
            return saves && saves->GetChange(actor, RE::TESForm::ChangeFlags::kFlags);
        }

        // SetDelete on a spawned reference that isn't persistent throws away what the save knows about it, and
        // AddChange then refuses to mark it. The game can still save such a clone, without its deleted flag, and
        // it comes back alive. So it is persistent while either runs, and only then.
        template <class Fn>
        void WhilePersistent(RE::Actor* actor, Fn&& fn) {
            constexpr std::uint32_t kPersistent = RE::TESObjectREFR::RecordFlags::kPersistent;
            const bool was = (actor->formFlags & kPersistent) != 0;
            actor->formFlags |= kPersistent;
            fn();
            if (!was) {
                actor->formFlags &= ~kPersistent;
            }
        }
    }  // namespace

    PreviewStage& PreviewStage::Get() {
        static PreviewStage s;
        return s;
    }

    bool PreviewStage::CanBringToPlayer(const RE::Actor* target) const {
        const auto* player = RE::PlayerCharacter::GetSingleton();
        return target && player && target != player && !player->IsOnMount() && IsInPlayersSpace(target, player);
    }

    bool PreviewStage::active() const {
        std::lock_guard lock{lock_};
        return copy_ != nullptr || sceneActive_;
    }

    bool PreviewStage::presented() const {
        std::lock_guard lock{lock_};
        return presented_;
    }

    bool PreviewStage::ready() const {
        std::lock_guard lock{lock_};
        return copyReady_ && copy_ != nullptr;
    }

    RE::Actor* PreviewStage::CopyActor() const {
        std::lock_guard lock{lock_};
        return copy_.get();
    }

    bool PreviewStage::IsCopy(RE::FormID id) const {
        if (id == 0) {
            return false;
        }
        if (id == copyId_.load()) {
            return true;
        }
        return id == deletedCopyId_.load() && NowMs() - deletedCopyAt_.load() < kDeletedCopyMs;
    }

    bool PreviewStage::IsAnyCopy(const RE::Actor* actor) const {
        if (!actor) {
            return false;
        }
        if (IsCopy(actor->GetFormID())) {
            return true;
        }
        std::lock_guard lock{lock_};
        return std::ranges::any_of(trackedClones_, [actor](const auto& p) { return p.get() == actor; }) ||
               std::ranges::any_of(disabledCopies_,
                                   [actor](const auto& disabled) { return disabled.first.get() == actor; });
    }

    bool PreviewStage::Begin(RE::Actor* target, std::string& error) {
        std::lock_guard lock{lock_};
        End();
        failed_ = false;
        copyReady_ = false;

        if (!target || !target->Is3DLoaded()) {
            error = "Target 3D is not loaded";
            return false;
        }
        if (!CanBringToPlayer(target)) {
            error = "NPC must be in the same cell/worldspace (dismount first)";
            return false;
        }

        target_ = RE::NiPointer<RE::Actor>{target};
        targetId_ = target->GetFormID();

        if (!SpawnCopy(target, error)) {
            target_.reset();
            targetId_ = 0;
            return false;
        }

        // Scene/camera wait until the copy's 3D exists — Update() drives OnCopyReady.
        EnterScene();
        lastEase_ = std::chrono::steady_clock::now();
        if (EnsureCopy3D()) {
            OnCopyReady();
        } else {
            logger::info("PreviewStage: waiting for copy {:08X} 3D", copyId_.load());
        }
        logger::info("PreviewStage begin target={:08X} copy={:08X}", targetId_.load(), copyId_.load());
        return true;
    }

    void PreviewStage::End() {
        std::lock_guard lock{lock_};
        LeaveScene();
        DeleteCopy();
        // Cancel / menu-close stop TickPreview, so Update() never finishes the soft delete.
        FlushDisabledCopies();
        target_.reset();
        targetId_ = 0;
        root_.reset();
        SweepMarkedClones();
    }

    void PreviewStage::Abandon() {
        std::lock_guard lock{lock_};
        checkedForMark_.clear();  // the loaded save has its own spawned actors
        // Skip camera restore mid-load; still unhide and drop copy refs.
        ShowAll(hiddenActors_);
        ShowAll(hiddenOccluders_);
        RestoreBlur();
        RestoreHUD();
        if (frozeTime_) {
            if (auto* main = RE::Main::GetSingleton()) {
                main->GetRuntimeData().freezeTime = false;
            }
            frozeTime_ = false;
        }
        sceneActive_ = false;
        presented_ = false;
        framingAvailable_ = false;
        cameraBackup_.reset();
        DeleteCopy();
        FlushDisabledCopies();
        target_.reset();
        targetId_ = 0;
        root_.reset();
        SweepMarkedClones();
    }

    void PreviewStage::OnSave() {
        std::lock_guard lock{lock_};
        End();
        // End already queued a flush; sweep any clone that leaked into a prior save.
        SweepMarkedClones();
    }

    bool PreviewStage::SpawnCopy(RE::Actor* target, std::string& error) {
        auto* base = SpawnBaseFor(target);
        if (!base) {
            logger::warn("PreviewStage: {:08X} has no permanent base, not cloning it", target->GetFormID());
            error = "This NPC was generated by the game and can't be previewed";
            return false;
        }

        DeleteDisabledCopies(false);

        const auto placed = target->PlaceObjectAtMe(base, false);
        auto* copy = placed ? placed->As<RE::Actor>() : nullptr;
        if (!copy) {
            error = "Could not spawn preview clone";
            return false;
        }

        copyId_ = copy->GetFormID();
        copy_ = RE::NiPointer<RE::Actor>{copy};
        copyRequestedAt_ = std::chrono::steady_clock::now();
        copyReady_ = false;
        bodyResynced_ = false;
        failed_ = false;

        ForceFadeVisible(copy);
        copy->EnableAI(false);
        copy->SetCollision(false);
        copy->SetScale(static_cast<float>(target->GetReferenceRuntimeData().refScale) / 100.0F);
        // Morphs before 3D attach so RaceMenu/OBody shape the mesh as it builds (same as OBody's own preview).
        SyncCloneBody(target, copy);
        MarkClone(copy);
        TrackClone(copy);
        ledger_.Add(copyId_, base->GetFormID());
        PlaceCopyAtPlayer(copy);

        if (auto* root = copy->Get3D(false)) {
            root_ = RE::NiPointer<RE::NiAVObject>{root};
        }

        OC_DEBUG("PreviewStage spawned copy {:08X} of {:08X} 3D={}", copyId_.load(), target->GetFormID(),
                 copy->Is3DLoaded());
        return true;
    }

    void PreviewStage::ForceFadeVisible(RE::Actor* copy) {
        if (!copy) {
            return;
        }
        // Menu pause freezes time; new actors would stay invisible without forcing fade.
        if (auto* process = copy->GetActorRuntimeData().currentProcess; process && process->high) {
            process->high->fadeState = RE::HighProcessData::FADE_STATE::kNormal;
            process->high->fadeAlpha = 1.0F;
        } else {
            logger::warn("PreviewStage: copy {:08X} has no high process; may stay invisible", copy->GetFormID());
        }
    }

    bool PreviewStage::EnsureCopy3D() {
        auto* copy = copy_.get();
        if (!copy || copy->IsDeleted()) {
            return false;
        }
        if (copy->Is3DLoaded() && copy->Get3D(false)) {
            return true;
        }

        // With the menu unpaused, background attach usually finishes on its own; only force it if that stalls.
        if (std::chrono::steady_clock::now() - copyRequestedAt_ < kForce3DDelay) {
            return false;
        }
        copy->Load3D(false);
        ForceFadeVisible(copy);
        if (copy->Is3DLoaded()) {
            copy->Update3DModel();
            ForceFadeVisible(copy);
        }
        return copy->Is3DLoaded() && copy->Get3D(false) != nullptr;
    }

    void PreviewStage::OnCopyReady() {
        auto* copy = copy_.get();
        if (!copy) {
            return;
        }
        ForceFadeVisible(copy);
        PlaceCopyAtPlayer(copy);
        // Re-apply after 3D exists; also covers OBody first-load racing the spawn copy.
        if (auto* target = target_.get()) {
            SyncCloneBody(target, copy);
        }
        root_ = RE::NiPointer<RE::NiAVObject>{copy->Get3D(false)};
        copyReady_ = true;
        copyReadyAt_ = std::chrono::steady_clock::now();
        bodyResynced_ = false;
        Present(false);
        logger::info("PreviewStage: copy {:08X} 3D ready, presenting", copyId_.load());
    }

    void PreviewStage::FailCopy(const char* reason) {
        logger::warn("PreviewStage: {}", reason);
        failed_ = true;
        copyReady_ = false;
        // Drop the clone but leave scene teardown to Session fallback / End.
        LeaveScene();
        DeleteCopy();
        root_.reset();
    }

    void PreviewStage::PlaceCopyAtPlayer(RE::Actor* copy) {
        const auto* player = RE::PlayerCharacter::GetSingleton();
        if (!copy || !player) {
            return;
        }
        copy->SetPosition(player->GetPosition(), true);
        copy->SetHeading(std::remainder(player->GetAngleZ() + kPi, 2.0F * kPi));
        if (copy->Is3DLoaded()) {
            copy->Update3DPosition(true);
        }
    }

    void PreviewStage::TrackClone(RE::Actor* copy) {
        if (!copy) {
            return;
        }
        const auto already = std::ranges::any_of(trackedClones_, [copy](const auto& p) { return p.get() == copy; });
        if (!already) {
            trackedClones_.emplace_back(copy);
        }
    }

    void PreviewStage::ForgetClone(RE::Actor* copy) {
        std::erase_if(trackedClones_, [copy](const auto& p) {
            return !p || p->IsDeleted() || (copy && p.get() == copy);
        });
    }

    void PreviewStage::QueueHardDelete(RE::NiPointer<RE::Actor> copy) {
        if (!copy || copy->IsDeleted()) {
            ForgetClone(copy.get());
            return;
        }
        const auto id = copy->GetFormID();
        if (!copy->IsDisabled()) {
            copy->Disable();
            logger::info("PreviewStage: disabled copy {:08X}", id);
        }
        deletedCopyAt_ = NowMs();
        SKSE::GetTaskInterface()->AddTask([this, copy = std::move(copy), id, world = world_]() mutable {
            std::lock_guard lock{lock_};
            if (world != world_) {
                return;
            }
            if (!copy || copy->IsDeleted()) {
                std::erase_if(disabledCopies_,
                              [&](const auto& disabled) { return disabled.first.get() == copy.get(); });
                ForgetClone(copy.get());
                return;
            }
            if (StillProcessed(copy.get())) {
                OC_DEBUG("PreviewStage: copy {:08X} is still being processed; delete waits", id);
                return;  // still tracked, so the orphan pump tries again
            }
            WhilePersistent(copy.get(), [&] { copy->SetDelete(true); });
            markChecks_.push_back({id, SpawnedFrom(copy.get()), kMarkChecks});
            UnmarkClone(copy.get());
            ForgetClone(copy.get());
            std::erase_if(disabledCopies_, [&](const auto& disabled) { return disabled.first.get() == copy.get(); });
            logger::info("PreviewStage: deleted copy {:08X} (saved as deleted: {})", id, FlagsMarked(copy.get()));
        });
    }

    // By ID, not by pointer: holding on to a clone would keep the engine from dropping it.
    void PreviewStage::CheckDeleteMarks() {
        std::erase_if(markChecks_, [](auto& check) {
            auto* copy = RE::TESForm::LookupByID<RE::Actor>(check.id);
            if (!copy || !copy->IsDeleted() || SpawnedFrom(copy) != check.base) {
                return true;  // gone, or the ID belongs to someone else now
            }
            if (!FlagsMarked(copy)) {
                WhilePersistent(copy, [&] { copy->AddChange(RE::TESForm::ChangeFlags::kFlags); });
                logger::warn("PreviewStage: copy {:08X} lost its deleted mark; marked again: {}", check.id,
                             FlagsMarked(copy));
            }
            return --check.left <= 0;
        });
    }

    void PreviewStage::SweepRecorded() {
        const auto records = ledger_.Records();
        for (const auto& record : records) {
            auto* form = RE::TESForm::LookupByID(record.ref);
            if (!form) {
                continue;  // gone, or its cell isn't loaded
            }
            auto* actor = form->As<RE::Actor>();
            if (!actor || (!actor->IsDeleted() && SpawnedFrom(actor) != record.base)) {
                ledger_.Drop(record.ref);  // the ID belongs to something else now
                continue;
            }
            if (actor->IsDeleted() || record.ref == copyId_.load() || actor->IsPlayerTeammate() ||
                IsAnyCopy(actor)) {
                continue;
            }
            logger::info("PreviewStage: removing clone {:08X} that came back with the save", record.ref);
            TrackClone(actor);
            QueueHardDelete(RE::NiPointer<RE::Actor>{actor});
        }
    }

    std::vector<std::uint32_t> PreviewStage::LedgerWords() const {
        std::lock_guard lock{lock_};
        return ledger_.ToWords();
    }

    void PreviewStage::LoadLedger(std::span<const std::uint32_t> words) {
        std::lock_guard lock{lock_};
        ledger_.FromWords(words);
        logger::info("PreviewStage: {} preview clone(s) on record in this save", ledger_.Records().size());
    }

    void PreviewStage::Revert() {
        std::lock_guard lock{lock_};
        ++world_;
        // IDs come back with the next save, so no clone may outlive this one. Abandon restores the scene.
        ++copyRequest_;
        ResetCopyState();
        trackedClones_.clear();
        disabledCopies_.clear();
        markChecks_.clear();
        ledger_.Clear();
    }

    void PreviewStage::MarkClone(RE::Actor* copy) {
        if (!copy) {
            return;
        }
        CallStatic(
            "StorageUtil", "SetIntValue", [](const RE::BSScript::Variable&) {}, static_cast<RE::TESForm*>(copy),
            RE::BSFixedString(kCloneKey), static_cast<std::int32_t>(1));
    }

    void PreviewStage::UnmarkClone(RE::Actor* copy) {
        if (!copy) {
            return;
        }
        CallStatic(
            "StorageUtil", "UnsetIntValue", [](const RE::BSScript::Variable&) {}, static_cast<RE::TESForm*>(copy),
            RE::BSFixedString(kCloneKey));
    }

    // The pump runs this every few seconds and each check is a Papyrus call, so asking about every actor each
    // time floods the VM. Clones are always spawned refs, and this session's are in trackedClones_ already.
    void PreviewStage::SweepMarkedClones() {
        std::lock_guard lock{lock_};
        auto* lists = RE::ProcessLists::GetSingleton();
        if (!lists) {
            return;
        }
        const auto liveId = copyId_.load();
        lists->ForAllActors([this, liveId](RE::Actor* actor) {
            if (!actor || !actor->IsDynamicForm() || actor->IsDeleted()) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            if (liveId != 0 && actor->GetFormID() == liveId) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            if (!checkedForMark_.insert(actor->GetFormID()).second) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            CallStatic(
                "StorageUtil", "GetIntValue",
                [this, actor = RE::NiPointer<RE::Actor>{actor}, world = world_](const RE::BSScript::Variable& v) {
                    if (!v.GetType().IsInt() || v.GetSInt() == 0 || !actor || actor->IsDeleted()) {
                        return;
                    }
                    std::lock_guard lock{lock_};
                    if (world != world_ || (active() && actor->GetFormID() == copyId_.load())) {
                        return;
                    }
                    logger::info("PreviewStage: sweeping StorageUtil orphan clone {:08X}", actor->GetFormID());
                    TrackClone(actor.get());
                    disabledCopies_.emplace_back(actor, NowMs());
                    QueueHardDelete(actor);
                },
                static_cast<RE::TESForm*>(actor), RE::BSFixedString(kCloneKey), static_cast<std::int32_t>(0));
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }

    void PreviewStage::SweepOrphans() {
        std::lock_guard lock{lock_};
        CheckDeleteMarks();
        if (active()) {
            // Still finish aged-out disables from a prior preview while the UI is open.
            DeleteDisabledCopies(false);
            return;
        }
        DeleteDisabledCopies(true);
        const auto liveId = copyId_.load();
        for (auto& tracked : trackedClones_) {
            if (!tracked || tracked->IsDeleted()) {
                continue;
            }
            if (liveId != 0 && tracked->GetFormID() == liveId) {
                continue;
            }
            logger::info("PreviewStage: sweeping tracked orphan clone {:08X}", tracked->GetFormID());
            disabledCopies_.emplace_back(tracked, NowMs());
            QueueHardDelete(tracked);
        }
        ForgetClone(nullptr);
        SweepRecorded();
        SweepMarkedClones();
    }

    void PreviewStage::ScheduleOrphanPump() {
        std::thread([] {
            std::this_thread::sleep_for(kOrphanPumpInterval);
            auto* tasks = SKSE::GetTaskInterface();
            if (!tasks) {
                PreviewStage::Get().ScheduleOrphanPump();
                return;
            }
            tasks->AddTask([] {
                PreviewStage::Get().SweepOrphans();
                PreviewStage::Get().ScheduleOrphanPump();
            });
        }).detach();
    }

    void PreviewStage::StartOrphanPump() {
        bool expected = false;
        if (!orphanPumpStarted_.compare_exchange_strong(expected, true)) {
            return;
        }
        logger::info("PreviewStage: orphan clone pump started ({}s)", kOrphanPumpInterval.count());
        ScheduleOrphanPump();
    }

    void PreviewStage::DeleteCopy() {
        ++copyRequest_;
        auto copy = std::move(copy_);
        if (copy) {
            deletedCopyAt_ = NowMs();
            deletedCopyId_ = copy->GetFormID();
            // Track immediately so End/Abandon/OnSave can SetDelete even if Disable is still queued.
            disabledCopies_.emplace_back(copy, NowMs());
        }
        ResetCopyState();
        if (!copy) {
            return;
        }

        SKSE::GetTaskInterface()->AddTask([this, copy = std::move(copy), world = world_]() mutable {
            std::lock_guard lock{lock_};
            if (world != world_) {
                return;
            }
            if (!copy || copy->IsDeleted()) {
                ForgetClone(copy.get());
                return;
            }
            // Keep StorageUtil mark until SetDelete so a failed delete stays findable.
            QueueHardDelete(std::move(copy));
        });
    }

    void PreviewStage::FlushDisabledCopies() {
        SKSE::GetTaskInterface()->AddTask([this] {
            // Run after DeleteCopy's Disable task (FIFO) so SetDelete sees a disabled ref.
            SKSE::GetTaskInterface()->AddTask([this] {
                std::lock_guard lock{lock_};
                DeleteDisabledCopies(true);
            });
        });
    }

    void PreviewStage::DeleteDisabledCopies(bool all) {
        const auto now = NowMs();
        std::vector<RE::NiPointer<RE::Actor>> pending;
        const auto erased = std::erase_if(disabledCopies_, [&](const auto& disabled) {
            const auto& [copy, disabledAt] = disabled;
            if (!all && now - disabledAt < kDisabledCopyDeleteMs) {
                return false;
            }
            if (copy && !copy->IsDeleted()) {
                pending.push_back(copy);
            }
            return true;
        });
        for (auto& copy : pending) {
            QueueHardDelete(std::move(copy));
        }
        if (erased > 0) {
            logger::info("PreviewStage: queued {} disabled {}", erased, erased == 1 ? "copy" : "copies");
        }
    }

    void PreviewStage::ResetCopyState() {
        copyId_ = 0;
        copy_.reset();
        copyReady_ = false;
        bodyResynced_ = false;
    }

    void PreviewStage::EnterScene() {
        sceneActive_ = true;
        auto* camera = RE::PlayerCamera::GetSingleton();
        framingAvailable_ = camera && !REL::Module::IsVR();

        if (framingAvailable_) {
            cameraBackup_.emplace();
            if (const auto* state = GetActiveFreeCameraState(camera)) {
                cameraBackup_->translation = state->translation;
                cameraBackup_->rotation = state->rotation;
            } else {
                if (const auto* thirdPerson = GetActiveThirdPersonState(camera)) {
                    cameraBackup_->thirdPerson =
                        ThirdPersonBackup{camera->currentState->id, thirdPerson->freeRotation,
                                          thirdPerson->freeRotationEnabled};
                }
                ToggleFreeCamera(camera);
                cameraBackup_->switched = true;
            }
        }

        // Leave time running — the clone has AI off; freeze blocked 3D attach under menu pause.

        if (auto* blurManager = RE::UIBlurManager::GetSingleton();
            blurManager && blurManager->blurCount > 0 && SKSEMenuFramework::IsAnyBlockingWindowOpened()) {
            blurManager->DecrementBlurCount();
            removedBlur_ = true;
        }

        if (auto* ui = RE::UI::GetSingleton()) {
            if (auto hud = ui->GetMenu(RE::HUDMenu::MENU_NAME); hud && hud->uiMovie && hud->uiMovie->GetVisible()) {
                hud->uiMovie->SetVisible(false);
                hiddenHUD_ = std::move(hud);
            }
        }
    }

    void PreviewStage::RestoreBlur() {
        if (!removedBlur_) {
            return;
        }
        removedBlur_ = false;
        if (auto* blurManager = RE::UIBlurManager::GetSingleton()) {
            blurManager->IncrementBlurCount();
        }
    }

    void PreviewStage::RestoreHUD() {
        if (hiddenHUD_ && hiddenHUD_->uiMovie) {
            hiddenHUD_->uiMovie->SetVisible(true);
        }
        hiddenHUD_.reset();
    }

    void PreviewStage::LeaveScene() {
        if (!sceneActive_) {
            return;
        }
        ShowAll(hiddenActors_);
        ShowAll(hiddenOccluders_);
        RestoreCamera();
        RestoreBlur();
        RestoreHUD();
        if (frozeTime_) {
            RE::Main::GetSingleton()->GetRuntimeData().freezeTime = false;
            frozeTime_ = false;
        }
        sceneActive_ = false;
        presented_ = false;
        framingAvailable_ = false;
        cameraBackup_.reset();
    }

    void PreviewStage::Present(bool keepView) {
        if (!copy_ || !framingAvailable_) {
            return;
        }
        if (!GetActiveFreeCameraState(RE::PlayerCamera::GetSingleton())) {
            presented_ = false;
            return;
        }

        const bool wasPresented = presented_;
        presented_ = true;
        root_ = RE::NiPointer<RE::NiAVObject>{copy_->Get3D(false)};
        HideOtherActors();

        if (!keepView || !wasPresented) {
            ChooseView();
        }
        ApplyFraming();
    }

    void PreviewStage::HideOtherActors() {
        ShowAll(hiddenActors_);

        const auto hide = [&](RE::Actor* actor) {
            if (!actor || actor == copy_.get() || !actor->Is3DLoaded()) {
                return;
            }
            if (auto* object = actor->Get3D(); object && !object->GetAppCulled()) {
                object->SetAppCulled(true);
                hiddenActors_.emplace_back(object);
            }
        };

        if (auto* player = RE::PlayerCharacter::GetSingleton(); player != copy_.get()) {
            if (auto* body = player->Get3D(false)) {
                body->SetAppCulled(true);
                hiddenActors_.emplace_back(body);
                RE::BSVisit::TraverseScenegraphGeometries(body, [&](RE::BSGeometry* geometry) {
                    if (!geometry->GetAppCulled()) {
                        geometry->SetAppCulled(true);
                        hiddenActors_.emplace_back(geometry);
                    }
                    return RE::BSVisit::BSVisitControl::kContinue;
                });
            }
        }
        if (auto* processLists = RE::ProcessLists::GetSingleton()) {
            for (const auto& handle : processLists->highActorHandles) {
                hide(handle.get().get());
            }
        }
    }

    void PreviewStage::UpdateOccluders(const RE::NiPoint3& cameraPosition) {
        auto* actor = copy_.get();
        if (!actor) {
            return;
        }
        auto* cell = actor->GetParentCell();
        auto* world = cell ? cell->GetbhkWorld() : nullptr;
        if (!world) {
            return;
        }

        std::vector<RE::NiAVObject*> inTheWay;
        const auto origin = actor->GetPosition();
        const float height = ActorHeight(actor);
        for (const float part : {0.2F, 0.35F, 0.5F, 0.65F, 0.85F}) {
            const RE::NiPoint3 to{origin.x, origin.y, origin.z + height * part};
            ForEachHit(world, cameraPosition, to, [&](RE::TESObjectREFR* ref) {
                if (!ref) {
                    return true;
                }
                if (ref == actor) {
                    return false;
                }
                if (ref->As<RE::Actor>()) {
                    return true;
                }
                auto* object = ref->Get3D();
                if (object && object->worldBound.radius > height * kMaxOccluderSize) {
                    return true;
                }
                if (object && !std::ranges::contains(inTheWay, object)) {
                    inTheWay.push_back(object);
                }
                return true;
            });
        }

        std::vector<RE::NiPointer<RE::NiAVObject>> hidden;
        for (auto& object : hiddenOccluders_) {
            if (std::ranges::contains(inTheWay, object.get())) {
                hidden.push_back(std::move(object));
            } else {
                object->SetAppCulled(false);
            }
        }
        for (auto* object : inTheWay) {
            if (object->GetAppCulled()) {
                continue;
            }
            object->SetAppCulled(true);
            hidden.emplace_back(object);
        }
        hiddenOccluders_ = std::move(hidden);
    }

    void PreviewStage::ShowAll(std::vector<RE::NiPointer<RE::NiAVObject>>& hidden) {
        for (const auto& object : hidden) {
            if (object) {
                object->SetAppCulled(false);
            }
        }
        hidden.clear();
    }

    void PreviewStage::ChooseView() {
        View chosen{};
        auto* actor = copy_.get();
        if (!actor) {
            defaultView_ = targetView_ = view_ = chosen;
            return;
        }
        auto* cell = actor->GetParentCell();
        if (auto* world = cell ? cell->GetbhkWorld() : nullptr) {
            const auto origin = actor->GetPosition();
            const RE::NiPoint3 middle{origin.x, origin.y, origin.z + ActorHeight(actor) * kBodyMiddle};
            bool found = false;
            for (const float zoom : {1.0F, 0.75F, 0.55F}) {
                View candidate{};
                candidate.zoom = zoom;
                for (const float degrees :
                     {0.0F, 30.0F, -30.0F, 60.0F, -60.0F, 90.0F, -90.0F, 120.0F, -120.0F, 150.0F, -150.0F, 180.0F}) {
                    candidate.orbit = kPi + degrees * kPi / 180.0F;
                    if (IsClear(world, middle, CameraPosition(candidate))) {
                        chosen = candidate;
                        found = true;
                        break;
                    }
                }
                if (found) {
                    break;
                }
            }
        }
        defaultView_ = targetView_ = view_ = chosen;
    }

    PreviewStage::Framing PreviewStage::ComputeFraming(const View& view) const {
        const float height = ActorHeight(copy_.get());
        const auto fov = FieldOfView();
        const float distance = height * 0.5F / (kBodyFill * fov.tanHalfHeight) * view.zoom;
        return {
            .distance = distance,
            .offset = {-screenPosition_ * fov.tanHalfWidth * distance + view.panRight, 0.0F, view.panUp},
        };
    }

    float PreviewStage::CameraYaw(const View& view) const {
        return copy_->GetAngleZ() + view.orbit;
    }

    RE::NiPoint3 PreviewStage::CameraPosition(const View& view) const {
        const auto origin = copy_->GetPosition();
        const RE::NiPoint3 middle{origin.x, origin.y, origin.z + ActorHeight(copy_.get()) * kBodyMiddle};
        const auto framing = ComputeFraming(view);
        const float yaw = CameraYaw(view);
        const RE::NiPoint3 right{std::cos(yaw), -std::sin(yaw), 0.0F};
        return middle - Direction(yaw, view.pitch) * framing.distance + right * framing.offset.x +
               RE::NiPoint3{0.0F, 0.0F, framing.offset.z};
    }

    void PreviewStage::ApplyFraming() {
        if (!presented_) {
            return;
        }
        occludersDirty_ = true;
        QueueCameraUpdate();
    }

    void PreviewStage::QueueCameraUpdate() {
        if (cameraUpdateQueued_.exchange(true)) {
            return;
        }
        SKSE::GetTaskInterface()->AddTask([this] {
            std::lock_guard lock{lock_};
            cameraUpdateQueued_ = false;
            UpdateCamera();
        });
    }

    void PreviewStage::UpdateCamera() {
        if (!presented_ || !copy_) {
            return;
        }
        auto* camera = RE::PlayerCamera::GetSingleton();
        auto* state = GetActiveFreeCameraState(camera);
        if (!state) {
            return;
        }
        state->translation = CameraPosition(view_);
        state->rotation.x = view_.pitch;
        state->rotation.y = CameraYaw(view_);
        camera->Update();

        for (const auto& object : hiddenActors_) {
            if (object) {
                object->SetAppCulled(true);
            }
        }
        if (occludersDirty_) {
            occludersDirty_ = false;
            UpdateOccluders(state->translation);
        }
    }

    void PreviewStage::RestoreCamera() {
        auto* camera = RE::PlayerCamera::GetSingleton();
        if (!cameraBackup_ || !camera) {
            return;
        }
        const auto& backup = *cameraBackup_;
        if (backup.switched) {
            if (camera->IsInFreeCameraMode()) {
                ToggleFreeCamera(camera);
            }
        } else if (auto* state = GetActiveFreeCameraState(camera)) {
            state->translation = backup.translation;
            state->rotation = backup.rotation;
        }

        if (backup.switched && backup.thirdPerson) {
            const auto third = *backup.thirdPerson;
            const auto restore = [](auto&& self, ThirdPersonBackup tp, int triesLeft) -> void {
                auto* cam = RE::PlayerCamera::GetSingleton();
                if (!cam) {
                    return;
                }
                cam->Update();
                auto* state = GetActiveThirdPersonState(cam);
                if (state && cam->currentState->id == tp.state) {
                    state->freeRotation = tp.freeRotation;
                    state->freeRotationEnabled = tp.freeRotationEnabled;
                    cam->Update();
                    return;
                }
                if (triesLeft > 0) {
                    SKSE::GetTaskInterface()->AddTask([self, tp, triesLeft] { self(self, tp, triesLeft - 1); });
                }
            };
            SKSE::GetTaskInterface()->AddTask([restore, third] { restore(restore, third, 5); });
        } else {
            SKSE::GetTaskInterface()->AddTask([] {
                if (auto* playerCamera = RE::PlayerCamera::GetSingleton()) {
                    playerCamera->Update();
                }
            });
        }
    }

    bool PreviewStage::EaseView() {
        const auto now = std::chrono::steady_clock::now();
        const float seconds = (std::min)(std::chrono::duration<float>(now - lastEase_).count(), 0.1F);
        lastEase_ = now;
        const float blend = 1.0F - std::exp(-kEaseRate * seconds);
        bool moved = false;
        const auto ease = [&](float& current, float target, float close) {
            const float left = target - current;
            if (std::abs(left) <= close) {
                moved = moved || left != 0.0F;
                current = target;
                return;
            }
            current += left * blend;
            moved = true;
        };

        const float orbitLeft = std::remainder(targetView_.orbit - view_.orbit, 2.0F * kPi);
        float orbit = 0.0F;
        ease(orbit, orbitLeft, 0.001F);
        view_.orbit = std::remainder(view_.orbit + orbit, 2.0F * kPi);
        ease(view_.pitch, targetView_.pitch, 0.001F);
        ease(view_.zoom, targetView_.zoom, 0.001F);
        ease(view_.panRight, targetView_.panRight, 0.05F);
        ease(view_.panUp, targetView_.panUp, 0.05F);
        return moved;
    }

    void PreviewStage::Orbit(float across, float down) {
        std::lock_guard lock{lock_};
        if (!presented_) {
            return;
        }
        targetView_.orbit = std::remainder(targetView_.orbit + across * kOrbitPerScreen, 2.0F * kPi);
        targetView_.pitch = std::clamp(targetView_.pitch + down * kPitchPerScreen, kMinPitch, kMaxPitch);
    }

    void PreviewStage::Pan(float across, float down) {
        std::lock_guard lock{lock_};
        if (!presented_ || !copy_) {
            return;
        }
        const auto framing = ComputeFraming(targetView_);
        const float perScreen = 2.0F * framing.distance * FieldOfView().tanHalfHeight;
        const float height = ActorHeight(copy_.get());
        targetView_.panRight = std::clamp(targetView_.panRight - across * perScreen, -height, height);
        targetView_.panUp = std::clamp(targetView_.panUp + down * perScreen, -0.55F * height, 0.55F * height);
    }

    void PreviewStage::Height(float down) {
        std::lock_guard lock{lock_};
        if (!presented_ || !copy_) {
            return;
        }
        const auto framing = ComputeFraming(targetView_);
        const float perScreen = 2.0F * framing.distance * FieldOfView().tanHalfHeight;
        const float height = ActorHeight(copy_.get());
        // Drag up → raise look-at (camera aims higher).
        targetView_.panUp = std::clamp(targetView_.panUp - down * perScreen, -0.55F * height, 0.55F * height);
    }

    void PreviewStage::Zoom(float steps) {
        std::lock_guard lock{lock_};
        if (!presented_) {
            return;
        }
        targetView_.zoom = std::clamp(targetView_.zoom - steps * kZoomStep, kMinZoom, kMaxZoom);
    }

    void PreviewStage::ResetView() {
        std::lock_guard lock{lock_};
        if (!presented_) {
            return;
        }
        targetView_ = defaultView_;
    }

    void PreviewStage::Update() {
        std::lock_guard lock{lock_};
        DeleteDisabledCopies(false);

        if (!copy_) {
            return;
        }
        if (copy_->IsDeleted()) {
            FailCopy("copy was deleted");
            return;
        }

        if (!copyReady_) {
            if (EnsureCopy3D()) {
                OnCopyReady();
            } else if (std::chrono::steady_clock::now() - copyRequestedAt_ > kCopy3DTimeout) {
                FailCopy("copy 3D never loaded (menu pause); falling back");
            }
            return;
        }

        auto* root = copy_->Get3D(false);
        if (!copy_->Is3DLoaded() || !root) {
            // Transient unload — wait again rather than killing the session.
            copyReady_ = false;
            presented_ = false;
            copyRequestedAt_ = std::chrono::steady_clock::now();
            logger::warn("PreviewStage: copy 3D unloaded; waiting to reattach");
            return;
        }
        root_ = RE::NiPointer<RE::NiAVObject>{root};

        // Catch OBody assigning a random preset to the temp FormID after our earlier sync.
        if (!bodyResynced_ && std::chrono::steady_clock::now() - copyReadyAt_ >= kBodyResyncDelay) {
            bodyResynced_ = true;
            if (auto* target = target_.get()) {
                SyncCloneBody(target, copy_.get());
            }
        }

        if (framingAvailable_) {
            if (!presented_) {
                Present();
            } else if (EaseView()) {
                ApplyFraming();
            } else {
                QueueCameraUpdate();
            }
        }
    }
}
