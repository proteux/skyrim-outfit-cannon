#include "game/PlayerItems.h"

#include "game/Session.h"

#include <optional>

namespace outfitcannon::game {
    namespace {
        struct Stack {
            RE::ExtraDataList* extra = nullptr;  // null = plain copies with no extra data
            bool worn = false;
            int cost = 0;  // lowest is moved first
        };

        int FavoriteCount(const RE::InventoryEntryData& entry) {
            int count = 0;
            if (entry.extraLists) {
                for (const auto* extra : *entry.extraLists) {
                    if (extra && extra->HasType(RE::ExtraDataType::kHotkey)) {
                        count += extra->GetCount();
                    }
                }
            }
            return count;
        }

        std::optional<Stack> PickStack(RE::TESObjectREFR* owner, RE::TESObjectARMO* armor, bool returning) {
            using Type = RE::ExtraDataType;
            const auto inventory = owner->GetInventory([&](RE::TESBoundObject& o) { return &o == armor; });
            const auto it = inventory.find(armor);
            if (it == inventory.end() || it->second.first <= 0) {
                return std::nullopt;
            }
            const auto& entry = it->second.second;
            if (!returning && entry && entry->IsQuestObject()) {
                return std::nullopt;
            }
            std::optional<Stack> best;
            const auto consider = [&](const Stack& s) {
                if (!best || s.cost < best->cost) {
                    best = s;
                }
            };
            int plain = it->second.first;
            if (entry && entry->extraLists) {
                for (auto* extra : *entry->extraLists) {
                    if (!extra) {
                        continue;
                    }
                    plain -= extra->GetCount();
                    if (returning && extra->HasType(Type::kOutfitItem)) {
                        continue;
                    }
                    Stack s{ extra, extra->HasType(Type::kWorn) || extra->HasType(Type::kWornLeft) };
                    const bool improved = extra->HasType(Type::kHealth) || extra->HasType(Type::kEnchantment);
                    if (returning) {
                        s.cost = improved ? 0 : 1;
                    } else {
                        s.cost = (extra->HasType(Type::kHotkey) ? 4 : 0) + (s.worn ? 2 : 0) + (improved ? 1 : 0);
                    }
                    consider(s);
                }
            }
            if (plain > 0) {
                consider({ nullptr, false, returning ? 1 : 0 });
            }
            return best;
        }

        bool Move(RE::TESObjectARMO* armor, RE::TESObjectREFR* from, RE::TESObjectREFR* to, bool returning) {
            if (!armor || !from || !to) {
                return false;
            }
            auto stack = PickStack(from, armor, returning);
            if (stack && stack->worn) {
                auto* actor = from->As<RE::Actor>();
                auto* mgr = RE::ActorEquipManager::GetSingleton();
                if (actor && mgr) {
                    mgr->UnequipObject(actor, armor, stack->extra, 1, nullptr, false, true, false, true);
                    // Unequipping can free the extra data list, so look it up again.
                    stack = PickStack(from, armor, returning);
                }
            }
            if (!stack) {
                return false;
            }
            from->RemoveItem(armor, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, stack->extra, to);
            logger::info("Moved {} ({:08X}) from {:08X} to {:08X}", armor->GetName(), armor->GetFormID(),
                         from->GetFormID(), to->GetFormID());
            return true;
        }
    }

    OwnedArmor PlayerArmor(bool includeFavorites) {
        OwnedArmor out;
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return out;
        }
        for (const auto& [obj, data] : player->GetInventory([](RE::TESBoundObject& o) { return o.IsArmor(); })) {
            if (data.first <= 0 || (data.second && data.second->IsQuestObject())) {
                continue;
            }
            const int count = data.first - (!includeFavorites && data.second ? FavoriteCount(*data.second) : 0);
            if (count <= 0) {
                continue;
            }
            if (const auto ref = Session::Get().RefOf(obj); !ref.empty()) {
                out[ref.key()] = count;
            }
        }
        return out;
    }

    bool GiveFromPlayer(RE::TESObjectARMO* armor, RE::TESObjectREFR* to) {
        return Move(armor, RE::PlayerCharacter::GetSingleton(), to, false);
    }

    bool ReturnToPlayer(RE::TESObjectARMO* armor, RE::TESObjectREFR* from) {
        return Move(armor, from, RE::PlayerCharacter::GetSingleton(), true);
    }
}
