#include "ui/App.h"

#include "Debug.h"
#include "Version.h"

#include <format>
#include "game/Camera.h"
#include "game/Catalog.h"
#include "game/Nff.h"
#include "game/Session.h"
#include "game/Task.h"
#include "game/Targets.h"
#include "model/Assignment.h"
#include "model/Preset.h"
#include "model/Slots.h"

namespace outfitcannon::ui {
    using namespace ImGuiMCP;
    namespace fs = std::filesystem;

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
        if (window_) {
            window_->IsOpen = true;
        }
    }

    void App::OnMenuOpen() {}

    void App::HoldVanityCamera(bool hold) {
        if (hold == vanityHeld_) {
            return;
        }
        vanityHeld_ = hold;
        game::RunOnGame([hold] { game::SetVanityCameraHeld(hold); });
    }

    void App::OnMenuClose() {
        HoldVanityCamera(false);
        auto& session = game::Session::Get();
        if (session.active() && session.dirty()) {
            game::RunOnGame([] { game::Session::Get().Cancel(); });
        } else if (session.active()) {
            game::RunOnGame([] { game::Session::Get().SetDontMove(false); });
        }
    }

    void App::OnGameLoaded() {
        HoldVanityCamera(false);
        game::RunOnGame([] { game::Session::Get().ReleaseHoldOnLoad(); });
        catalogBuilt_ = false;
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
            status = "Editing " + game::Session::Get().targetName();
            OC_DEBUG("TryBeginFromSelection ok: {}", status);
            if (!catalogBuilt_) {
                game::Catalog::Get().RebuildFromGame();
                catalogBuilt_ = true;
                logger::info("Catalog size {}", game::Catalog::Get().size());
            }
        });
    }

    void App::DoCancel() {
        game::RunOnGame([this] {
            game::Session::Get().Cancel();
            status = "Cancelled — restored prior gear";
        });
    }

    void App::DoSave() {
        game::RunOnGame([this] {
            auto& session = game::Session::Get();
            auto* actor = game::ActorById(session.targetId());
            if (!actor) {
                status = "No target";
                return;
            }
            const auto& draft = session.draft();
            const auto targetId = session.targetId();
            const auto draftCopy = draft;
            auto saveDirect = [this, targetId, draftCopy] {
                std::string err;
                if (!model::SaveAssignment(GameDataDir(), targetId, draftCopy, err)) {
                    status = err;
                    return;
                }
                game::Session::Get().EndClean();
                status = "Saved (direct assignment)";
                logger::info("direct save {:08X} pieces={}", targetId, draftCopy.size());
            };
            if (game::NffPresent()) {
                int kind = chestKind;
                if (kind < 0) {
                    kind = game::kOutfitNormal;
                }
                game::SaveViaPapyrus(actor, kind, draftCopy, [this, saveDirect](bool ok, std::string msg) {
                    game::RunOnGame([this, ok, msg = std::move(msg), saveDirect] {
                        if (msg.rfind("ok:direct-skip", 0) == 0) {
                            saveDirect();
                            return;
                        }
                        if (ok) {
                            game::Session::Get().EndClean();
                        }
                        status = msg;
                    });
                });
            } else {
                saveDirect();
            }
        });
    }

    void App::DrawOutfitPanel() {
        auto& session = game::Session::Get();
        BeginChild("outfit", ImVec2(280, 0), true);
        TextUnformatted("Outfit");
        Separator();

        // Slot list scrolls; strip/preset controls stay pinned under it.
        const float controlsH = GetFrameHeightWithSpacing() * 3.f + GetStyle()->ItemSpacing.y * 2.f + 6.f;
        BeginChild("slots", ImVec2(0, -controlsH), false);
        for (const auto& slot : model::ManagedSlots()) {
            const bool selected = session.selectedSlot() == slot.ckIndex;
            std::string label = slot.name;
            label += "##slot";
            label += std::to_string(slot.ckIndex);
            if (Selectable(label.c_str(), selected)) {
                session.SetSelectedSlot(slot.ckIndex);
            }
            SameLine();
            auto it = session.draft().find(slot.ckIndex);
            if (it != session.draft().end() && !it->second.empty()) {
                auto* armor = RE::TESDataHandler::GetSingleton()->LookupForm(it->second.localId, it->second.plugin);
                const char* n = armor ? armor->GetName() : it->second.key().c_str();
                TextDisabled("%s", n && *n ? n : "?");
                SameLine();
                std::string clearId = "X##c";
                clearId += std::to_string(slot.ckIndex);
                if (SmallButton(clearId.c_str())) {
                    game::RunOnGame([ck = slot.ckIndex] { game::Session::Get().ClearSlot(ck); });
                }
            } else {
                TextDisabled("Empty");
            }
        }
        EndChild();

        Separator();
        if (Button("Strip")) {
            game::RunOnGame([] { game::Session::Get().ClearOutfit(); });
        }
        SameLine();
        if (Button("Reset worn")) {
            OC_DEBUG("UI Reset worn clicked");
            game::RunOnGame([] { game::Session::Get().ImportWornFromSnapshot(); });
        }
        InputText("Preset", presetName, sizeof(presetName));
        if (Button("Save preset")) {
            model::Preset p;
            p.name = presetName;
            p.slots = session.draft();
            std::string err;
            if (model::SavePreset(GameDataDir(), p, err)) {
                presetNames_ = model::ListPresets(GameDataDir());
                status = "Preset saved";
            } else {
                status = err;
            }
        }
        SameLine();
        if (BeginCombo("Load", presetIndex_ >= 0 && presetIndex_ < static_cast<int>(presetNames_.size())
                                          ? presetNames_[presetIndex_].c_str()
                                          : "Choose…")) {
            for (int i = 0; i < static_cast<int>(presetNames_.size()); ++i) {
                if (Selectable(presetNames_[i].c_str(), presetIndex_ == i)) {
                    presetIndex_ = i;
                    model::Preset p;
                    std::string err;
                    OC_DEBUG("UI Load preset '{}'", presetNames_[i]);
                    if (model::LoadPreset(GameDataDir(), presetNames_[i], p, err)) {
                        OC_DEBUG("LoadPreset ok name='{}' slots={}", p.name, p.slots.size());
                        for (const auto& [ck, ref] : p.slots) {
                            OC_DEBUG("  preset slot {} -> {}", ck, ref.key());
                        }
                        game::RunOnGame([p] {
                            auto& s = game::Session::Get();
                            OC_DEBUG("applying preset on game thread active={} target={:08X}", s.active(),
                                     s.targetId());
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
                            OC_DEBUG("preset apply done applied={} missed={} draft={}", applied, missed,
                                     s.draft().size());
                        });
                        status = "Preset loaded";
                    } else {
                        OC_DEBUG("LoadPreset failed: {}", err);
                        status = err;
                    }
                }
            }
            EndCombo();
        }
        EndChild();
    }

    void App::DrawCatalogPanel() {
        auto& session = game::Session::Get();
        BeginChild("catalog", ImVec2(0, 0), true);
        const auto* slot = model::FindSlot(session.selectedSlot());
        Text("Catalog · %s", slot ? slot->name : "?");
        Separator();
        InputText("Search", searchBuf, sizeof(searchBuf));
        const char* sourcePreview = pluginFilter.empty() ? "All sources" : pluginFilter.c_str();
        if (BeginCombo("Source", sourcePreview)) {
            if (Selectable("All sources", pluginFilter.empty())) {
                pluginFilter.clear();
            }
            for (const auto& plugin : game::Catalog::Get().plugins()) {
                if (Selectable(plugin.c_str(), pluginFilter == plugin)) {
                    pluginFilter = plugin;
                }
            }
            EndCombo();
        }
        Checkbox("Show all", &showAllRaces);
        const auto bit = slot ? slot->bit : 0u;
        auto rows = game::Catalog::Get().Filter(bit, searchBuf, session.targetFemale(), showAllRaces, pluginFilter);
        BeginChild("rows", ImVec2(0, -GetFrameHeightWithSpacing()), false);
        for (const auto* item : rows) {
            if (!item) {
                continue;
            }
            PushID(item->ref.key().c_str());
            if (Selectable(item->name.c_str())) {
                OC_DEBUG("UI catalog pick '{}' slot {} {}", item->name, session.selectedSlot(), item->ref.key());
                game::RunOnGame([ref = item->ref, ck = session.selectedSlot()] {
                    auto* data = RE::TESDataHandler::GetSingleton();
                    if (!data) {
                        OC_DEBUG("catalog Assign: no TESDataHandler");
                        return;
                    }
                    if (auto* form = data->LookupForm(ref.localId, ref.plugin)) {
                        if (auto* armor = form->As<RE::TESObjectARMO>()) {
                            game::Session::Get().Assign(ck, armor);
                        } else {
                            OC_DEBUG("catalog Assign: {} not armor", ref.key());
                        }
                    } else {
                        OC_DEBUG("catalog Assign: LookupForm missed {}", ref.key());
                    }
                });
            }
            TextDisabled("%s · %s", item->plugin.c_str(), model::DescribeMask(item->slotMask).c_str());
            PopID();
        }
        EndChild();
        TextDisabled("%zu matches", rows.size());
        EndChild();
    }

    void App::DrawFooter() {
        auto& session = game::Session::Get();
        if (game::NffPresent()) {
            SetNextItemWidth(140);
            const char* kinds[] = { "Normal", "Town", "Home" };
            Combo("Save to", &chestKind, kinds, 3);
            if (game::NdndPresent()) {
                SameLine();
                TextDisabled("NDND today's pick");
            }
        } else {
            TextDisabled("Direct save (no NFF)");
        }
        SameLine();
        if (Button("Save outfit") && session.active()) {
            DoSave();
        }
        SameLine();
        if (Button("Cancel") && session.active()) {
            DoCancel();
        }
        SameLine();
        TextDisabled("%s%s", status.c_str(), session.dirty() ? " · dirty" : "");
    }

    void App::DrawSection() {
        Text("Outfit Cannon %s", kVersion);
        if (!catalogBuilt_) {
            if (Button("Build catalog")) {
                game::RunOnGame([this] {
                    game::Catalog::Get().RebuildFromGame();
                    catalogBuilt_ = true;
                    status = std::format("Catalog: {} items", game::Catalog::Get().size());
                });
            }
        } else {
            TextDisabled("Catalog: %zu items", game::Catalog::Get().size());
        }
        if (Button("Open editor")) {
            OpenWindow();
        }
    }

    void App::DrawWindow() {
        if (!window_ || !window_->IsOpen) {
            return;
        }
        HoldVanityCamera(true);
        SetNextWindowSize(ImVec2(900, 560), ImGuiCond_FirstUseEver);
        const float maxSize = GET_FLT_MAX();
        SetNextWindowSizeConstraints(ImVec2(640, 420), ImVec2(maxSize, maxSize));
        bool open = window_->IsOpen;
        // Keep scrolling inside the outfit/catalog panels — never on the outer chrome.
        if (!Begin("Outfit Cannon", &open, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            End();
            window_->IsOpen = open;
            return;
        }
        window_->IsOpen = open;
        if (!open) {
            OnMenuClose();
            End();
            return;
        }

        // Target bar
        auto nearby = game::NearbyActors();
        if (auto cross = game::CrosshairActor()) {
            nearby.insert(nearby.begin(), *cross);
        }
        const char* current = game::Session::Get().active() ? game::Session::Get().targetName().c_str() : "Select target…";
        if (BeginCombo("Target", current)) {
            for (const auto& a : nearby) {
                if (Selectable(a.name.c_str(), a.id == game::Session::Get().targetId())) {
                    TryBeginFromSelection(a.id);
                }
            }
            EndCombo();
        }
        SameLine();
        if (game::NffPresent()) {
            TextDisabled("NFF%s", game::NdndPresent() ? "+NDND" : "");
        }
        SameLine();
        TextDisabled("Paused");

        if (!game::Session::Get().active()) {
            TextWrapped("Choose a nearby NPC to start. Their current gear fills the outfit panel; use Strip to clear it. Cancel restores what they wore.");
            End();
            return;
        }

        // Body fills everything above the footer so Save/Cancel stay visible.
        const float footerReserve = GetFrameHeightWithSpacing() + GetStyle()->ItemSpacing.y * 2.f;
        BeginChild("##main_body", ImVec2(0, -footerReserve), false, ImGuiWindowFlags_NoScrollbar);
        DrawOutfitPanel();
        SameLine();
        DrawCatalogPanel();
        EndChild();
        Separator();
        DrawFooter();
        End();
    }
}
