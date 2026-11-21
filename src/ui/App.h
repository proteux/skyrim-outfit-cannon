#pragma once

#include "game/Nff.h"
#include "model/FormRef.h"

#include <filesystem>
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

        bool pauseGame = false;
        bool showAllRaces = true;
        bool slotSpecific = false;  // hide pieces that occupy more than one biped slot
        int chestKind = 0;          // 0 Normal, 1 Town, 2 Home
        char searchBuf[128]{};
        char presetName[64]{};
        std::string status;
        std::string pluginFilter;  // empty = all sources

    private:
        bool loadClipboardOnApply_ = false;  // Apply also copies draft into clipboard
        void DrawTargetBar();
        void DrawOutfitPanel();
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
        void RequestPreview(const model::FormRef& ref);
        void RequestClearPreview();

        bool ShowNdndFavorites() const;
        void RequestFavoritesRefresh(bool force = false);
        void SelectFavoriteSlot(int index);  // -1 = Empty / append
        void PersistDraftToFavorite(const char* okStatus);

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

        // NDND favorite strip
        bool favoritesOpen_ = true;
        int favIndex_ = game::kFavAppend;  // -1 append / Empty; >=0 overwrite filled slot
        game::FavMeta favMeta_{};
        RE::FormID favQueryTarget_ = 0;
        int favQueryKind_ = -1;
        bool favQueryPending_ = false;
    };
}
