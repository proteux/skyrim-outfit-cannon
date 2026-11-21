#include "game/Catalog.h"
#include "model/FormRef.h"
#include "model/Slots.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

static int fails = 0;

#define CHECK(cond, msg) \
    do { \
        if (!(cond)) { \
            std::cerr << "FAIL: " << msg << "\n"; \
            ++fails; \
        } \
    } while (0)

int main() {
    using namespace outfitcannon::model;
    CHECK(AllSlots().size() == 32, "32 biped slots 30-61");
    CHECK(ManagedSlots().size() == 19, "19 managed slots (30-43 + 48/49/52/56/59)");
    CHECK(IsAnySlot(kAnySlot) && !IsAnySlot(kFirstSlot), "Any is UI sentinel 0");
    CHECK(!FindSlot(kAnySlot), "Any is not a real biped");
    CHECK(FindSlot(30) && std::string(FindSlot(30)->name) == "Head", "Head slot");
    CHECK(FindSlot(44) && std::string(FindSlot(44)->name) == "Mouth", "Mouth slot");
    CHECK(FindSlot(61) && FindSlot(61)->bit == (1u << 31), "FX01 bit");
    CHECK(FindSlot(36) && FindSlot(36)->bit == (1u << 6), "Ring bit");
    CHECK(IsManagedSlot(30) && !IsManagedSlot(44), "managed vs extended");
    CHECK(IsManagedSlot(48) && IsManagedSlot(49) && IsManagedSlot(52), "extra strip slots A");
    CHECK(IsManagedSlot(56) && IsManagedSlot(59) && !IsManagedSlot(57), "extra strip slots B");
    CHECK(MaskTouchesManaged(1u << 2), "Body mask");
    CHECK(MaskTouchesManaged(1u << 18), "Misc1 managed");
    CHECK(!MaskTouchesManaged(1u << 20), "DecapHead not managed");

    FormRef r;
    r.plugin = "Skyrim.esm";
    r.localId = 0x1396A;
    nlohmann::json j = r;
    FormRef back = j.get<FormRef>();
    CHECK(back.plugin == r.plugin && back.localId == r.localId, "FormRef json roundtrip");

    {
        using outfitcannon::game::CatalogItem;
        using outfitcannon::game::GroupCatalogItems;
        CatalogItem base;
        base.ref.plugin = "Skyrim.esm";
        base.ref.localId = 1;
        base.name = "Iron Helmet";
        base.baseName = "Iron Helmet";
        base.plugin = "Skyrim.esm";
        base.groupKey = "Skyrim.esm:000001";
        base.isBase = true;
        CatalogItem ench;
        ench.ref.plugin = "Skyrim.esm";
        ench.ref.localId = 2;
        ench.name = "Iron Helmet of Alchemy";
        ench.baseName = "Iron Helmet";
        ench.enchantLabel = "Alchemy";
        ench.plugin = "Skyrim.esm";
        ench.groupKey = "Skyrim.esm:000001";
        ench.isBase = false;
        CatalogItem alone;
        alone.ref.plugin = "Skyrim.esm";
        alone.ref.localId = 3;
        alone.name = "Leather Hood";
        alone.baseName = "Leather Hood";
        alone.plugin = "Skyrim.esm";
        alone.groupKey = "Skyrim.esm:000003";
        alone.isBase = true;
        std::vector<const CatalogItem*> flat{&ench, &alone, &base};
        auto groups = GroupCatalogItems(flat);
        CHECK(groups.size() == 2, "enchant family collapses");
        const auto* iron = groups[0].label == "Iron Helmet" ? &groups[0] : &groups[1];
        const auto* leather = groups[0].label == "Leather Hood" ? &groups[0] : &groups[1];
        CHECK(iron->variants.size() == 2, "iron has base+enchant");
        CHECK(iron->base == &base, "iron base pointer");
        CHECK(leather->variants.size() == 1, "leather alone");
    }

    if (fails) {
        std::cerr << fails << " failure(s)\n";
        return 1;
    }
    std::cout << "ok\n";
    return 0;
}
