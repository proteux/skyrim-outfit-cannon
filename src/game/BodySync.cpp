#include "game/BodySync.h"

#include "Debug.h"
#include "SKEEBodyMorph.h"

// OBody's API uses bare Actor / TESForm; alias before including.
using Actor = RE::Actor;
using TESForm = RE::TESForm;
#include "OBodyAPI.h"

namespace outfitcannon::game {
    namespace {
        skee::IBodyMorphInterface* g_bodyMorph = nullptr;

        OBody::API::IPluginInterface* g_obody = nullptr;
        bool g_obodyReady = false;

        class OBodyReadiness final : public OBody::API::IOBodyReadinessEventListener {
        public:
            void OBodyIsReady() override {
                g_obodyReady = true;
                logger::info("BodySync: OBody API ready");
            }

            void OBodyIsNoLongerReady() override { g_obodyReady = false; }
        };

        OBodyReadiness g_obodyReadiness;

        struct MorphValue {
            std::string name;
            std::string key;
            float value = 0.0F;
        };

        std::vector<MorphValue> CollectMorphs(RE::Actor* source) {
            if (!g_bodyMorph || !source) {
                return {};
            }

            struct NameCollector final : skee::IBodyMorphInterface::MorphVisitor {
                void Visit(RE::TESObjectREFR*, const char* name) override {
                    if (name) {
                        names.emplace_back(name);
                    }
                }
                std::vector<std::string> names;
            } names;

            g_bodyMorph->VisitMorphs(source, names);

            struct KeyCollector final : skee::IBodyMorphInterface::MorphKeyVisitor {
                void Visit(const char* key, float value) override {
                    if (!key) {
                        return;
                    }
                    morphs.push_back({*name, key, value});
                }
                std::vector<MorphValue> morphs;
                const std::string* name = nullptr;
            } keys;

            for (const auto& name : names.names) {
                keys.name = &name;
                g_bodyMorph->VisitKeys(source, name.c_str(), keys);
            }
            return keys.morphs;
        }

        void ApplyCollectedMorphs(RE::Actor* dest, const std::vector<MorphValue>& morphs) {
            if (!g_bodyMorph || !dest) {
                return;
            }
            for (const auto& morph : morphs) {
                g_bodyMorph->SetMorph(dest, morph.name.c_str(), morph.key.c_str(), morph.value);
            }
        }

        void MirrorOBodyPreset(RE::Actor* target, RE::Actor* clone) {
            if (!g_obody || !g_obodyReady || !target || !clone) {
                return;
            }

            OBody::API::PresetAssignmentInformation info{};
            info.flags = OBody::API::PresetAssignmentInformation::Flags::None;
            g_obody->GetPresetAssignedToActor(target, info);
            if (info.presetName.empty()) {
                OC_DEBUG("BodySync: target {:08X} has no OBody preset", target->GetFormID());
                return;
            }

            // Keep the string alive for the call (AssignPresetPayload holds a string_view).
            const std::string preset{info.presetName};
            OBody::API::AssignPresetPayload payload{};
            payload.flags = OBody::API::AssignPresetPayload::Flags::ForceImmediateApplicationOfMorphs;
            payload.presetName = preset;
            if (g_obody->AssignPresetToActor(clone, payload)) {
                OC_DEBUG("BodySync: assigned OBody preset '{}' to clone {:08X}", preset, clone->GetFormID());
            } else {
                logger::warn("BodySync: OBody preset '{}' not found for clone {:08X}", preset, clone->GetFormID());
            }
        }
    }  // namespace

    void InitBodySync() {
        if (g_bodyMorph) {
            return;
        }

        auto* messaging = SKSE::GetMessagingInterface();
        if (!messaging) {
            logger::warn("BodySync: no SKSE messaging interface");
            return;
        }

        skee::InterfaceExchangeMessage msg{};
        const bool dispatched =
            messaging->Dispatch(skee::InterfaceExchangeMessage::kMessage_ExchangeInterface, &msg, sizeof(msg), "skee");
        if (!dispatched || !msg.interfaceMap) {
            logger::info("BodySync: SKEE not present (morph copy disabled)");
            return;
        }

        auto* iface = msg.interfaceMap->QueryInterface("BodyMorph");
        if (!iface) {
            logger::warn("BodySync: SKEE BodyMorph interface missing");
            return;
        }

        g_bodyMorph = static_cast<skee::IBodyMorphInterface*>(iface);
        logger::info("BodySync: SKEE BodyMorph v{}", g_bodyMorph->GetVersion());
    }

    void InitBodySyncPostPostLoad() {
        if (g_obody) {
            return;
        }

        auto* messaging = SKSE::GetMessagingInterface();
        if (!messaging) {
            return;
        }

        OBody::API::SKSEMessages::RequestPluginInterface req{};
        req.version = OBody::API::PluginAPIVersion::Latest;
        req.pluginInterface = &g_obody;
        req.readinessEventListener = &g_obodyReadiness;

        messaging->Dispatch(decltype(req)::type, &req, sizeof(req), "OBody");
        if (!g_obody) {
            logger::info("BodySync: OBody not present (preset mirror disabled)");
            return;
        }

        logger::info("BodySync: OBody plugin API v{}", static_cast<int>(g_obody->PluginAPIVersion()));
        g_obody->SetOwner("OutfitCannon");
    }

    void SyncCloneBody(RE::Actor* target, RE::Actor* clone, bool mirrorOBody) {
        if (!target || !clone || target == clone) {
            return;
        }

        // Prefer OBody's own preset assignment first so its bookkeeping matches the real NPC.
        if (mirrorOBody) {
            MirrorOBodyPreset(target, clone);
        }

        // Then copy every SKEE morph key from the target (RaceMenu + OBody + others).
        // Done after AssignPreset so we win any race with OBody's random first-load on the temp FormID.
        if (!g_bodyMorph) {
            return;
        }

        const auto morphs = CollectMorphs(target);
        if (morphs.empty()) {
            OC_DEBUG("BodySync: target {:08X} has no SKEE morphs", target->GetFormID());
            return;
        }

        ApplyCollectedMorphs(clone, morphs);
        g_bodyMorph->ApplyBodyMorphs(clone, true);
        logger::info("BodySync: copied {} morphs {:08X} -> clone {:08X}", morphs.size(), target->GetFormID(),
                     clone->GetFormID());
    }
}
