#pragma once

#include "model/CopyLedger.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <unordered_set>
#include <vector>

namespace outfitcannon::game {
    // Temporary clone at the player + free-camera orbit stage for outfit preview.
    // Commit paths always use the real target FormID; the copy is presentation only.
    class PreviewStage {
    public:
        static PreviewStage& Get();

        // Spawns a copy of a_target at the player and enters the free-cam scene.
        // Returns false with error when space/spawn fails (no live-NPC fallback).
        bool Begin(RE::Actor* a_target, std::string& error);
        void End();  // leave scene, disable+delete copy
        void Abandon();  // load-safe: drop refs without restoring camera mid-load when possible
        void OnSave();  // delete any lingering disabled copies before save

        void Update();  // call each UI frame while active (waits for copy 3D)
        void SweepOrphans();   // idle: drain disabledCopies_ + tracked leftovers + StorageUtil tags
        // Every clone made in this playthrough, for the co-save.
        [[nodiscard]] std::vector<std::uint32_t> LedgerWords() const;
        void LoadLedger(std::span<const std::uint32_t> words);
        void Revert();  // the world is being replaced: drop every clone pointer

        void StartOrphanPump();  // self-rescheduling ~3s game-thread sweep while playing

        [[nodiscard]] bool active() const;
        [[nodiscard]] bool presented() const;
        [[nodiscard]] bool ready() const;  // copy 3D loaded and shown (or waiting still counts as active)
        [[nodiscard]] bool failed() const { return failed_; }
        [[nodiscard]] RE::FormID copyId() const { return copyId_.load(); }
        [[nodiscard]] RE::FormID targetId() const { return targetId_.load(); }
        [[nodiscard]] RE::Actor* CopyActor() const;

        [[nodiscard]] bool IsCopy(RE::FormID id) const;
        [[nodiscard]] bool IsAnyCopy(const RE::Actor* actor) const;

        void Orbit(float across, float down);
        void Pan(float across, float down);
        void Height(float down);  // raise/lower the look-at point
        void Zoom(float steps);
        void ResetView();

    private:
        struct ThirdPersonBackup {
            RE::CameraState state{};
            RE::NiPoint2 freeRotation;
            bool freeRotationEnabled = false;
        };

        struct CameraBackup {
            bool switched = false;
            RE::NiPoint3 translation;
            RE::BSTPoint2<float> rotation;
            std::optional<ThirdPersonBackup> thirdPerson;
        };

        struct View {
            float orbit = std::numbers::pi_v<float>;
            float pitch = 0.3F;
            float zoom = 1.0F;
            float panRight = 0.0F;
            float panUp = 0.0F;
        };

        struct Framing {
            float distance = 0.0F;
            RE::NiPoint3 offset;
        };

        PreviewStage() = default;

        [[nodiscard]] bool CanBringToPlayer(const RE::Actor* target) const;
        bool SpawnCopy(RE::Actor* target, std::string& error);
        void PlaceCopyAtPlayer(RE::Actor* copy);
        void ForceFadeVisible(RE::Actor* copy);
        bool EnsureCopy3D();
        void OnCopyReady();
        void FailCopy(const char* reason);
        void DeleteCopy();
        void DeleteDisabledCopies(bool all);
        void FlushDisabledCopies();  // Disable may still be in-flight; purge on next task
        void ResetCopyState();
        void TrackClone(RE::Actor* copy);
        void ForgetClone(RE::Actor* copy);
        void QueueHardDelete(RE::NiPointer<RE::Actor> copy);  // Disable now, SetDelete once unprocessed
        void CheckDeleteMarks();  // the engine can drop a deleted clone's saved flag; put it back
        void SweepRecorded();     // delete clones in the ledger that came back with a save
        void ScheduleOrphanPump();
        static void MarkClone(RE::Actor* copy);
        static void UnmarkClone(RE::Actor* copy);
        void SweepMarkedClones();  // delete clones a save brought back; asks about each spawned actor once per load

        void EnterScene();
        void LeaveScene();
        void RestoreBlur();
        void RestoreHUD();
        void Present(bool keepView = false);
        void ChooseView();
        [[nodiscard]] Framing ComputeFraming(const View& view) const;
        [[nodiscard]] float CameraYaw(const View& view) const;
        [[nodiscard]] RE::NiPoint3 CameraPosition(const View& view) const;
        void ApplyFraming();
        void QueueCameraUpdate();
        void UpdateCamera();
        void RestoreCamera();
        bool EaseView();

        void HideOtherActors();
        void UpdateOccluders(const RE::NiPoint3& cameraPosition);
        static void ShowAll(std::vector<RE::NiPointer<RE::NiAVObject>>& hidden);

        mutable std::recursive_mutex lock_;

        std::atomic<RE::FormID> targetId_{0};
        std::atomic<RE::FormID> copyId_{0};
        std::atomic<RE::FormID> deletedCopyId_{0};
        std::atomic<std::int64_t> deletedCopyAt_{0};

        RE::NiPointer<RE::Actor> target_;
        RE::NiPointer<RE::Actor> copy_;
        RE::NiPointer<RE::NiAVObject> root_;

        std::uint32_t copyRequest_ = 0;
        std::vector<std::pair<RE::NiPointer<RE::Actor>, std::int64_t>> disabledCopies_;
        std::vector<RE::NiPointer<RE::Actor>> trackedClones_;  // until IsDeleted — orphan sweep
        struct MarkCheck {
            RE::FormID id = 0;
            RE::FormID base = 0;
            int left = 0;
        };
        std::vector<MarkCheck> markChecks_;
        model::CopyLedger ledger_;
        std::uint32_t world_ = 0;  // bumped per load so queued work from the old game dies
        std::unordered_set<RE::FormID> checkedForMark_;  // SweepMarkedClones already asked; cleared on load
        std::chrono::steady_clock::time_point copyRequestedAt_{};
        std::chrono::steady_clock::time_point copyReadyAt_{};
        bool copyReady_ = false;
        bool bodyResynced_ = false;  // late SyncCloneBody after OBody may have touched the temp FormID
        bool failed_ = false;
        std::atomic_bool orphanPumpStarted_{false};

        bool sceneActive_ = false;
        bool frozeTime_ = false;
        bool removedBlur_ = false;
        RE::GPtr<RE::IMenu> hiddenHUD_;

        bool framingAvailable_ = false;
        bool presented_ = false;
        std::optional<CameraBackup> cameraBackup_;
        std::atomic_bool cameraUpdateQueued_{false};

        View view_;
        View targetView_;
        View defaultView_;
        float screenPosition_ = 0.3F;
        std::chrono::steady_clock::time_point lastEase_;

        std::vector<RE::NiPointer<RE::NiAVObject>> hiddenActors_;
        std::vector<RE::NiPointer<RE::NiAVObject>> hiddenOccluders_;
        bool occludersDirty_ = false;
    };
}
