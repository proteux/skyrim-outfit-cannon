#pragma once

#include "game/Catalog.h"
#include "game/Nff.h"
#include "game/PlayerItems.h"
#include "game/Session.h"
#include "game/Targets.h"
#include "model/FormRef.h"
#include "model/Slots.h"
#include "ui/Theme.h"

#include "SKSEMenuFramework.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

namespace outfitcannon::ui {
    std::filesystem::path GameDataDir();

    class App {
    public:
        static App& Get();

        void Init();
        void SetWindow(SKSEMenuFramework::Model::WindowInterface* window);
        void OpenWindow();
        void DrawSection();
        void DrawWindow();
        void OnMenuOpen();
        void OnMenuClose();
        void OnGameLoaded();
        void OnSessionBegan();  // game thread, after Session::Begin succeeds

        bool pauseGame = false;
        bool slotSpecific = false;  // hide pieces that occupy more than one biped slot
        bool inventoryOnly = false;  // list only what the player carries; Apply moves pieces picked this way
        bool showFavorited = false;  // with inventoryOnly: also list items favorited in the player's inventory
        int chestKind = 0;          // 0 Normal, 1 Town, 2 Home
        char searchBuf[128]{};
        char presetName[64]{};
        char sourceSearchBuf[64]{};  // filter inside sources combo
        std::string status;
        std::string pluginFilter;  // empty = all sources

    private:
        bool loadClipboardOnApply_ = false;  // Apply also copies draft into clipboard
        void DrawTargetBar();
        void DrawOutfitPanel();
        void DrawOutfitListView(std::uint32_t previewMask);
        void DrawOutfitDollView(std::uint32_t previewMask);
        void DrawCatalogPanel();
        void DrawFavoritesStrip();
        void DrawFooter();
        void TryBeginFromSelection(RE::FormID id);
        void DoSave();
        void DoCancel();
        void HoldVanityCamera(bool hold);
        void HandlePreviewCameraInput();
        void ApplyPreset(const std::string& name);
        bool WritePreset(const std::string& name);
        void SelectPresetInList(const std::string& name);
        void EnsureCatalog();
        void InvalidateCatalogCache();
        void RefreshOwnedArmor();
        void RequestPreview(const model::FormRef& ref);
        void RequestClearPreview();
        void EnsurePaperDollTexture();

        struct SlotDisplay {
            std::string owned;
            const char* value = "Empty";
            bool inDraft = false;
            bool empty = true;
            bool occupy = false;
            bool locked = false;
            bool selected = false;
            bool managed = true;
            std::string draftKey;
        };
        SlotDisplay ResolveSlotDisplay(const model::SlotInfo& slot, std::uint32_t previewMask) const;
        void HandleSlotResult(std::uint32_t ck, const theme::SlotCardResult& res, bool inDraft, const std::string& draftKey);
        void SelectAnySlot();

        bool ShowOutfitStrip() const;  // Normal/Town/Home applies to this target
        bool ShowNdndFavorites() const;
        int UsableOutfitKind(int kind) const;  // nearest kind this target has an NFF outfit for
        void RequestFavoritesRefresh(bool force = false);
        void RequestWornKindRefresh(bool force = false);
        void SelectFavoriteSlot(int index);  // -1 = Empty / append
        void RequestSurpriseRoll();

        // A favorite the player chose to delete, waiting for them to confirm.
        struct FavDelete {
            int index = -1;  // -1 = nothing to ask
            RE::FormID target = 0;
            int kind = 0;
            int shown = 0;  // favorites listed when they chose it
        };
        void DrawFavoriteDeleteConfirm();
        void RequestFavoriteDelete(const FavDelete& request);
        void PersistDraft();
        void SwitchOutfitKind(int kind);  // show the outfit stored for Normal / Town / Home

        // Apply is waiting for the player to choose what happens to other items in the NFF chest.
        struct ChestConfirm {
            int count = 0;  // items at risk; 0 = nothing to ask
            RE::FormID target = 0;
            int kind = 0;
            int favIndex = game::kFavNone;
            game::OutfitMap draft;
        };
        void PersistOutfitFor(ChestConfirm request, game::ChestItems others);
        void FinishSave(int kind, const std::string& msg);
        void DropStaleChestConfirm();
        void DrawChestConfirm();
        void DrawNffSlotHint();

        // Flattened catalog list entry for ImGuiListClipper (group header / single / variant).
        struct CatalogVisRow {
            enum class Kind : std::uint8_t { Single, Group, Variant };
            Kind kind = Kind::Single;
            std::uint32_t groupIdx = 0;
            std::uint32_t variantIdx = 0;
        };

        SKSEMenuFramework::Model::WindowInterface* window_ = nullptr;
        bool catalogBuilt_ = false;
        bool vanityHeld_ = false;
        std::vector<std::string> presetNames_;
        int presetIndex_ = -1;
        std::string currentPreset_;  // loaded / last saved — Save overwrites; Save As needs a new name
        std::string highlightedCatalogKey_;
        std::string previewCatalogKey_;
        std::string scrollToCatalogKey_;  // one-shot: scroll catalog rows to this key
        bool scrollCatalogPending_ = false;
        std::uint32_t hoverSlotMask_ = 0;
        std::size_t catalogMatchCount_ = 0;
        std::size_t catalogVersionCount_ = 0;
        std::unordered_set<std::string> expandedCatalogGroups_;

        // FilterGrouped / PluginsForSlot are O(catalog); keep until inputs change.
        bool catalogCacheValid_ = false;
        std::uint32_t cachedCatalogBit_ = 0;
        bool cachedSlotSpecific_ = false;
        bool cachedFemaleTarget_ = false;
        std::string cachedSearch_;
        std::string cachedPluginFilter_;
        std::vector<game::CatalogGroup> cachedGroups_;
        std::vector<game::PluginCount> cachedSources_;
        std::size_t cachedPieceCount_ = 0;
        std::vector<CatalogVisRow> catalogVisRows_;

        // Player's armor for inventoryOnly. The game thread fills the pending copy; drawing swaps it in.
        game::OwnedArmor ownedArmor_;
        std::mutex ownedLock_;
        std::optional<game::OwnedArmor> ownedPending_;
        double ownedNextRefresh_ = 0.0;

        // NDND favorite strip
        bool favoritesOpen_ = true;
        int favIndex_ = game::kFavAppend;  // -1 append / Empty; >=0 overwrite filled slot
        game::FavMeta favMeta_{};
        RE::FormID favQueryTarget_ = 0;
        int favQueryKind_ = -1;
        bool favQueryPending_ = false;
        int wornKind_ = -1;  // last known worn Normal/Town/Home (-1 unknown)
        RE::FormID wornKindTarget_ = 0;
        bool wornKindPending_ = false;
        bool surprisePending_ = false;
        FavDelete favDelete_;
        bool favDeleting_ = false;  // numbers are about to change, so nothing may save to or load a favorite

        // Switching kinds waits for a save or load in progress, so a draft can't land on the wrong kind.
        bool kindBusy_ = false;
        struct UnsavedOutfit {
            game::OutfitMap draft;
            std::unordered_set<std::string> inventoryPicks;
        };
        std::array<std::optional<UnsavedOutfit>, 3> unsavedKinds_;  // edits left behind by switching kinds

        ChestConfirm chestConfirm_;

        // Target combo: snapshotted when the menu opens (stable order while picking).
        bool refreshTargets_ = true;
        std::vector<game::ActorInfo> targetComboCache_;

        // Outfit panel: List (0) vs Doll (1). Session-only.
        int outfitViewTab_ = 0;
        int dollRegionOpen_ = -1;  // index into paperdoll::Regions(), or -1
        bool paperDollTexTried_ = false;
        ImGuiMCP::ImTextureID paperDollTex_ = nullptr;
        ImGuiMCP::ImVec2 paperDollTexSize_{360.f, 560.f};
    };
}
