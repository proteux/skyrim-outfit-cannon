#include "ui/App.h"

#include "Debug.h"
#include "Version.h"
#include "ui/PaperDoll.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <format>
#include <string_view>

#include "game/ApplyOutfit.h"
#include "game/Assignments.h"
#include "game/Camera.h"
#include "game/Catalog.h"
#include "game/Clipboard.h"
#include "game/Nff.h"
#include "game/PreviewStage.h"
#include "game/Session.h"
#include "game/Task.h"
#include "game/Targets.h"
#include "model/OutfitKinds.h"
#include "model/Preset.h"
#include "model/Slots.h"

namespace outfitcannon::ui {
    using namespace ImGuiMCP;
    namespace fs = std::filesystem;
    namespace th = theme;

    std::filesystem::path GameDataDir() {
        wchar_t buf[MAX_PATH]{};
        GetModuleFileNameW(nullptr, buf, MAX_PATH);
        return fs::path(buf).parent_path() / "Data";
    }

    App& App::Get() {
        static App a;
        return a;
    }

    void App::Init() {
        logger::info("Outfit Cannon UI {} ready", kVersion);
        presetNames_ = model::ListPresets(GameDataDir());
    }

    void App::SetWindow(SKSEMenuFramework::Model::WindowInterface* window) { window_ = window; }

    void App::OpenWindow() {
        if (!catalogBuilt_) {
            game::RunOnGame([this] { EnsureCatalog(); });
        }
        if (window_) {
            // Steal mouse/keyboard without opening the F1 main panel.
            // Window was registered with pause=false so game time still runs for the clone.
            window_->BlockUserInput = true;
            window_->IsOpen = true;
        }
    }

    void App::EnsureCatalog() {
        if (catalogBuilt_) {
            return;
        }
        game::Catalog::Get().RebuildFromGame();
        catalogBuilt_ = true;
        InvalidateCatalogCache();
        logger::info("Catalog size {}", game::Catalog::Get().size());
    }

    void App::InvalidateCatalogCache() {
        catalogCacheValid_ = false;
        cachedGroups_.clear();
        cachedSources_.clear();
        cachedPieceCount_ = 0;
        catalogVisRows_.clear();
    }

    void App::RefreshOwnedArmor() {
        {
            std::scoped_lock lock(ownedLock_);
            if (ownedPending_) {
                if (*ownedPending_ != ownedArmor_) {
                    ownedArmor_ = std::move(*ownedPending_);
                    catalogCacheValid_ = false;
                }
                ownedPending_.reset();
            }
        }
        // Polled: applying, Copy Items and other mods can all change the inventory while the window is open.
        const double now = GetTime();
        if (now < ownedNextRefresh_) {
            return;
        }
        ownedNextRefresh_ = now + 0.5;
        game::RunOnGame([this, favorites = showFavorited] {
            auto armor = game::PlayerArmor(favorites);
            std::scoped_lock lock(ownedLock_);
            ownedPending_ = std::move(armor);
        });
    }

    void App::OnMenuOpen() {
        refreshTargets_ = true;
    }

    void App::HoldVanityCamera(bool hold) {
        if (hold == vanityHeld_) {
            return;
        }
        vanityHeld_ = hold;
        game::RunOnGame([hold] { game::SetVanityCameraHeld(hold); });
    }

    void App::OnMenuClose() {
        HoldVanityCamera(false);
        chestConfirm_ = {};
        favDelete_ = {};
        hoverSlotMask_ = 0;
        previewCatalogKey_.clear();
        scrollToCatalogKey_.clear();
        scrollCatalogPending_ = false;
        refreshTargets_ = true;
        auto& session = game::Session::Get();
        if (session.active()) {
            const bool wasDirty = session.dirty();
            // Always tear down the clone/stage; Cancel leaves the real NPC untouched.
            game::RunOnGame([] {
                game::Session::Get().ClearPreview();
                game::Session::Get().Cancel();
            });
            status = wasDirty ? "Cancelled - real NPC unchanged" : "";
        }
    }

    void App::OnGameLoaded() {
        HoldVanityCamera(false);
        chestConfirm_ = {};
        favDelete_ = {};
        highlightedCatalogKey_.clear();
        previewCatalogKey_.clear();
        scrollToCatalogKey_.clear();
        scrollCatalogPending_ = false;
        hoverSlotMask_ = 0;
        catalogBuilt_ = false;
        InvalidateCatalogCache();
        game::RunOnGame([this] {
            game::Session::Get().ReleaseHoldOnLoad();
            game::Catalog::Get().RebuildFromGame();
            catalogBuilt_ = true;
            InvalidateCatalogCache();
            logger::info("Catalog size {}", game::Catalog::Get().size());
        });
    }

    void App::RequestPreview(const model::FormRef& ref) {
        const auto key = ref.key();
        if (key == previewCatalogKey_) {
            return;
        }
        previewCatalogKey_ = key;
        game::RunOnGame([ref] {
            auto* data = RE::TESDataHandler::GetSingleton();
            if (!data) {
                return;
            }
            if (auto* form = data->LookupForm(ref.localId, ref.plugin)) {
                if (auto* armor = form->As<RE::TESObjectARMO>()) {
                    game::Session::Get().SetPreview(armor);
                }
            }
        });
    }

    void App::RequestClearPreview() {
        if (previewCatalogKey_.empty() && hoverSlotMask_ == 0) {
            return;
        }
        previewCatalogKey_.clear();
        hoverSlotMask_ = 0;
        game::RunOnGame([] { game::Session::Get().ClearPreview(); });
    }

    void App::TryBeginFromSelection(RE::FormID id) {
        OC_DEBUG("TryBeginFromSelection {:08X}", id);
        game::RunOnGame([this, id] {
            auto* actor = game::ActorById(id);
            std::string err;
            if (!actor || !game::Session::Get().Begin(actor, err)) {
                status = err.empty() ? "Could not target actor" : err;
                OC_DEBUG("TryBeginFromSelection failed: {}", status);
                return;
            }
            status.clear();
            OnSessionBegan();
        });
    }

    void App::OnSessionBegan() {
        highlightedCatalogKey_.clear();
        favIndex_ = game::kFavAppend;
        favMeta_ = {};
        favQueryTarget_ = 0;
        favQueryKind_ = -1;
        favQueryPending_ = false;
        wornKind_ = -1;
        wornKindTarget_ = 0;
        wornKindPending_ = false;
        surprisePending_ = false;
        favDelete_ = {};
        favDeleting_ = false;
        kindBusy_ = false;
        unsavedKinds_ = {};
        EnsureCatalog();
        // The editor opens on what they're wearing, so start on that kind.
        const int worn = game::WornOutfitKind(game::ActorById(game::Session::Get().targetId()));
        chestKind = worn >= 0 ? worn : game::kOutfitNormal;
        OC_DEBUG("session began: {} kind={}", game::Session::Get().targetName(), game::OutfitKindName(worn));
        RequestFavoritesRefresh(true);
    }

    void App::SwitchOutfitKind(int kind) {
        if (kindBusy_ || kind == chestKind) {
            return;
        }
        kindBusy_ = true;
        game::RunOnGame([this, kind, targetId = game::Session::Get().targetId()] {
            // chestKind changes together with the draft: until then Apply still saves the old outfit to the old kind.
            const auto show = [this, kind, targetId](bool ok, const game::OutfitMap& stored, const std::string& msg) {
                auto& session = game::Session::Get();
                if (session.targetId() != targetId) {
                    return;  // the new session has reset kindBusy_
                }
                kindBusy_ = false;
                if (!ok) {
                    status = msg;
                    return;
                }
                if (session.dirty()) {
                    unsavedKinds_[static_cast<std::size_t>(chestKind)] =
                        UnsavedOutfit{ session.draft(), session.inventoryPicks() };
                }
                chestKind = kind;
                favIndex_ = game::kFavAppend;
                auto& unsaved = unsavedKinds_[static_cast<std::size_t>(kind)];
                const auto name = game::OutfitKindName(kind);
                if (unsaved) {
                    session.ImportOutfit(unsaved->draft);
                    session.AddInventoryPicks(unsaved->inventoryPicks);
                    unsaved.reset();
                    status = std::format("{}: your unapplied changes", name);
                } else {
                    session.LoadSavedOutfit(stored);
                    status = stored.empty() ? std::format("The {} chest has no clothing in it", name)
                                            : std::format("Showing their {} outfit", name);
                }
                OC_DEBUG("switched to kind={} pieces={} source={}", name, stored.size(), msg);
                RequestFavoritesRefresh(true);
            };
            game::ReadKindAsOutfit(game::ActorById(targetId), kind,
                                   [show](bool ok, game::OutfitMap map, std::string msg) {
                                       game::RunOnGame([show, ok, map = std::move(map), msg = std::move(msg)] {
                                           show(ok, map, msg);
                                       });
                                   });
        });
    }

    void App::DoCancel() {
        game::RunOnGame([this] {
            game::Session::Get().Cancel();
            status = "Cancelled - real NPC unchanged";
            highlightedCatalogKey_.clear();
            favMeta_ = {};
            favQueryTarget_ = 0;
            favQueryKind_ = -1;
            favQueryPending_ = false;
            wornKind_ = -1;
            wornKindTarget_ = 0;
            wornKindPending_ = false;
            surprisePending_ = false;
        });
    }

    void App::HandlePreviewCameraInput() {
        auto& session = game::Session::Get();
        if (!session.active()) {
            return;
        }
        // Always tick so the clone can finish loading 3D under menu pause.
        game::RunOnGame([] { game::Session::Get().TickPreview(); });

        auto& stage = game::PreviewStage::Get();
        if (!stage.presented()) {
            return;
        }
        auto* io = GetIO();
        if (!io) {
            return;
        }
        // Orbit/pan/zoom when the cursor is over the game view, not ImGui widgets.
        if (!io->WantCaptureMouse) {
            const float h = io->DisplaySize.y > 1.0f ? io->DisplaySize.y : 1080.0f;
            const float across = io->MouseDelta.x / h;
            const float down = io->MouseDelta.y / h;
            const bool lmb = IsMouseDown(ImGuiMouseButton_Left);
            const bool rmbDrag = IsMouseDragging(ImGuiMouseButton_Right, 0.0f);
            if (lmb && rmbDrag) {
                stage.Height(down);
            } else if (rmbDrag) {
                stage.Orbit(across, down);
            }
            if (IsMouseDragging(ImGuiMouseButton_Middle, 0.0f)) {
                stage.Pan(across, down);
            }
            if (io->MouseWheel != 0.0f) {
                stage.Zoom(io->MouseWheel);
            }
        }
    }

    bool App::ShowOutfitStrip() const {
        // Only NFF stored followers wearing a Home/Town/Normal outfit are saved to a chest.
        const auto& session = game::Session::Get();
        return session.active() && game::IsNffOutfitEligible(game::ActorById(session.targetId()));
    }

    bool App::ShowNdndFavorites() const { return game::NdndPresent() && ShowOutfitStrip(); }

    int App::UsableOutfitKind(int kind) const {
        if (!ShowOutfitStrip()) {
            return kind;
        }
        return model::NearestOutfitKind(game::NffOutfitKinds(game::ActorById(game::Session::Get().targetId())), kind);
    }

    void App::RequestFavoritesRefresh(bool force) {
        if (!ShowNdndFavorites()) {
            favMeta_ = {};
            favQueryTarget_ = 0;
            favQueryKind_ = -1;
            favQueryPending_ = false;
            wornKind_ = -1;
            wornKindTarget_ = 0;
            wornKindPending_ = false;
            return;
        }
        auto& session = game::Session::Get();
        const auto targetId = session.targetId();
        if (!force && favQueryTarget_ == targetId && favQueryKind_ == chestKind &&
            (favQueryPending_ || favMeta_.valid)) {
            return;
        }
        if (force) {
            favMeta_.valid = false;
        }
        favQueryPending_ = true;
        favQueryTarget_ = targetId;
        favQueryKind_ = chestKind;
        game::RunOnGame([this, targetId, kind = chestKind] {
            auto* actor = game::ActorById(targetId);
            if (!actor) {
                favQueryPending_ = false;
                return;
            }
            game::QueryFavorites(actor, kind, [this, targetId, kind](game::FavMeta meta) {
                game::RunOnGame([this, targetId, kind, meta] {
                    if (game::Session::Get().targetId() != targetId || chestKind != kind) {
                        favQueryPending_ = false;
                        return;
                    }
                    favMeta_ = meta;
                    favQueryPending_ = false;
                    wornKind_ = meta.wornKind;
                    wornKindTarget_ = targetId;
                    wornKindPending_ = false;
                    // Keep selection valid: Empty if under cap, else last filled.
                    // Do not auto-jump categories — empty tabs are how you create the first favorite.

                    if (favIndex_ == game::kFavAppend) {
                        if (favMeta_.count >= favMeta_.max) {
                            favIndex_ = favMeta_.count > 0 ? favMeta_.count - 1 : game::kFavAppend;
                        }
                    } else if (favIndex_ >= favMeta_.count) {
                        favIndex_ = favMeta_.count < favMeta_.max
                                        ? game::kFavAppend
                                        : (favMeta_.count > 0 ? favMeta_.count - 1 : game::kFavAppend);
                    }
                });
            });
        });
    }

    void App::RequestWornKindRefresh(bool force) {
        auto& session = game::Session::Get();
        if (!session.active()) {
            wornKind_ = -1;
            wornKindTarget_ = 0;
            wornKindPending_ = false;
            return;
        }
        const auto targetId = session.targetId();
        if (!force && wornKindPending_) {
            return;
        }
        if (!force && wornKindTarget_ == targetId) {
            return;
        }
        wornKindPending_ = true;
        wornKindTarget_ = targetId;
        game::RunOnGame([this, targetId] {
            auto* actor = game::ActorById(targetId);
            if (!actor) {
                wornKindPending_ = false;
                return;
            }
            game::ResolveWornOutfitKind(actor, [this, targetId](int kind) {
                game::RunOnGame([this, targetId, kind] {
                    if (game::Session::Get().targetId() != targetId) {
                        wornKindPending_ = false;
                        return;
                    }
                    wornKind_ = kind;
                    wornKindTarget_ = targetId;
                    wornKindPending_ = false;
                });
            });
        });
    }

    void App::SelectFavoriteSlot(int index) {
        favIndex_ = index;
        if (index < 0) {
            return;
        }
        // Import filled favorite into the draft so the editor matches the overwrite target.
        game::RunOnGame([this, index, kind = chestKind, targetId = game::Session::Get().targetId()] {
            auto* actor = game::ActorById(targetId);
            if (!actor) {
                return;
            }
            game::ReadFavoriteAsOutfit(actor, kind, index, [this, targetId](game::OutfitMap map) {
                game::RunOnGame([this, targetId, map = std::move(map)] {
                    if (game::Session::Get().targetId() != targetId || map.empty()) {
                        return;
                    }
                    game::Session::Get().ImportOutfit(map);
                    status = "Favorite loaded into draft";
                });
            });
        });
    }

    void App::RequestSurpriseRoll() {
        if (!ShowNdndFavorites() || surprisePending_ || wornKind_ < 0 || wornKind_ != chestKind) {
            return;
        }
        surprisePending_ = true;
        status = "Rolling random outfit...";
        game::RunOnGame([this, kind = chestKind, targetId = game::Session::Get().targetId()] {
            auto* actor = game::ActorById(targetId);
            if (!actor) {
                surprisePending_ = false;
                status = "No target";
                return;
            }
            game::SurpriseRandom(actor, kind, [this, kind, targetId](bool ok, std::string msg) {
                game::RunOnGame([this, kind, targetId, ok, msg = std::move(msg)] {
                    if (game::Session::Get().targetId() != targetId) {
                        surprisePending_ = false;
                        return;
                    }
                    if (!ok) {
                        surprisePending_ = false;
                        status = msg.empty() ? "Surprise failed" : msg;
                        return;
                    }
                    auto* actor = game::ActorById(targetId);
                    if (!actor) {
                        surprisePending_ = false;
                        status = "No target";
                        return;
                    }
                    // Sync draft/preview to NDND's new pick; accept as clean (real already applied).
                    game::ReadPickAsOutfit(actor, kind, [this, targetId](game::OutfitMap map) {
                        game::RunOnGame([this, targetId, map = std::move(map)] {
                            surprisePending_ = false;
                            if (game::Session::Get().targetId() != targetId) {
                                return;
                            }
                            favIndex_ = game::kFavAppend;
                            if (!map.empty()) {
                                game::Session::Get().ImportOutfit(map);
                                game::Session::Get().EndClean();
                            }
                            RequestWornKindRefresh(true);
                            RequestFavoritesRefresh(true);
                            status = "Random outfit applied";
                        });
                    });
                });
            });
        });
    }

    void App::DrawFavoriteDeleteConfirm() {
        if (favDelete_.index < 0) {
            return;
        }
        if (favDelete_.target != game::Session::Get().targetId() || favDelete_.kind != chestKind ||
            (favMeta_.valid && favMeta_.count != favDelete_.shown)) {
            favDelete_ = {};
            return;
        }
        AlignTextToFramePadding();
        TextColored(th::Danger, "Delete %s favorite #%d? This can't be undone.",
                    game::OutfitKindName(favDelete_.kind).c_str(), favDelete_.index + 1);
        SameLine();
        BeginDisabled(kindBusy_ || surprisePending_);
        const bool confirmed = th::GhostButton("Delete##fav");
        EndDisabled();
        if (IsItemHovered()) {
            SetTooltip("What they're wearing and the pieces in their chest don't change");
        }
        SameLine();
        const bool cancel = th::GhostButton("Cancel##fav");
        if (confirmed) {
            RequestFavoriteDelete(favDelete_);
        }
        if (confirmed || cancel) {
            favDelete_ = {};
        }
    }

    void App::RequestFavoriteDelete(const FavDelete& request) {
        favDeleting_ = true;
        kindBusy_ = true;
        status = "Deleting favorite...";
        game::RunOnGame([this, request] {
            game::DeleteFavorite(
                game::ActorById(request.target), request.kind, request.index, request.shown,
                [this, request](bool ok, std::string msg) {
                    game::RunOnGame([this, request, ok, msg = std::move(msg)] {
                        if (game::Session::Get().targetId() != request.target) {
                            return;  // a new session resets the flags
                        }
                        if (ok) {
                            // Keep the same favorite selected under its new number. If it was the deleted one,
                            // select Empty so Apply can't overwrite the favorite that took its place.
                            if (favIndex_ == request.index) {
                                favIndex_ = game::kFavAppend;
                            } else if (favIndex_ > request.index) {
                                --favIndex_;
                            }
                            status = std::format("Deleted {} favorite #{}", game::OutfitKindName(request.kind),
                                                 request.index + 1);
                        } else {
                            status = msg;
                        }
                        RequestFavoritesRefresh(true);
                        favDeleting_ = false;
                        kindBusy_ = false;
                    });
                });
        });
    }

    void App::PersistDraft() {
        game::RunOnGame([this] {
            auto& session = game::Session::Get();
            ChestConfirm request;
            request.target = session.targetId();
            request.kind = chestKind;
            request.favIndex = ShowNdndFavorites() ? favIndex_ : game::kFavNone;
            request.draft = session.draft();
            if (loadClipboardOnApply_) {
                game::Clipboard::Get().Set(request.draft);
            }
            PersistOutfitFor(std::move(request), game::ChestItems::Ask);
        });
    }

    void App::PersistOutfitFor(ChestConfirm request, game::ChestItems choice) {
        auto* actor = game::ActorById(request.target);
        if (!actor) {
            status = "No target";
            return;
        }
        kindBusy_ = true;
        game::PersistOutfit(
            actor, request.draft, request.kind,
            [this, request](bool ok, std::string msg) {
                game::RunOnGame([this, request, ok, msg = std::move(msg)] {
                    kindBusy_ = false;
                    if (ok) {
                        FinishSave(request.kind, msg);
                    } else if (const int others = game::ConfirmCount(msg); others > 0) {
                        const auto& session = game::Session::Get();
                        if (!session.active() || session.targetId() != request.target) {
                            return;  // closed or retargeted while the script ran
                        }
                        status.clear();
                        // The UI thread ignores this until count is set, so set it last.
                        chestConfirm_ = request;
                        chestConfirm_.count = others;
                    } else {
                        status = msg;
                    }
                });
            },
            request.favIndex, choice, false);
    }

    void App::FinishSave(int kind, const std::string& msg) {
        if (game::StoredForLater(msg)) {
            const auto name = game::OutfitKindName(kind);
            game::Session::Get().MarkStored();
            status = std::format("Saved to {}. They'll change when NFF switches to {}", name, name);
        } else {
            game::Session::Get().EndClean();
            status = msg;
        }
        RequestFavoritesRefresh(true);
    }

    void App::DropStaleChestConfirm() {
        if (chestConfirm_.count == 0) {
            return;
        }
        const auto& session = game::Session::Get();
        if (!session.active() || session.targetId() != chestConfirm_.target || chestKind != chestConfirm_.kind ||
            session.draft() != chestConfirm_.draft) {
            chestConfirm_ = {};
        }
    }

    void App::DrawChestConfirm() {
        const int count = chestConfirm_.count;
        AlignTextToFramePadding();
        TextColored(th::Danger, "%s's %s chest has %d other item%s.", game::Session::Get().targetName().c_str(),
                    game::OutfitKindName(chestConfirm_.kind).c_str(), count, count == 1 ? "" : "s");
        auto choice = game::ChestItems::Ask;
        SameLine();
        if (th::PrimaryButton("Keep a Copy")) {
            choice = game::ChestItems::Keep;
        }
        if (IsItemHovered()) {
            SetTooltip("Apply the outfit and move the other items to your inventory");
        }
        SameLine();
        if (th::GhostButton("Destroy")) {
            choice = game::ChestItems::Destroy;
        }
        if (IsItemHovered()) {
            SetTooltip("Apply the outfit and permanently destroy the other items");
        }
        SameLine();
        const bool cancel = th::GhostButton("Cancel##chest");
        if (choice != game::ChestItems::Ask) {
            game::RunOnGame([this, request = chestConfirm_, choice] { PersistOutfitFor(request, choice); });
        }
        if (choice != game::ChestItems::Ask || cancel) {
            chestConfirm_ = {};
            status = cancel ? "Not applied - chest unchanged" : "Applying...";
        }
    }

    void App::DrawNffSlotHint() {
        const auto& session = game::Session::Get();
        if (!game::NeedsNffOutfitSlot(game::ActorById(session.targetId()))) {
            return;
        }
        PushTextWrapPos(0.f);
        // Quotes NFF's English dialogue line ($FF_OutfitCreateMenu).
        TextColored(th::Accent,
                    "%s has no NFF outfit yet. Before using the editor, close it, talk to them, and choose "
                    "\"I'd like to create an outfit for you.\"",
                    session.targetName().c_str());
        PopTextWrapPos();
        Dummy(ImVec2(0, 2));
    }

    void App::DoSave() { PersistDraft(); }

    void App::ApplyPreset(const std::string& name) {
        if (favDeleting_) {
            return;  // loading a preset also saves it to the selected favorite
        }
        model::Preset p;
        std::string err;
        OC_DEBUG("UI Load preset '{}'", name);
        if (!model::LoadPreset(GameDataDir(), name, p, err)) {
            OC_DEBUG("LoadPreset failed: {}", err);
            status = err;
            return;
        }
        OC_DEBUG("LoadPreset ok name='{}' slots={}", p.name, p.slots.size());
        for (const auto& [ck, ref] : p.slots) {
            OC_DEBUG("  preset slot {} -> {}", ck, ref.key());
        }
        const bool persistFav = ShowNdndFavorites();
        game::RunOnGame([this, p, persistFav] {
            auto& s = game::Session::Get();
            OC_DEBUG("applying preset on game thread active={} target={:08X}", s.active(), s.targetId());
            if (!s.active()) {
                OC_DEBUG("preset apply aborted: no active session");
                return;
            }
            s.ClearOutfit();
            auto* data = RE::TESDataHandler::GetSingleton();
            std::size_t applied = 0;
            std::size_t missed = 0;
            for (const auto& [ck, ref] : p.slots) {
                if (!data) {
                    OC_DEBUG("preset apply: no TESDataHandler");
                    break;
                }
                if (auto* form = data->LookupForm(ref.localId, ref.plugin)) {
                    if (auto* armor = form->As<RE::TESObjectARMO>()) {
                        s.Assign(ck, armor);
                        ++applied;
                    } else {
                        OC_DEBUG("preset slot {}: {} not armor", ck, ref.key());
                        ++missed;
                    }
                } else {
                    OC_DEBUG("preset slot {}: LookupForm missed {}", ck, ref.key());
                    ++missed;
                }
            }
            OC_DEBUG("preset apply done applied={} missed={} draft={}", applied, missed, s.draft().size());
            if (persistFav) {
                auto* actor = game::ActorById(s.targetId());
                if (!actor) {
                    status = "No target";
                    return;
                }
                const auto draftCopy = s.draft();
                if (loadClipboardOnApply_) {
                    game::Clipboard::Get().Set(draftCopy);
                }
                kindBusy_ = true;
                game::PersistOutfit(
                    actor, draftCopy, chestKind,
                    [this, kind = chestKind](bool ok, std::string msg) {
                        game::RunOnGame([this, kind, ok, msg = std::move(msg)] {
                            kindBusy_ = false;
                            if (ok) {
                                FinishSave(kind, msg);
                            } else {
                                status = msg;
                            }
                        });
                    },
                    favIndex_, game::ChestItems::Ask, false);
            }
        });
        currentPreset_ = name;
        // Leave the Save As field empty so Load doesn't invite an overwrite.
        presetName[0] = '\0';
        SelectPresetInList(name);
        status = persistFav ? "Preset loaded - applying..." : "Preset loaded";
    }

    bool App::WritePreset(const std::string& name) {
        model::Preset p;
        p.name = name;
        p.slots = game::Session::Get().draft();
        std::string err;
        if (!model::SavePreset(GameDataDir(), p, err)) {
            status = err;
            return false;
        }
        currentPreset_ = name;
        const auto n = (std::min)(name.size(), sizeof(presetName) - 1);
        name.copy(presetName, n);
        presetName[n] = '\0';
        presetNames_ = model::ListPresets(GameDataDir());
        SelectPresetInList(name);
        return true;
    }

    void App::SelectPresetInList(const std::string& name) {
        presetIndex_ = -1;
        for (int i = 0; i < static_cast<int>(presetNames_.size()); ++i) {
            if (presetNames_[i] == name) {
                presetIndex_ = i;
                break;
            }
        }
    }

    void App::DrawTargetBar() {
        if (refreshTargets_) {
            targetComboCache_ = game::NearbyActors();
            if (auto cross = game::CrosshairActor()) {
                std::erase_if(targetComboCache_, [&](const game::ActorInfo& a) { return a.id == cross->id; });
                targetComboCache_.insert(targetComboCache_.begin(), *cross);
            }
            refreshTargets_ = false;
        }

        th::SectionLabel("TARGET");
        SameLine();
        SetNextItemWidth(220.f);
        const char* current =
            game::Session::Get().active() ? game::Session::Get().targetName().c_str() : "Select nearby...";
        if (BeginCombo("##target", current)) {
            for (const auto& a : targetComboCache_) {
                PushID(static_cast<int>(a.id));
                if (Selectable(a.name.c_str(), a.id == game::Session::Get().targetId())) {
                    TryBeginFromSelection(a.id);
                }
                PopID();
            }
            EndCombo();
        }

        if (game::Session::Get().active()) {
            SameLine();
            if (th::GhostButton("Strip")) {
                game::RunOnGame([] { game::Session::Get().ClearOutfit(); });
            }
            SameLine();
            if (th::GhostButton("Reset")) {
                OC_DEBUG("UI Reset worn clicked");
                game::RunOnGame([] { game::Session::Get().ImportWornFromSnapshot(); });
            }
            if (IsItemHovered()) {
                SetTooltip("Restore what they wore when you opened the editor");
            }
            SameLine();
            if (th::GhostButton("Default")) {
                OC_DEBUG("UI Load default outfit clicked");
                status = "Loading default...";
                game::RunOnGame([this] {
                    game::Session::Get().ImportDefaultOutfit([this](bool ok, std::string msg) {
                        status = ok ? msg : (msg.empty() ? "No default outfit" : msg);
                    });
                });
            }
            if (IsItemHovered()) {
                SetTooltip("Load their original default outfit\n"
                           "(NFF baseOutfits - what they wear outdoors when Normal is empty).\n"
                           "Not the current Home/Town/Normal chest.");
            }
            if (game::Assignments::Get().Has(game::Session::Get().targetId())) {
                SameLine();
                if (th::GhostButton("Release")) {
                    game::RunOnGame([this, id = game::Session::Get().targetId()] {
                        if (game::Assignments::Get().Release(game::ActorById(id))) {
                            TryBeginFromSelection(id);
                            // Runs after the reopen above, which clears status on success.
                            game::RunOnGame([this] {
                                if (status.empty()) {
                                    status = "Released: back to their own outfit";
                                }
                            });
                        }
                    });
                }
                if (IsItemHovered()) {
                    SetTooltip("Stop keeping this outfit on them.\n"
                               "Removes the pieces Outfit Cannon added and puts their default outfit back on.\n"
                               "Pieces you gave them from your inventory come back to you.\n"
                               "Unapplied changes are discarded.");
                }
            }

            if (chestConfirm_.count > 0) {
                DrawChestConfirm();
                return;
            }

            SameLine();
            // Auto-size to label width — fixed widths were clipping button labels.
            const float pad = GetStyle()->FramePadding.x * 2.f;
            const float gap = GetStyle()->ItemSpacing.x;
            const float checkW = GetFrameHeight() + gap + CalcTextSize("Load clipboard").x;
            const float cluster =
                CalcTextSize("Cancel").x + CalcTextSize("Apply").x + checkW + pad * 2.f + gap * 2.f;
            const float right = GetContentRegionAvail().x;
            if (right > cluster + 8.f) {
                SetCursorPosX(GetCursorPosX() + right - cluster);
            }
            if (th::GhostButton("Cancel")) {
                DoCancel();
            }
            SameLine();
            Checkbox("Load clipboard", &loadClipboardOnApply_);
            if (IsItemHovered()) {
                SetTooltip("Also copy this outfit into the clipboard when applying");
            }
            SameLine();
            BeginDisabled(favDeleting_);
            if (th::PrimaryButton("Apply")) {
                DoSave();
            }
            EndDisabled();
        }
    }

    App::SlotDisplay App::ResolveSlotDisplay(const model::SlotInfo& slot, std::uint32_t previewMask) const {
        auto& session = game::Session::Get();
        SlotDisplay d;
        d.selected = session.selectedSlot() == slot.ckIndex;
        d.occupy = (previewMask & slot.bit) != 0;
        d.locked = session.IsSlotLocked(slot.ckIndex);
        d.managed = slot.managed;
        auto it = session.draft().find(slot.ckIndex);
        if (it != session.draft().end() && !it->second.empty()) {
            d.inDraft = true;
            d.draftKey = it->second.key();
        }
        if (d.occupy && session.hasPreview()) {
            auto* armor =
                RE::TESDataHandler::GetSingleton()->LookupForm(session.preview().localId, session.preview().plugin);
            const char* n = armor ? armor->GetName() : session.preview().key().c_str();
            d.owned = n && *n ? n : "?";
            d.value = d.owned.c_str();
        } else if (d.inDraft) {
            auto* armor = RE::TESDataHandler::GetSingleton()->LookupForm(it->second.localId, it->second.plugin);
            const char* n = armor ? armor->GetName() : it->second.key().c_str();
            d.owned = n && *n ? n : "?";
            d.value = d.owned.c_str();
        }
        d.empty = !d.inDraft && !d.occupy;
        return d;
    }

    void App::SelectAnySlot() {
        game::Session::Get().SetSelectedSlot(model::kAnySlot);
        highlightedCatalogKey_.clear();
        scrollCatalogPending_ = false;
        scrollToCatalogKey_.clear();
    }

    void App::HandleSlotResult(std::uint32_t ck, const theme::SlotCardResult& res, bool inDraft,
                               const std::string& draftKey) {
        auto& session = game::Session::Get();
        if (res.toggleLock) {
            session.ToggleSlotLocked(ck);
        }
        if (res.selected) {
            session.SetSelectedSlot(ck);
            if (inDraft) {
                highlightedCatalogKey_ = draftKey;
                scrollToCatalogKey_ = highlightedCatalogKey_;
                scrollCatalogPending_ = true;
            } else {
                highlightedCatalogKey_.clear();
                scrollToCatalogKey_.clear();
                scrollCatalogPending_ = false;
            }
        }
        if (res.clear) {
            if (session.selectedSlot() == ck) {
                highlightedCatalogKey_.clear();
                scrollToCatalogKey_.clear();
                scrollCatalogPending_ = false;
            }
            game::RunOnGame([ck] { game::Session::Get().ClearSlot(ck); });
        }
    }

    void App::EnsurePaperDollTexture() {
        if (paperDollTexTried_) {
            return;
        }
        paperDollTexTried_ = true;
        const auto path = (GameDataDir() / paperdoll::kTextureRelPath).string();
        paperDollTex_ = SKSEMenuFramework::LoadTexture(path);
        if (!paperDollTex_) {
            // Fallback: Data-relative path some Menu Framework builds expect.
            paperDollTex_ = SKSEMenuFramework::LoadTexture(paperdoll::kTextureRelPath);
        }
        if (!paperDollTex_) {
            logger::warn("Paper doll texture missing: {}", path);
        }
    }

    void App::DrawOutfitListView(std::uint32_t previewMask) {
        auto& session = game::Session::Get();
        const float gap = 5.f;
        const float avail = GetContentRegionAvail().x;
        const float cardW = (avail - gap) * 0.5f;
        const float cardH = th::SlotCardHeight("Ww Ww Ww Ww Ww Ww Ww Ww", false, cardW, true);
        int i = 0;
        {
            const bool selected = model::IsAnySlot(session.selectedSlot());
            auto res = th::SlotCard("slotAny", "Any", "Search all...", false, false, selected, false, true, false, false,
                                    cardW, cardH);
            if (res.selected) {
                SelectAnySlot();
            }
            ++i;
        }
        for (const auto& slot : model::AllSlots()) {
            if (i % 2 == 1) {
                SameLine(0.f, gap);
            }
            const auto d = ResolveSlotDisplay(slot, previewMask);
            const auto id = std::format("slot{}", slot.ckIndex);
            const auto label = std::format("{} {}", slot.ckIndex, slot.name);
            auto res = th::SlotCard(id.c_str(), label.c_str(), d.value, d.empty, d.inDraft, d.selected, d.occupy,
                                    d.managed, d.locked, true, cardW, cardH);
            HandleSlotResult(slot.ckIndex, res, d.inDraft, d.draftKey);
            ++i;
        }
    }

    void App::DrawOutfitDollView(std::uint32_t previewMask) {
        auto& session = game::Session::Get();
        EnsurePaperDollTexture();

        const float availW = GetContentRegionAvail().x;
        {
            const bool selected = model::IsAnySlot(session.selectedSlot());
            auto res = th::SlotChip("dollAny", "Any", "Search all...", false, false, selected, false, true, false, false,
                                    availW);
            if (res.selected) {
                SelectAnySlot();
                dollRegionOpen_ = -1;
            }
        }
        Dummy(ImVec2(0, 2));

        const float bodyAvailH = GetContentRegionAvail().y;
        const float bodyAvailW = availW;

        // Chip / hub sizes track panel width so the doll grows with the window.
        const float uiScale = std::clamp(bodyAvailW / 360.f, 0.85f, 1.45f);
        const float chipW = std::clamp(84.f * uiScale, 72.f, 112.f);
        const float chipH = th::SlotChipHeight();
        const float hubSz = th::RegionHubSize() * uiScale;

        // Radius large enough that n chips on a full circle don't sit on top of each other.
        const int maxFan = paperdoll::MaxSlotsInAnyRegion();
        const float chipExtent = std::hypot(chipW * 0.5f, chipH * 0.5f) * 2.f;
        constexpr float kPi = 3.14159265f;
        const float spacingRadius = (static_cast<float>(maxFan) * chipExtent) / (2.f * kPi);
        const float fanRadius = std::max({ spacingRadius * 1.15f, hubSz * 0.5f + chipExtent * 0.55f + 18.f * uiScale,
                                           96.f * uiScale });

        // Fill the remaining child — no fan-ring padding (fans overlay; cursor is restored).
        constexpr float kNatW = 360.f;
        constexpr float kNatH = 484.f;
        const float otherHubPad = hubSz * 0.55f;  // Other hub sits near the feet
        float imgH = std::max(80.f, bodyAvailH - otherHubPad);
        float imgW = imgH * (kNatW / kNatH);
        if (imgW > bodyAvailW) {
            imgW = bodyAvailW;
            imgH = imgW * (kNatH / kNatW);
        }

        const ImVec2 bodyOrigin = GetCursorScreenPos();
        const float contentH = imgH + otherHubPad;
        Dummy(ImVec2(bodyAvailW, contentH));
        const ImVec2 layoutEnd = GetCursorScreenPos();

        const float imgX = bodyOrigin.x + (bodyAvailW - imgW) * 0.5f;
        const float imgY = bodyOrigin.y;
        const ImVec2 imgMin{imgX, imgY};
        const ImVec2 imgMax{imgX + imgW, imgY + imgH};

        if (paperDollTex_) {
            auto* dl = GetWindowDrawList();
            ImDrawListManager::AddImage(dl, paperDollTex_, imgMin, imgMax, ImVec2(0, 0), ImVec2(1, 1),
                                        IM_COL32(255, 255, 255, 235));
        } else {
            auto* dl = GetWindowDrawList();
            ImDrawListManager::AddRect(dl, imgMin, imgMax, th::U32(th::Border), 6.f, 0, 1.f);
            const char* miss = "body art missing";
            const ImVec2 ts = CalcTextSize(miss);
            ImDrawListManager::AddText(dl, ImVec2(imgMin.x + (imgW - ts.x) * 0.5f, imgMin.y + imgH * 0.45f),
                                       th::U32(th::Muted), miss);
        }

        bool closeRegion = false;
        if (dollRegionOpen_ >= 0 && IsMouseClicked(ImGuiMouseButton_Left) && !IsAnyItemHovered()) {
            closeRegion = true;
        }

        struct HubGeom {
            float x = 0.f;
            float y = 0.f;
            int filled = 0;
            bool hasSelected = false;
            bool hasOccupy = false;
            bool pressed = false;
            bool open = false;
            bool dimmed = false;
        };
        const auto regions = paperdoll::Regions();
        std::vector<HubGeom> hubs(regions.size());

        // Pass 1: region hubs. AllowOverlap so fan chips submitted later own the click.
        for (int ri = 0; ri < static_cast<int>(regions.size()); ++ri) {
            const auto& region = regions[ri];
            auto& hub = hubs[ri];
            for (int si = 0; si < region.slotCount; ++si) {
                const auto* slot = model::FindSlot(region.slots[si]);
                if (!slot) {
                    continue;
                }
                const auto d = ResolveSlotDisplay(*slot, previewMask);
                if (d.inDraft) {
                    ++hub.filled;
                }
                if (d.selected) {
                    hub.hasSelected = true;
                }
                if (d.occupy) {
                    hub.hasOccupy = true;
                }
            }

            hub.x = imgMin.x + region.nx * imgW - hubSz * 0.5f;
            hub.y = imgMin.y + region.ny * imgH - hubSz * 0.5f;
            hub.x = std::clamp(hub.x, bodyOrigin.x, bodyOrigin.x + bodyAvailW - hubSz);
            hub.y = std::clamp(hub.y, bodyOrigin.y, bodyOrigin.y + contentH - hubSz);

            hub.open = dollRegionOpen_ == ri;
            hub.dimmed = dollRegionOpen_ >= 0 && !hub.open;
            SetCursorScreenPos(ImVec2(hub.x, hub.y));
            PushID(region.id);
            const ImVec2 hubP0 = GetCursorScreenPos();
            hub.pressed = InvisibleButton("##hubHit", ImVec2(hubSz, hubSz), ImGuiButtonFlags_AllowOverlap);
            const bool hubHovered = IsItemHovered();
            {
                auto* dl = GetWindowDrawList();
                const ImVec2 center{hubP0.x + hubSz * 0.5f, hubP0.y + hubSz * 0.5f};
                ImVec4 fill = th::Panel2;
                fill.w = hub.dimmed ? 0.35f : 0.95f;
                if (hub.open || hub.hasSelected) {
                    fill = th::Selected;
                    fill.w = hub.dimmed ? 0.4f : fill.w;
                } else if (hubHovered && !hub.dimmed) {
                    fill = th::SelectedHover;
                }
                ImU32 borderCol =
                    th::U32(hub.dimmed ? ImVec4(th::Border.x, th::Border.y, th::Border.z, 0.4f) : th::Border);
                float borderThick = 1.5f;
                if (hub.open || hub.hasOccupy) {
                    borderCol = th::U32(th::Accent);
                    borderThick = 2.f;
                } else if (hub.hasSelected) {
                    borderCol = th::U32(th::Accent);
                }
                ImDrawListManager::AddCircleFilled(dl, center, hubSz * 0.5f - 1.f, th::U32(fill), 28);
                ImDrawListManager::AddCircle(dl, center, hubSz * 0.5f - 1.f, borderCol, 28, borderThick);
                const ImVec4 labelCol =
                    hub.dimmed ? ImVec4(th::Muted.x, th::Muted.y, th::Muted.z, 0.45f) : th::Text;
                const ImVec4 countCol =
                    hub.dimmed ? ImVec4(th::Muted.x, th::Muted.y, th::Muted.z, 0.35f) : th::Muted;
                const ImVec2 labelSz = CalcTextSize(region.label);
                ImDrawListManager::AddText(dl, ImVec2(center.x - labelSz.x * 0.5f, center.y - GetTextLineHeight() * 0.85f),
                                           th::U32(labelCol), region.label);
                char countBuf[16];
                std::snprintf(countBuf, sizeof(countBuf), "%d/%d", hub.filled, region.slotCount);
                const ImVec2 countSz = CalcTextSize(countBuf);
                ImDrawListManager::AddText(dl, ImVec2(center.x - countSz.x * 0.5f, center.y + 1.f), th::U32(countCol),
                                           countBuf);
                if (hubHovered && !hub.dimmed) {
                    SetTooltip("%s - click to %s slots", region.label, hub.open ? "hide" : "show");
                }
            }
            PopID();
        }

        // Pass 2: fan chips after hubs (visual + hit topmost).
        bool fanAteInput = false;
        if (dollRegionOpen_ >= 0 && dollRegionOpen_ < static_cast<int>(regions.size())) {
            const int ri = dollRegionOpen_;
            const auto& region = regions[ri];
            const auto& hub = hubs[ri];
            const ImVec2 hubCenter{hub.x + hubSz * 0.5f, hub.y + hubSz * 0.5f};
            auto* dl = GetWindowDrawList();
            const int n = region.slotCount;
            const float sweep = std::clamp(region.fanSweep, 1.f, 360.f);
            // Arc length (not full circumference) drives radius so chips don't overlap on a short sweep.
            const float arcFrac = sweep / 360.f;
            const float arcRadius =
                (static_cast<float>(n) * chipExtent) / (2.f * kPi * arcFrac) * 1.15f;
            const float regionRadius = std::max(fanRadius * (0.75f + 0.25f * arcFrac), arcRadius);
            for (int si = 0; si < n; ++si) {
                const auto* slot = model::FindSlot(region.slots[si]);
                if (!slot) {
                    continue;
                }
                float deg = region.fanDeg;
                if (n > 1) {
                    if (sweep >= 359.f) {
                        deg = region.fanDeg + (360.f * static_cast<float>(si) / static_cast<float>(n));
                    } else {
                        deg = region.fanDeg - sweep * 0.5f +
                              sweep * (static_cast<float>(si) / static_cast<float>(n - 1));
                    }
                }
                const float rad = deg * 0.01745329251f;
                const float cx = hubCenter.x + std::cos(rad) * regionRadius;
                const float cy = hubCenter.y + std::sin(rad) * regionRadius;

                ImDrawListManager::AddLine(dl, hubCenter, ImVec2(cx, cy),
                                           th::U32(ImVec4(th::Accent.x, th::Accent.y, th::Accent.z, 0.55f)), 1.5f);

                float x = cx - chipW * 0.5f;
                float y = cy - chipH * 0.5f;
                const float minX = bodyOrigin.x;
                const float maxX = bodyOrigin.x + bodyAvailW - chipW;
                const float minY = bodyOrigin.y;
                const float maxY = bodyOrigin.y + contentH - chipH;
                if (maxX > minX) {
                    x = std::clamp(x, minX, maxX);
                }
                if (maxY > minY) {
                    y = std::clamp(y, minY, maxY);
                }
                SetCursorScreenPos(ImVec2(x, y));
                const auto d = ResolveSlotDisplay(*slot, previewMask);
                const auto id = std::format("dollFan{}{}", region.id, slot->ckIndex);
                auto res = th::SlotChip(id.c_str(), slot->name, d.value, d.empty, d.inDraft, d.selected, d.occupy,
                                        d.managed, d.locked, true, chipW, true);
                if (IsItemHovered() || res.selected || res.clear || res.toggleLock) {
                    fanAteInput = true;
                }
                HandleSlotResult(slot->ckIndex, res, d.inDraft, d.draftKey);
            }
        }

        // Apply hub clicks only if a fan chip didn't take the input this frame.
        if (!fanAteInput) {
            for (int ri = 0; ri < static_cast<int>(regions.size()); ++ri) {
                const auto& hub = hubs[ri];
                if (!hub.pressed) {
                    continue;
                }
                if (!hub.dimmed) {
                    dollRegionOpen_ = hub.open ? -1 : ri;
                } else {
                    dollRegionOpen_ = ri;
                }
                closeRegion = false;
            }
        }

        // Absolute hubs/fans must not grow the scroll region.
        SetCursorScreenPos(layoutEnd);

        if (closeRegion) {
            dollRegionOpen_ = -1;
        }
    }

    void App::DrawOutfitPanel() {
        auto& session = game::Session::Get();
        // Doll needs width for a 360° fan; grow with the window.
        const float winW = GetWindowSize().x;
        const float panelW =
            outfitViewTab_ == 1 ? std::clamp(winW * 0.42f, 380.f, 560.f) : 320.f;
        BeginChild("outfit", ImVec2(panelW, 0), ImGuiChildFlags_Border);

        Dummy(ImVec2(0, 2));
        th::SectionLabel("OUTFIT");
        SameLine();
        const std::size_t filled = session.DraftPieceCount();
        TextDisabled("%zu piece%s", filled, filled == 1 ? "" : "s");
        if (const auto yours = session.InventoryPieceCount(); yours > 0) {
            SameLine();
            TextColored(th::Accent, "%zu from your inventory", yours);
            if (IsItemHovered()) {
                SetTooltip("Apply takes these out of your inventory");
            }
        }

        // Clipboard + presets under the slot views. Reserve matches drawn rows (no spare gap).
        const float row = GetFrameHeightWithSpacing();
        const float sep = GetStyle()->ItemSpacing.y * 2.f + 1.f;
        // CLIPBOARD+buttons, name, Save/Save As, Load — four frame rows after the separator.
        const float controlsH = row * 4.f + sep;
        const ImGuiWindowFlags slotsFlags =
            outfitViewTab_ == 1 ? ImGuiWindowFlags_NoScrollbar : ImGuiWindowFlags_None;
        BeginChild("slots", ImVec2(0, -controlsH), ImGuiChildFlags_None, slotsFlags);

        const std::uint32_t previewMask = session.hasPreview() ? session.previewMask() : hoverSlotMask_;
        if (BeginTabBar("##outfitView", ImGuiTabBarFlags_None)) {
            if (BeginTabItem("List")) {
                outfitViewTab_ = 0;
                DrawOutfitListView(previewMask);
                EndTabItem();
            }
            if (BeginTabItem("Doll")) {
                outfitViewTab_ = 1;
                DrawOutfitDollView(previewMask);
                EndTabItem();
            }
            EndTabBar();
        }

        EndChild();

        Separator();
        th::SectionLabel("CLIPBOARD");
        SameLine();
        const float clipW = (GetContentRegionAvail().x - GetStyle()->ItemSpacing.x) * 0.5f;
        if (th::GhostButton("Copy", ImVec2(clipW, 0))) {
            game::Clipboard::Get().Set(session.draft());
            status = "Copied to clipboard";
        }
        if (IsItemHovered()) {
            SetTooltip("Copy outfit to clipboard - load it with the Outfit Cannon");
        }
        SameLine();
        BeginDisabled(game::Clipboard::Get().empty());
        if (th::GhostButton("Paste", ImVec2(clipW, 0))) {
            const auto map = game::Clipboard::Get().map();
            game::RunOnGame([map] { game::Session::Get().ImportOutfit(map); });
            status = "Pasted from clipboard";
        }
        EndDisabled();
        if (IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            SetTooltip(game::Clipboard::Get().empty()
                           ? "Clipboard empty - fill it with Vacuum or Copy"
                           : "Paste clipboard into draft - set by Vacuum or Copy");
        }

        // Presets: name, Save/Save As, Load combo.
        PushItemWidth(-1.f);
        InputTextWithHint("##preset", "New preset name...", presetName, sizeof(presetName));
        PopItemWidth();
        const float half = (GetContentRegionAvail().x - GetStyle()->ItemSpacing.x) * 0.5f;
        BeginDisabled(currentPreset_.empty());
        if (th::GhostButton("Save", ImVec2(half, 0))) {
            if (WritePreset(currentPreset_)) {
                status = std::format("Updated '{}'", currentPreset_);
            }
        }
        EndDisabled();
        SameLine();
        if (th::GhostButton("Save As", ImVec2(half, 0))) {
            if (presetName[0] == '\0') {
                status = "Enter a new name for Save As";
            } else if (std::find(presetNames_.begin(), presetNames_.end(), presetName) !=
                       presetNames_.end()) {
                status = std::format("'{}' already exists - choose a new name", presetName);
            } else if (WritePreset(presetName)) {
                status = std::format("Saved '{}'", currentPreset_);
            }
        }
        const char* loadPreview = !currentPreset_.empty()
                                      ? currentPreset_.c_str()
                                      : (presetIndex_ >= 0 && presetIndex_ < static_cast<int>(presetNames_.size())
                                             ? presetNames_[presetIndex_].c_str()
                                             : "Load...");
        PushItemWidth(-1.f);
        if (BeginCombo("##loadpreset", loadPreview)) {
            for (int pi = 0; pi < static_cast<int>(presetNames_.size()); ++pi) {
                if (Selectable(presetNames_[pi].c_str(), presetIndex_ == pi)) {
                    ApplyPreset(presetNames_[pi]);
                }
            }
            EndCombo();
        }
        PopItemWidth();
        EndChild();
    }

    void App::DrawCatalogPanel() {
        auto& session = game::Session::Get();
        BeginChild("catalog", ImVec2(0, 0), ImGuiChildFlags_Border);
        const bool anySlot = model::IsAnySlot(session.selectedSlot());
        const auto* slot = anySlot ? nullptr : model::FindSlot(session.selectedSlot());

        Dummy(ImVec2(0, 2));
        th::SectionLabel("CATALOG");
        SameLine();
        if (anySlot) {
            TextColored(th::Accent, "Any");
        } else if (slot) {
            TextColored(th::Accent, "%u %s", slot->ckIndex, slot->name);
        } else {
            TextColored(th::Accent, "?");
        }
        // Prior-frame match counts (updated after FilterGrouped below).
        SameLine();
        {
            std::string countLabel;
            if (catalogVersionCount_ == catalogMatchCount_) {
                countLabel = std::format("{} match{}", catalogMatchCount_, catalogMatchCount_ == 1 ? "" : "es");
            } else {
                countLabel = std::format("{} items · {} versions", catalogMatchCount_, catalogVersionCount_);
            }
            const float countW = CalcTextSize(countLabel.c_str()).x;
            const float right = GetCursorPosX() + GetContentRegionAvail().x;
            SetCursorPosX(right - countW);
            TextDisabled("%s", countLabel.c_str());
        }

        // bit 0 = no slot filter (Any); otherwise only pieces that touch the selected biped.
        const auto bit = slot ? slot->bit : 0u;
        const bool femaleTarget = session.targetFemale();

        PushItemWidth(-1.f);
        InputTextWithHint("##search", anySlot ? "Search all armor..." : "Search armor...", searchBuf, sizeof(searchBuf));
        PopItemWidth();

        if (Checkbox("My inventory", &inventoryOnly)) {
            catalogCacheValid_ = false;
            ownedNextRefresh_ = 0.0;
        }
        if (IsItemHovered()) {
            SetTooltip("Show only armor you're carrying.\n"
                       "Pieces you pick from this list leave your inventory when you Apply.\n"
                       "Pieces picked with this off are new copies.");
        }
        if (inventoryOnly) {
            SameLine();
            if (Checkbox("Show favorited", &showFavorited)) {
                ownedNextRefresh_ = 0.0;
            }
            if (IsItemHovered()) {
                SetTooltip("Also list items you've favorited in your inventory.");
            }
            RefreshOwnedArmor();
        }
        const auto* owned = inventoryOnly ? &ownedArmor_ : nullptr;

        // PluginsForSlot only depends on biped + Slot Specific — refresh before the combo draws.
        if (!catalogCacheValid_ || cachedCatalogBit_ != bit || cachedSlotSpecific_ != slotSpecific) {
            cachedSources_ = game::Catalog::Get().PluginsForSlot(bit, slotSpecific, owned);
            bool filterStillValid = pluginFilter.empty();
            for (const auto& src : cachedSources_) {
                if (!pluginFilter.empty() && pluginFilter == src.plugin) {
                    filterStillValid = true;
                    break;
                }
            }
            if (!filterStillValid) {
                pluginFilter.clear();
            }
            // Groups cache is stale whenever sources inputs change.
            catalogCacheValid_ = false;
            cachedCatalogBit_ = bit;
            cachedSlotSpecific_ = slotSpecific;
        }

        PushItemWidth(GetContentRegionAvail().x * 0.48f);
        {
            std::size_t allCount = 0;
            std::size_t selectedCount = 0;
            for (const auto& src : cachedSources_) {
                allCount += src.count;
                if (!pluginFilter.empty() && src.plugin == pluginFilter) {
                    selectedCount = src.count;
                }
            }
            std::string sourcePreview = pluginFilter.empty() ? std::format("All sources ({})", allCount)
                                                             : std::format("{} ({})", pluginFilter, selectedCount);
            if (BeginCombo("##source", sourcePreview.c_str(), ImGuiComboFlags_HeightLarge)) {
                if (IsWindowAppearing()) {
                    sourceSearchBuf[0] = '\0';
                    SetKeyboardFocusHere();
                }
                InputTextWithHint("##source_search", "Search sources...", sourceSearchBuf, sizeof(sourceSearchBuf));

                auto lower = [](std::string_view s) {
                    std::string o(s);
                    for (char& c : o) {
                        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    }
                    return o;
                };
                const std::string sourceQuery = lower(sourceSearchBuf);

                auto allLabel = std::format("All sources ({})", allCount);
                if (Selectable(allLabel.c_str(), pluginFilter.empty())) {
                    pluginFilter.clear();
                }
                for (const auto& src : cachedSources_) {
                    if (!sourceQuery.empty() && lower(src.plugin).find(sourceQuery) == std::string::npos) {
                        continue;
                    }
                    auto label = std::format("{} ({})", src.plugin, src.count);
                    if (Selectable(label.c_str(), pluginFilter == src.plugin)) {
                        pluginFilter = src.plugin;
                    }
                }
                EndCombo();
            }
        }
        PopItemWidth();
        SameLine();
        Checkbox("Slot Specific", &slotSpecific);

        // FilterGrouped only when search / source / slot toggles change.
        const bool groupsHit = catalogCacheValid_ && cachedFemaleTarget_ == femaleTarget && cachedSearch_ == searchBuf &&
                               cachedPluginFilter_ == pluginFilter && cachedCatalogBit_ == bit &&
                               cachedSlotSpecific_ == slotSpecific;
        if (!groupsHit) {
            // Slot Specific may have flipped in the checkbox above — keep sources in sync.
            if (cachedSlotSpecific_ != slotSpecific || cachedCatalogBit_ != bit) {
                cachedSources_ = game::Catalog::Get().PluginsForSlot(bit, slotSpecific, owned);
                cachedCatalogBit_ = bit;
                cachedSlotSpecific_ = slotSpecific;
            }
            cachedFemaleTarget_ = femaleTarget;
            cachedSearch_ = searchBuf;
            cachedPluginFilter_ = pluginFilter;
            cachedGroups_ = game::Catalog::Get().FilterGrouped(bit, searchBuf, femaleTarget, pluginFilter,
                                                              slotSpecific, owned);
            cachedPieceCount_ = 0;
            for (const auto& g : cachedGroups_) {
                cachedPieceCount_ += g.variants.size();
            }
            catalogCacheValid_ = true;
        }

        const auto& groups = cachedGroups_;

        auto assignItem = [this](const game::CatalogItem* item) {
            if (!item) {
                return;
            }
            highlightedCatalogKey_ = item->ref.key();
            hoverSlotMask_ = 0;
            previewCatalogKey_.clear();
            OC_DEBUG("UI catalog pick '{}' slot {} {}", item->name, game::Session::Get().selectedSlot(), item->ref.key());
            game::RunOnGame([ref = item->ref, ck = game::Session::Get().selectedSlot(),
                             fromInventory = inventoryOnly] {
                auto* data = RE::TESDataHandler::GetSingleton();
                if (!data) {
                    OC_DEBUG("catalog Assign: no TESDataHandler");
                    return;
                }
                if (auto* form = data->LookupForm(ref.localId, ref.plugin)) {
                    if (auto* armor = form->As<RE::TESObjectARMO>()) {
                        game::Session::Get().Assign(ck, armor, fromInventory);
                    } else {
                        OC_DEBUG("catalog Assign: {} not armor", ref.key());
                    }
                } else {
                    OC_DEBUG("catalog Assign: LookupForm missed {}", ref.key());
                }
            });
        };

        const auto ownedNote = [&](const game::CatalogItem* item) -> std::string {
            const auto it = owned ? owned->find(item->ref.key()) : ownedArmor_.end();
            return it != ownedArmor_.end() && it->second > 1 ? std::format(" · you have {}", it->second) : "";
        };

        auto preferVariant = [](const game::CatalogGroup& g) -> const game::CatalogItem* {
            if (g.base) {
                return g.base;
            }
            return g.variants.empty() ? nullptr : g.variants.front();
        };

        // Prefer draft for the selected slot; fall back to last catalog pick (Assign is async).
        std::string assignedKey = highlightedCatalogKey_;
        if (!anySlot) {
            auto dit = session.draft().find(session.selectedSlot());
            if (dit != session.draft().end() && !dit->second.empty()) {
                assignedKey = dit->second.key();
            }
        }
        auto isAssigned = [&](const game::CatalogItem* item) {
            return item && !assignedKey.empty() && item->ref.key() == assignedKey;
        };
        auto maybeScrollTo = [this](bool match) {
            if (!match || !scrollCatalogPending_) {
                return;
            }
            SetScrollHereY(0.35f);
            scrollCatalogPending_ = false;
            scrollToCatalogKey_.clear();
        };

        // Expand a collapsed family so the assigned / scroll target row actually exists.
        if (scrollCatalogPending_ && !scrollToCatalogKey_.empty()) {
            for (const auto& group : groups) {
                if (group.variants.size() <= 1) {
                    continue;
                }
                for (const auto* item : group.variants) {
                    if (item && item->ref.key() == scrollToCatalogKey_) {
                        expandedCatalogGroups_.insert(group.groupKey);
                        break;
                    }
                }
            }
        }

        // Flatten visible rows (cheap) so ListClipper can skip off-screen widgets.
        catalogVisRows_.clear();
        catalogVisRows_.reserve(groups.size());
        int scrollVisIdx = -1;
        for (std::uint32_t gi = 0; gi < groups.size(); ++gi) {
            const auto& group = groups[gi];
            const bool multi = group.variants.size() > 1;
            if (!multi) {
                const auto* item = preferVariant(group);
                if (!item) {
                    continue;
                }
                if (scrollCatalogPending_ && item->ref.key() == scrollToCatalogKey_) {
                    scrollVisIdx = static_cast<int>(catalogVisRows_.size());
                }
                catalogVisRows_.push_back(CatalogVisRow{CatalogVisRow::Kind::Single, gi, 0});
                continue;
            }
            const bool expanded = expandedCatalogGroups_.contains(group.groupKey);
            if (scrollCatalogPending_ && !expanded) {
                for (const auto* v : group.variants) {
                    if (v && v->ref.key() == scrollToCatalogKey_) {
                        scrollVisIdx = static_cast<int>(catalogVisRows_.size());
                        break;
                    }
                }
            }
            catalogVisRows_.push_back(CatalogVisRow{CatalogVisRow::Kind::Group, gi, 0});
            if (!expanded) {
                continue;
            }
            for (std::uint32_t vi = 0; vi < group.variants.size(); ++vi) {
                const auto* item = group.variants[vi];
                if (!item) {
                    continue;
                }
                if (scrollCatalogPending_ && item->ref.key() == scrollToCatalogKey_) {
                    scrollVisIdx = static_cast<int>(catalogVisRows_.size());
                }
                catalogVisRows_.push_back(CatalogVisRow{CatalogVisRow::Kind::Variant, gi, vi});
            }
        }

        BeginChild("rows", ImVec2(0, 0), ImGuiChildFlags_None);
        const float rowW = GetContentRegionAvail().x;
        // Fixed estimate: 1 name line + meta. Wrapped names skew scroll a little; clipper stays cheap.
        const float rowH = th::CatalogRowHeight("Ag", "plugin · slots", rowW, 0.f);
        bool anyHover = false;
        if (groups.empty()) {
            Dummy(ImVec2(0, 24));
            TextDisabled(inventoryOnly && !showFavorited
                             ? "Nothing you're carrying matches - try another slot, or turn on Show favorited."
                         : inventoryOnly
                             ? "Nothing you're carrying matches - try another slot, or turn off My inventory."
                             : "No pieces match - try All races, clear Slot Specific, or clear search.");
            if (scrollCatalogPending_) {
                scrollCatalogPending_ = false;
                scrollToCatalogKey_.clear();
            }
        } else {
            auto* clipper = ImGuiListClipperManager::Create();
            ImGuiListClipperManager::Begin(clipper, static_cast<int>(catalogVisRows_.size()), rowH);
            if (scrollVisIdx >= 0) {
                ImGuiListClipperManager::IncludeItemByIndex(clipper, scrollVisIdx);
            }
            while (ImGuiListClipperManager::Step(clipper)) {
                for (int i = clipper->DisplayStart; i < clipper->DisplayEnd; ++i) {
                    const auto& vis = catalogVisRows_[static_cast<std::size_t>(i)];
                    const auto& group = groups[vis.groupIdx];

                    if (vis.kind == CatalogVisRow::Kind::Single) {
                        const auto* item = preferVariant(group);
                        if (!item) {
                            continue;
                        }
                        const auto meta = std::format("{} · {}{}", item->plugin, model::DescribeMask(item->slotMask),
                                                      ownedNote(item));
                        const bool active = isAssigned(item);
                        auto res = th::CatalogRow(item->ref.key().c_str(), item->name.c_str(), meta.c_str(), active, rowW);
                        maybeScrollTo(active || item->ref.key() == scrollToCatalogKey_);
                        if (res.hovered) {
                            anyHover = true;
                            hoverSlotMask_ = item->slotMask;
                            RequestPreview(item->ref);
                        }
                        if (res.clicked) {
                            assignItem(item);
                        }
                        continue;
                    }

                    if (vis.kind == CatalogVisRow::Kind::Group) {
                        const bool expanded = expandedCatalogGroups_.contains(group.groupKey);
                        const auto meta = std::format("{} · {} · {} versions", group.plugin,
                                                      model::DescribeMask(group.slotMask), group.variants.size());
                        const auto* preferred = preferVariant(group);
                        bool groupHasAssigned = false;
                        for (const auto* v : group.variants) {
                            if (isAssigned(v)) {
                                groupHasAssigned = true;
                                break;
                            }
                        }
                        // Collapsed: amber the family if any variant is assigned. Expanded: only the child row.
                        const bool active = !expanded && groupHasAssigned;
                        auto id = std::format("grp:{}", group.groupKey);
                        auto res = th::CatalogGroupRow(id.c_str(), group.label.c_str(), meta.c_str(), expanded, active, rowW);
                        if (active) {
                            maybeScrollTo(true);
                        }
                        if (res.toggleExpand) {
                            if (expanded) {
                                expandedCatalogGroups_.erase(group.groupKey);
                            } else {
                                expandedCatalogGroups_.insert(group.groupKey);
                            }
                        }
                        if (res.hovered && preferred) {
                            anyHover = true;
                            hoverSlotMask_ = preferred->slotMask;
                            RequestPreview(preferred->ref);
                        }
                        if (res.clicked) {
                            assignItem(preferred);
                        }
                        continue;
                    }

                    // Variant child under an expanded family.
                    if (vis.variantIdx >= group.variants.size()) {
                        continue;
                    }
                    const auto* item = group.variants[vis.variantIdx];
                    if (!item) {
                        continue;
                    }
                    const char* label = "Unenchanted";
                    if (!item->isBase) {
                        if (!item->enchantDesc.empty()) {
                            label = item->enchantDesc.c_str();
                        } else if (!item->enchantLabel.empty()) {
                            label = item->enchantLabel.c_str();
                        } else {
                            label = item->name.c_str();
                        }
                    }
                    std::string childMeta;
                    if (item->isBase) {
                        childMeta = std::format("{} · {}", item->plugin, model::DescribeMask(item->slotMask));
                    } else if (!item->enchantLabel.empty() && !item->enchantDesc.empty()) {
                        childMeta = std::format("{} · {} · {}", item->enchantLabel, item->plugin,
                                                model::DescribeMask(item->slotMask));
                    } else {
                        childMeta = std::format("{} · {}", item->plugin, model::DescribeMask(item->slotMask));
                    }
                    childMeta += ownedNote(item);
                    const bool childActive = isAssigned(item);
                    auto childId = std::format("var:{}", item->ref.key());
                    auto child = th::CatalogRow(childId.c_str(), label, childMeta.c_str(), childActive, rowW, 16.f);
                    maybeScrollTo(childActive || item->ref.key() == scrollToCatalogKey_);
                    if (child.hovered) {
                        anyHover = true;
                        hoverSlotMask_ = item->slotMask;
                        RequestPreview(item->ref);
                    }
                    if (child.clicked) {
                        assignItem(item);
                    }
                }
            }
            ImGuiListClipperManager::End(clipper);
            ImGuiListClipperManager::Destroy(clipper);

            // Target filtered out (search/source) — drop the one-shot so we don't keep trying.
            if (scrollCatalogPending_) {
                scrollCatalogPending_ = false;
                scrollToCatalogKey_.clear();
            }
        }
        EndChild();
        if (!anyHover) {
            RequestClearPreview();
        }
        catalogMatchCount_ = groups.size();
        catalogVersionCount_ = cachedPieceCount_;
        EndChild();
    }

    void App::DrawFavoritesStrip() {
        if (!ShowOutfitStrip()) {
            return;
        }
        const bool favorites = ShowNdndFavorites();
        RequestFavoritesRefresh();

        const int filled = favMeta_.valid ? favMeta_.count : 0;
        const int cap = favMeta_.valid ? favMeta_.max : 6;
        const char* kinds[] = {"Normal", "Town", "Home"};

        SetNextItemOpen(favoritesOpen_, ImGuiCond_Once);
        // Name the kind in the header: Apply still writes to it while the strip is collapsed.
        const auto header = std::format("Outfit: {}###outfit_strip", game::OutfitKindName(chestKind));
        favoritesOpen_ = CollapsingHeader(header.c_str());
        if (!favoritesOpen_) {
            return;
        }

        // Category segmented control — show filled counts so the right tab is obvious.
        const auto& session = game::Session::Get();
        const auto have = game::NffOutfitKinds(game::ActorById(session.targetId()));
        for (int k = 0; k < 3; ++k) {
            if (k > 0) {
                SameLine();
            }
            const bool selected = chestKind == k;
            const int kindFilled = favMeta_.valid ? favMeta_.kindCounts[static_cast<std::size_t>(k)] : 0;
            const auto kindLabel =
                kindFilled > 0 ? std::format("{} ({})", kinds[k], kindFilled) : std::string(kinds[k]);
            if (selected) {
                PushStyleColor(ImGuiCol_Button, th::Selected);
                PushStyleColor(ImGuiCol_Border, th::Accent);
            }
            const bool missing = !model::HasOutfitKind(have, k);
            BeginDisabled(missing || kindBusy_);
            if (Button(kindLabel.c_str(), ImVec2(0, 0))) {
                SwitchOutfitKind(k);
            }
            EndDisabled();
            if (missing && IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                SetTooltip("%s", game::MissingOutfitKindHelp(session.targetName(), k).c_str());
            }
            if (selected) {
                PopStyleColor(2);
            }
        }

        // Without NDND there are no favorites; the buttons above only choose the NFF chest.
        if (!favorites) {
            return;
        }

        Dummy(ImVec2(0, 2));
        BeginChild("##fav_chips", ImVec2(0, 0), ImGuiChildFlags_AutoResizeY,
                   ImGuiWindowFlags_HorizontalScrollbar);

        bool chipStarted = false;
        // Surprise Me! only when the strip tab matches what they're wearing (power is worn-only).
        if (wornKind_ >= game::kOutfitNormal && wornKind_ <= game::kOutfitHome && wornKind_ == chestKind) {
            const bool randomized = favMeta_.randomized[static_cast<std::size_t>(chestKind)];
            BeginDisabled(surprisePending_ || favDeleting_ || !randomized);
            if (th::GhostButton("Randomize")) {
                RequestSurpriseRoll();
            }
            EndDisabled();
            if (IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                if (randomized) {
                    SetTooltip("Roll a brand-new random look from this chest\n"
                               "(same as NDND Surprise Me!). Does not cycle favorites.");
                } else {
                    const auto tip = std::format("New Day New Duds isn't set to randomize {0} outfits.\n"
                                                 "Turn on \"Mod active\" and \"{0} outfit\" in its MCM.",
                                                 game::OutfitKindName(chestKind));
                    SetTooltip("%s", tip.c_str());
                }
            }
            chipStarted = true;
        }

        for (int i = 0; i < filled; ++i) {
            if (chipStarted || i > 0) {
                SameLine(0.f, 6.f);
            }
            chipStarted = true;
            const auto id = std::format("fav{}", i);
            const auto label = std::format("#{}", i + 1);
            const bool sel = favIndex_ == i;
            if (th::FavChip(id.c_str(), label.c_str(), true, sel, false) && !favDeleting_) {
                SelectFavoriteSlot(i);
            }
            const bool hovered = IsItemHovered();
            const auto menuId = std::format("##favmenu{}", i);
            if (BeginPopupContextItem(menuId.c_str())) {
                if (MenuItem("Delete favorite...", nullptr, false, !kindBusy_ && !surprisePending_)) {
                    favDelete_ = { i, session.targetId(), chestKind, filled };
                }
                EndPopup();
            } else if (hovered) {
                const int pieces =
                    (i >= 0 && i < game::kMaxFavoritesLimit) ? favMeta_.pieceCounts[static_cast<std::size_t>(i)] : 0;
                SetTooltip("%d piece%s - click to load & select, right-click to delete", pieces, pieces == 1 ? "" : "s");
            }
        }

        if (filled < cap) {
            if (chipStarted) {
                SameLine(0.f, 6.f);
            }
            const bool sel = favIndex_ == game::kFavAppend;
            if (th::FavChip("favEmpty", "Empty", false, sel, true)) {
                SelectFavoriteSlot(game::kFavAppend);
            }
            if (IsItemHovered()) {
                SetTooltip("Next empty favorite - Apply writes here");
            }
        }

        EndChild();
        DrawFavoriteDeleteConfirm();
    }

    void App::DrawFooter() {
        auto& session = game::Session::Get();

        if (game::NffPresent()) {
            th::Badge(game::NdndPresent() ? "NFF + NDND" : "NFF", true);
            SameLine();
        }
        if (session.active() && session.dirty()) {
            th::Badge("Dirty", true);
            SameLine();
        }

        if (!status.empty()) {
            TextDisabled("%s", status.c_str());
        } else {
            TextDisabled("Ready");
        }

        const float pad = GetStyle()->FramePadding.x * 2.f;
        float rightCluster = 0.f;
        if (session.active()) {
            rightCluster += CalcTextSize("Copy Items").x + pad + GetStyle()->ItemSpacing.x;
            rightCluster += CalcTextSize("Reset view").x + pad;
        }
        if (rightCluster > 0.f) {
            SameLine();
            const float avail = GetContentRegionAvail().x;
            if (avail > rightCluster + 8.f) {
                SetCursorPosX(GetCursorPosX() + avail - rightCluster);
            }
        }
        if (session.active()) {
            BeginDisabled(session.draft().empty());
            if (th::GhostButton("Copy Items")) {
                game::RunOnGame([this] {
                    const auto added = game::Session::Get().CopyDraftToPlayer();
                    status = std::format("Added {} item{} to your inventory", added, added == 1 ? "" : "s");
                });
            }
            EndDisabled();
            if (IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                SetTooltip("Add a new copy of every piece in this outfit to your inventory.\n"
                           "Their outfit and chest don't change. Copies are plain: no tempering or\n"
                           "enchantments you added. Each click adds another set.");
            }
            SameLine();
            if (th::GhostButton("Reset view")) {
                game::PreviewStage::Get().ResetView();
            }
            if (IsItemHovered()) {
                SetTooltip("RMB orbit · LMB+RMB height · MMB pan · wheel zoom");
            }
        }
    }

    void App::DrawSection() {
        Text("Outfit Cannon %s", kVersion);
        TextDisabled("Compose outfits on a clone at your feet.");
        if (catalogBuilt_) {
            TextDisabled("%zu catalog items", game::Catalog::Get().size());
        } else {
            TextDisabled("Building catalog...");
        }
        SameLine();
        if (th::PrimaryButton("Open editor")) {
            OpenWindow();
        }
    }

    void App::DrawWindow() {
        if (!window_ || !window_->IsOpen) {
            return;
        }
        // Free-cam stage owns framing when a session is active; vanity hold is a quiet fallback.
        if (!game::PreviewStage::Get().presented()) {
            HoldVanityCamera(true);
        } else {
            HoldVanityCamera(false);
        }
        HandlePreviewCameraInput();

        // Size defaults once per process. Do not set io.IniFilename — SMF 3.8 leaves it
        // null on purpose; hijacking it made ImGui fight MCP layout (see 0.1.48/0.1.49).
        // Cap max size like Magic Tattoo — FLT_MAX constraints have been flaky on resize.
        SetNextWindowSize(ImVec2(980, 620), ImGuiCond_FirstUseEver);
        SetNextWindowSizeConstraints(ImVec2(720, 460), ImVec2(4096, 4096));

        th::Push();
        bool open = window_->IsOpen;
        if (!Begin("Outfit Cannon##OutfitCannon", &open,
                   ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            End();
            th::Pop();
            window_->IsOpen = open;
            if (!open) {
                window_->BlockUserInput = false;
            }
            return;
        }
        window_->IsOpen = open;
        if (!open) {
            window_->BlockUserInput = false;
            OnMenuClose();
            End();
            th::Pop();
            return;
        }

        // Before Apply is drawn: the last target may have had an outfit this one doesn't.
        if (const int usable = UsableOutfitKind(chestKind); usable != chestKind) {
            chestKind = usable;
            favIndex_ = game::kFavAppend;
        }
        DropStaleChestConfirm();
        DrawTargetBar();
        Dummy(ImVec2(0, 2));

        if (!game::Session::Get().active()) {
            BeginChild("##empty", ImVec2(0, 0), ImGuiChildFlags_Border);
            const ImVec2 avail = GetContentRegionAvail();
            Dummy(ImVec2(0, avail.y * 0.28f));
            const char* title = "Pick someone to dress";
            const char* body =
                "Choose a nearby NPC above. A clone appears at your feet for preview - the real NPC stays put. "
                "RMB orbit, MMB pan, wheel zoom. Save commits to the real NPC; Cancel drops the clone.";
            const float tw = CalcTextSize(title).x;
            SetCursorPosX((avail.x - tw) * 0.5f);
            TextColored(th::Text, "%s", title);
            SetCursorPosX(avail.x * 0.12f);
            PushTextWrapPos(GetCursorPosX() + avail.x * 0.76f);
            TextDisabled("%s", body);
            PopTextWrapPos();
            EndChild();
            End();
            th::Pop();
            return;
        }

        DrawNffSlotHint();

        if (ShowOutfitStrip()) {
            BeginChild("##outfit_strip", ImVec2(0, 0), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollbar);
            DrawFavoritesStrip();
            EndChild();
            Dummy(ImVec2(0, 2));
        }

        const float footerH = GetFrameHeightWithSpacing() + GetStyle()->ItemSpacing.y * 2.f + 4.f;
        BeginChild("##main_body", ImVec2(0, -footerH), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
        DrawOutfitPanel();
        SameLine(0.f, 8.f);
        DrawCatalogPanel();
        EndChild();
        Separator();
        DrawFooter();
        End();
        th::Pop();
    }
}
