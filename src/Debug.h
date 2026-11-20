#pragma once

// Compile with -DOUTFITCANNON_DEBUG=ON (see CMakePresets / CMakeLists).
// When off, OC_DEBUG expands to nothing — no format work, no log I/O.

#ifdef OUTFITCANNON_DEBUG
#    define OC_DEBUG_ENABLED 1
#    define OC_DEBUG(...)                        \
        do {                                     \
            logger::debug(__VA_ARGS__);          \
        } while (0)
#else
#    define OC_DEBUG_ENABLED 0
#    define OC_DEBUG(...) ((void)0)
#endif
