/**
 * pong_network_helpers.hpp — small functions of other classes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The symbol list calls these functions pongNetMessageHolder_*, but none of them
 * has anything to do with network messages. They are helpers of the skeleton,
 * physics and curve classes and belong to those files. They stay together here
 * until those classes are complete. No other decompiled code calls them yet;
 * the callers in the original are named at each function.
 */
#pragma once

#include <cstdint>

#include "rage/data/bit_set.hpp"

namespace pongnet_misc {

// ── arrays ──────────────────────────────────────────────────────────────────

/** Element of 0x82134E90. */
struct TwoBufferEntry {
    uint32_t m_unk00[2];
    void*    m_pUnk08;                // +0x08
    uint32_t m_unk0C;
    void*    m_pUnk10;                // +0x10
};

/** `position` points into `entries`. */
void RemoveAndDelete(TwoBufferEntry** entries, uint32_t& count, TwoBufferEntry** position);   // @ 0x82134350

// ── bit set ─────────────────────────────────────────────────────────────────

/** A set of bits followed by a time. */
struct TimedBitSet : rage::BitSet {
    static constexpr int kBitCount = 5;

    float     m_unk08 = -1.0f;      // +0x08

    TimedBitSet();                  // @ 0x821D6D08

    uint8_t ToByte() const;         // @ 0x821D6E18  bit 0 first; more than 8 bits are lost
    void SetFromByte(uint8_t bits); // @ 0x821D6E90
};

// ── other classes ───────────────────────────────────────────────────────────

/**
 * History of 120 samples, 2 seconds at 60 frames per second.
 * Belongs to an object 0x821D30A8 constructs; what is sampled is not known.
 */
struct SampleHistory {
    struct alignas(16) Sample {
        float m_unk00[2] = {};
        bool  m_unk08[3] = {};
        alignas(16) float m_unk10[4] = {};
        alignas(16) float m_unk20[4] = {};
        alignas(16) float m_unk30[4] = {};
        float m_unk40[3] = {};
        float m_unk4C = 1.0f;
    };
    static_assert(sizeof(Sample) == 0x50, "SampleHistory::Sample");

    static constexpr int kSampleCount = 120;

    Sample  m_samples[kSampleCount];   // +0x0000
    int32_t m_unk2580 = 0;             // +0x2580
    int32_t m_unk2584 = 0;             // +0x2584
    int32_t m_unk2588 = 0;             // +0x2588
    Sample  m_unk2590;                 // +0x2590

    SampleHistory();                   // @ 0x821D7668
};
static_assert(sizeof(SampleHistory) == 0x25E0, "SampleHistory");

// ── menu and Flash code ─────────────────────────────────────────────────────

/** Table of up to 8 named entries. What an entry describes is not known. */
struct NamedEntryTable {
    struct Entry {
        char m_name[0x38];   // the name and other fields; the length of the name is not known
    };

    Entry   m_entries[8];                                // +0x000
    int32_t m_count;                                     // +0x1C0

    Entry* Find(const char* name);                       // @ 0x822F97B8
};

/** Sort function: compares the unsigned number at +0x04. */
struct NumberedEntry {
    uint32_t m_unk00;
    uint32_t m_number;                                   // +0x04
};
int CompareNumbers(const NumberedEntry* a, const NumberedEntry* b);   // @ 0x82329E68

} // namespace pongnet_misc
