#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace outfitcannon::model {
    // A preview clone that was made: its reference (FF......) and the NPC record it was made from.
    struct CopyRecord {
        std::uint32_t ref = 0;
        std::uint32_t base = 0;
        bool operator==(const CopyRecord&) const = default;
    };

    // Every preview clone made in this playthrough, kept in the co-save. A deleted clone can still end up in
    // the save and come back, and then this is the only way to know it. Nothing says when one is gone for good,
    // so old records only fall off the end.
    class CopyLedger {
    public:
        static constexpr std::size_t kMax = 1024;

        void Add(std::uint32_t ref, std::uint32_t base);  // the newest owner of a reused ref wins
        void Drop(std::uint32_t ref);
        void Clear() { records_.clear(); }
        [[nodiscard]] const std::vector<CopyRecord>& Records() const { return records_; }

        // Co-save form: ref, base, ref, base...
        [[nodiscard]] std::vector<std::uint32_t> ToWords() const;
        void FromWords(std::span<const std::uint32_t> words);

    private:
        std::vector<CopyRecord> records_;  // oldest first
    };
}
