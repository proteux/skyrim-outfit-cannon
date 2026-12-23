#include "game/Catalog.h"

#include "model/Slots.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <format>
#include <unordered_map>

namespace outfitcannon::game {
    // GroupCatalogItems is inline in Catalog.h (shared with tests).

    namespace {
        std::string Lower(std::string_view s) {
            std::string o(s);
            for (char& c : o) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return o;
        }

        model::FormRef RefOf(RE::TESForm* form) {
            model::FormRef r;
            if (!form) {
                return r;
            }
            if (auto* file = form->GetFile(0)) {
                r.plugin = file->GetFilename();
                r.localId = form->GetLocalFormID() & 0xFFFFFFu;
            }
            return r;
        }

        RE::TESObjectARMO* UltimateTemplate(RE::TESObjectARMO* armor) {
            if (!armor) {
                return nullptr;
            }
            RE::TESObjectARMO* cur = armor;
            // Guard against pathological cycles.
            for (int i = 0; i < 8 && cur->templateArmor; ++i) {
                cur = cur->templateArmor;
            }
            return cur;
        }

        std::string FormatNumber(float v) {
            if (!std::isfinite(v)) {
                return "0";
            }
            const float rounded = std::round(v);
            if (std::fabs(v - rounded) < 0.05f) {
                return std::format("{}", static_cast<int>(rounded));
            }
            return std::format("{:.1f}", v);
        }

        void ReplaceAll(std::string& s, std::string_view from, std::string_view to) {
            if (from.empty()) {
                return;
            }
            for (std::size_t pos = 0; (pos = s.find(from, pos)) != std::string::npos;) {
                s.replace(pos, from.size(), to);
                pos += to.size();
            }
        }

        std::string ResolveEffectText(std::string tmpl, const RE::Effect* effect) {
            if (!effect) {
                return tmpl;
            }
            const auto mag = FormatNumber(effect->GetMagnitude());
            const auto dur = std::format("{}", effect->GetDuration());
            const auto area = std::format("{}", effect->GetArea());
            ReplaceAll(tmpl, "<mag>", mag);
            ReplaceAll(tmpl, "<Mag>", mag);
            ReplaceAll(tmpl, "<MAG>", mag);
            ReplaceAll(tmpl, "<dur>", dur);
            ReplaceAll(tmpl, "<Dur>", dur);
            ReplaceAll(tmpl, "<DUR>", dur);
            ReplaceAll(tmpl, "<area>", area);
            ReplaceAll(tmpl, "<Area>", area);
            ReplaceAll(tmpl, "<AREA>", area);
            return tmpl;
        }

        std::string DescribeEffect(const RE::Effect* effect) {
            if (!effect || !effect->baseEffect) {
                return {};
            }
            const auto* dnam = effect->baseEffect->magicItemDescription.c_str();
            if (dnam && *dnam) {
                return ResolveEffectText(dnam, effect);
            }
            const char* name = effect->baseEffect->GetFullName();
            if (!name || !*name) {
                name = effect->baseEffect->GetName();
            }
            if (!name || !*name) {
                return {};
            }
            const float mag = effect->GetMagnitude();
            if (mag > 0.f) {
                return std::format("{} {}", name, FormatNumber(mag));
            }
            return name;
        }

        std::string EnchantLabelOf(RE::TESObjectARMO* armor) {
            if (!armor || !armor->formEnchanting) {
                return {};
            }
            const char* n = armor->formEnchanting->GetName();
            return n && *n ? n : std::string{};
        }

        std::string EnchantDescOf(RE::TESObjectARMO* armor) {
            if (!armor || !armor->formEnchanting) {
                return {};
            }
            std::string out;
            for (auto* effect : armor->formEnchanting->effects) {
                auto part = DescribeEffect(effect);
                if (part.empty()) {
                    continue;
                }
                if (!out.empty()) {
                    out += "; ";
                }
                out += part;
            }
            return out;
        }

        std::string BuildSearchText(const CatalogItem& item) {
            // Single lowercase haystack so Filter does one find() per item.
            std::string blob;
            blob.reserve(item.name.size() + item.plugin.size() + item.enchantLabel.size() + item.enchantDesc.size() +
                         item.baseName.size() + 8);
            auto append = [&](std::string_view s) {
                if (s.empty()) {
                    return;
                }
                if (!blob.empty()) {
                    blob.push_back('\n');
                }
                for (unsigned char c : s) {
                    blob.push_back(static_cast<char>(std::tolower(c)));
                }
            };
            append(item.name);
            append(item.plugin);
            append(item.enchantLabel);
            append(item.enchantDesc);
            append(item.baseName);
            return blob;
        }

        bool ItemMatchesQuery(const CatalogItem& item, const std::string& q) {
            if (q.empty()) {
                return true;
            }
            return item.searchText.find(q) != std::string::npos;
        }
    }

    Catalog& Catalog::Get() {
        static Catalog c;
        return c;
    }

    void Catalog::Clear() {
        items_.clear();
        plugins_.clear();
        loadOrderHash_.clear();
    }

    void Catalog::RebuildFromGame() {
        items_.clear();
        plugins_.clear();
        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) {
            return;
        }
        for (auto* armor : data->GetFormArray<RE::TESObjectARMO>()) {
            if (!armor) {
                continue;
            }
            if (!armor->GetPlayable()) {
                continue;
            }
            const auto mask = static_cast<std::uint32_t>(armor->GetSlotMask().get());
            if (mask == 0) {
                continue;
            }
            CatalogItem item;
            item.ref = RefOf(armor);
            if (item.ref.empty()) {
                continue;
            }
            item.plugin = item.ref.plugin;
            const char* name = armor->GetName();
            item.name = name && *name ? name : item.ref.key();
            item.slotMask = mask;
            item.playable = true;
            item.enchantLabel = EnchantLabelOf(armor);
            item.enchantDesc = EnchantDescOf(armor);

            auto* root = UltimateTemplate(armor);
            if (root && root != armor) {
                item.groupKey = RefOf(root).key();
                item.isBase = false;
                const char* baseName = root->GetName();
                item.baseName = baseName && *baseName ? baseName : item.groupKey;
            } else {
                item.groupKey = item.ref.key();
                item.isBase = true;
                item.baseName = item.name;
            }
            item.searchText = BuildSearchText(item);

            items_.push_back(std::move(item));
        }
        std::sort(items_.begin(), items_.end(), [](const CatalogItem& a, const CatalogItem& b) {
            return Lower(a.name) < Lower(b.name);
        });
        for (const auto& item : items_) {
            if (std::find(plugins_.begin(), plugins_.end(), item.plugin) == plugins_.end()) {
                plugins_.push_back(item.plugin);
            }
        }
        std::sort(plugins_.begin(), plugins_.end(), [](const std::string& a, const std::string& b) {
            return Lower(a) < Lower(b);
        });
    }

    std::vector<PluginCount> Catalog::PluginsForSlot(std::uint32_t slotBit, bool slotSpecific,
                                                     const OwnedArmor* owned) const {
        std::unordered_map<std::string, std::size_t> counts;
        for (const auto& item : items_) {
            if (slotBit != 0 && (item.slotMask & slotBit) == 0) {
                continue;
            }
            if (slotSpecific && std::popcount(item.slotMask) != 1) {
                continue;
            }
            if (owned && !owned->contains(item.ref.key())) {
                continue;
            }
            ++counts[item.plugin];
        }
        std::vector<PluginCount> out;
        out.reserve(counts.size());
        for (const auto& [plugin, count] : counts) {
            out.push_back(PluginCount{plugin, count});
        }
        std::sort(out.begin(), out.end(), [](const PluginCount& a, const PluginCount& b) {
            return Lower(a.plugin) < Lower(b.plugin);
        });
        return out;
    }

    std::vector<const CatalogItem*> Catalog::Filter(std::uint32_t slotBit, std::string_view query, bool /*femaleTarget*/,
                                                    std::string_view pluginFilter,
                                                    bool slotSpecific, const OwnedArmor* owned) const {
        std::vector<const CatalogItem*> out;
        const auto q = Lower(query);
        out.reserve(items_.size());
        for (const auto& item : items_) {
            if (slotBit != 0 && (item.slotMask & slotBit) == 0) {
                continue;
            }
            if (slotSpecific && std::popcount(item.slotMask) != 1) {
                continue;
            }
            if (!pluginFilter.empty() && item.plugin != pluginFilter) {
                continue;
            }
            if (!ItemMatchesQuery(item, q)) {
                continue;
            }
            if (owned && !owned->contains(item.ref.key())) {
                continue;
            }
            out.push_back(&item);
        }
        return out;
    }

    std::vector<CatalogGroup> Catalog::FilterGrouped(std::uint32_t slotBit, std::string_view query, bool femaleTarget,
                                                     std::string_view pluginFilter,
                                                     bool slotSpecific, const OwnedArmor* owned) const {
        // Match individuals, then collapse — a search for an enchant name still finds the family.
        auto flat = Filter(slotBit, query, femaleTarget, pluginFilter, slotSpecific, owned);
        if (flat.empty()) {
            return {};
        }

        // If the query matched only some variants, pull in the rest of that family for expand UI.
        const auto q = Lower(query);
        if (!q.empty()) {
            std::unordered_map<std::string, bool> want;
            for (const auto* item : flat) {
                want[item->groupKey] = true;
            }
            flat.clear();
            for (const auto& item : items_) {
                if (!want.contains(item.groupKey)) {
                    continue;
                }
                if (slotBit != 0 && (item.slotMask & slotBit) == 0) {
                    continue;
                }
                if (slotSpecific && std::popcount(item.slotMask) != 1) {
                    continue;
                }
                if (!pluginFilter.empty() && item.plugin != pluginFilter) {
                    continue;
                }
                if (owned && !owned->contains(item.ref.key())) {
                    continue;
                }
                flat.push_back(&item);
            }
        }

        return GroupCatalogItems(flat);
    }
}
