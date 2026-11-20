#include "game/Clipboard.h"

namespace outfitcannon::game {
    Clipboard& Clipboard::Get() {
        static Clipboard c;
        return c;
    }
}
