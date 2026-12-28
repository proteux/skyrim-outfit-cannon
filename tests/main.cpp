#include "game/Catalog.h"
#include "model/AimScore.h"
#include "model/Assignment.h"
#include "model/CopyLedger.h"
#include "model/FormRef.h"
#include "model/OutfitKinds.h"
#include "model/Slots.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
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

    {
        const FormRef robe{ "A.esp", 1 };
        const FormRef boots{ "A.esp", 2 };
        const FormRef other{ "B.esp", 1 };
        const OutfitMap want{ { 32, robe }, { 34, robe }, { 37, boots } };
        CHECK(WornMatches(want, want), "same outfit matches");
        CHECK(!WornMatches(want, { { 32, robe }, { 34, robe } }), "missing piece differs");
        CHECK(!WornMatches(want, { { 32, other }, { 37, boots } }), "reverted body differs");
        CHECK(!WornMatches(want, { { 32, robe }, { 37, boots }, { 31, other } }), "extra managed piece differs");
        CHECK(WornMatches(want, { { 32, robe }, { 37, boots }, { 44, other } }), "extra unmanaged piece ignored");
        CHECK(WornMatches({}, {}), "undressed stays undressed");
        const FormRef cloak{ "B.esp", 2 };
        const auto diff = DiffWorn(want, { { 32, other }, { 44, other }, { 37, boots }, { 46, cloak }, { 47, cloak } });
        CHECK(diff.extra.size() == 1 && diff.extra[0].key() == other.key(), "diff extra listed once");
        CHECK(diff.missing.size() == 1 && diff.missing[0].key() == robe.key(), "diff missing listed once");
        CHECK(diff.unchecked.size() == 1 && diff.unchecked[0].key() == cloak.key(), "diff unchecked listed once");
        CHECK(!WornMatches({}, { { 32, robe } }), "undressed differs from dressed");

        AssignmentState state;
        state.legacyImported = true;
        state.actors[0xFE0B09A1] = Assignment{ want, { boots } };
        state.actors[0x14] = {};
        state.given[0x15] = { boots, boots, robe };
        AssignmentState loaded;
        std::string err;
        CHECK(ParseAssignments(SerializeAssignments(state), loaded, err), "assignments parse");
        CHECK(loaded.legacyImported && loaded.actors.size() == 2, "assignments roundtrip");
        CHECK(WornMatches(want, loaded.actors[0xFE0B09A1].slots), "assignment slots roundtrip");
        CHECK(loaded.actors[0xFE0B09A1].added.size() == 1, "assignment added roundtrip");
        CHECK(loaded.given.size() == 1 && loaded.given[0x15] == state.given[0x15], "given items roundtrip, duplicates kept");
        AssignmentState old;
        CHECK(ParseAssignments(R"({"legacyImported":true,"actors":[]})", old, err) && old.given.empty(),
              "saves without given items load");
        CHECK(!ParseAssignments("{broken", loaded, err) && loaded.actors.size() == 2, "bad data leaves state alone");

        std::vector<FormRef> refs{ robe };
        MergeRefs(refs, { robe, boots });
        CHECK(refs.size() == 2, "MergeRefs dedupes");

        namespace fs = std::filesystem;
        const auto root = fs::temp_directory_path() / "outfitcannon_tests";
        fs::remove_all(root);
        CHECK(ReadLegacyAssignments(root).empty(), "no legacy folder");
        const auto dir = root / "SKSE" / "Plugins" / "OutfitCannon" / "assignments";
        fs::create_directories(dir);
        const std::string body = R"({"slots":{"32":{"plugin":"A.esp","formId":"0x000001"}}})";
        std::ofstream(dir / "560387B5.json") << body;
        std::ofstream(dir / "FF001702.json") << body;
        std::ofstream(dir / "B85EE489.json") << R"({"slots":{}})";
        std::ofstream(dir / "00019823.json") << "{broken";
        const auto legacy = ReadLegacyAssignments(root);
        CHECK(legacy.size() == 1 && legacy.contains(0x560387B5), "legacy skips temp, empty and broken");
        fs::remove_all(root);
    }

    {
        // Eye at 120 units, looking along +Y. `side` and `ahead` place the actor's feet.
        const auto at = [](float side, float ahead) {
            return ScoreAim({side, ahead, -120.0F}, 128.0F, {0.0F, 1.0F, 0.0F}, std::hypot(side, ahead));
        };
        CHECK(at(0, 3000).angle == 0.0F && at(100, 500).angle > 0.0F, "aim on and off the body");
        CHECK(BetterAim(at(0, 3000), at(60, 300)), "far under crosshair beats near off-centre");
        CHECK(!BetterAim(at(60, 300), at(0, 3000)), "and not the other way round");
        CHECK(BetterAim(at(0, 300), at(0, 3000)), "both under crosshair: closer wins");
        CHECK(BetterAim(at(78, 1000), at(178, 1000)), "neither under crosshair: nearer the centre wins");
        CHECK(BetterAim(at(58, 300), at(328, 3100)), "similar angle: closer wins");
        CHECK(!at(0, -300).ahead, "behind the camera");
        // Aiming down at the shins of someone close still counts as on the body.
        CHECK(ScoreAim({0, 100, -120}, 128.0F, {0, 0.7071F, -0.7071F}, 100).angle == 0.0F, "leg aim up close");
    }

    {
        // NFF ranks: 0 Normal, 1 Town, 2 Home, 3 Normal+Town, 4 Normal+Home, 5 Town+Home, 6 all.
        const auto has = [](int rank, bool normal, bool town, bool home) {
            const auto k = OutfitKindsFromRank(rank);
            return HasOutfitKind(k, 0) == normal && HasOutfitKind(k, 1) == town && HasOutfitKind(k, 2) == home;
        };
        CHECK(has(0, true, false, false) && has(1, false, true, false) && has(2, false, false, true), "single kinds");
        CHECK(has(3, true, true, false) && has(4, true, false, true) && has(5, false, true, true), "kind pairs");
        CHECK(has(6, true, true, true) && has(-2, true, true, true) && has(7, true, true, true), "all or unknown");
        CHECK(NearestOutfitKind(OutfitKindsFromRank(3), 2) == 1, "Home falls back to Town");
        CHECK(NearestOutfitKind(OutfitKindsFromRank(4), 1) == 0, "Town falls back to Normal");
        CHECK(NearestOutfitKind(OutfitKindsFromRank(2), 0) == 2, "only Home");
        CHECK(NearestOutfitKind(OutfitKindsFromRank(6), 2) == 2, "kept when present");
    }

    {
        CopyLedger ledger;
        ledger.Add(0xFF000001, 0);
        ledger.Add(0x00012345, 5);
        CHECK(ledger.Records().empty(), "no base, or not a spawned reference: never recorded");
        ledger.Add(0xFF000001, 5);
        ledger.Add(0xFF000002, 6);
        ledger.Add(0xFF000001, 7);
        CHECK(ledger.Records() == (std::vector<CopyRecord>{{0xFF000002, 6}, {0xFF000001, 7}}), "reused ID: newest wins");

        CopyLedger loaded;
        loaded.Add(0xFF000009, 9);
        loaded.FromWords(ledger.ToWords());
        CHECK(loaded.Records() == ledger.Records(), "co-save round trip replaces what was there");
        loaded.FromWords(std::vector<std::uint32_t>{0xFF000001, 0, 0xFF000002, 6, 0xFF000003});
        CHECK(loaded.Records() == (std::vector<CopyRecord>{{0xFF000002, 6}}), "missing mod and cut-off data dropped");

        ledger.Clear();
        for (std::uint32_t i = 1; i <= CopyLedger::kMax + 1; ++i) {
            ledger.Add(0xFF000000 + i, 5);
        }
        CHECK(ledger.Records().size() == CopyLedger::kMax && ledger.Records().front().ref == 0xFF000002,
              "full: the oldest falls off");
    }

    if (fails) {
        std::cerr << fails << " failure(s)\n";
        return 1;
    }
    std::cout << "ok\n";
    return 0;
}
