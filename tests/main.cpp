#include "model/FormRef.h"
#include "model/Slots.h"

#include <cstdlib>
#include <iostream>
#include <string>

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
    CHECK(ManagedSlots().size() == 14, "14 managed slots 30-43");
    CHECK(FindSlot(30) && std::string(FindSlot(30)->name) == "Head", "Head slot");
    CHECK(FindSlot(44) && std::string(FindSlot(44)->name) == "Mouth", "Mouth slot");
    CHECK(FindSlot(61) && FindSlot(61)->bit == (1u << 31), "FX01 bit");
    CHECK(FindSlot(36) && FindSlot(36)->bit == (1u << 6), "Ring bit");
    CHECK(IsManagedSlot(30) && !IsManagedSlot(44), "managed vs extended");
    CHECK(MaskTouchesManaged(1u << 2), "Body mask");
    CHECK(!MaskTouchesManaged(1u << 20), "DecapHead not managed");

    FormRef r;
    r.plugin = "Skyrim.esm";
    r.localId = 0x1396A;
    nlohmann::json j = r;
    FormRef back = j.get<FormRef>();
    CHECK(back.plugin == r.plugin && back.localId == r.localId, "FormRef json roundtrip");

    if (fails) {
        std::cerr << fails << " failure(s)\n";
        return 1;
    }
    std::cout << "ok\n";
    return 0;
}
