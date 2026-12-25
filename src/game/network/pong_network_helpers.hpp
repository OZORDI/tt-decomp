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

// ── bit set ─────────────────────────────────────────────────────────────────

/** A set of bits followed by a time. */
struct TimedBitSet : rage::BitSet {
    static constexpr int kBitCount = 5;

    float     m_time;               // +0x08

    TimedBitSet();                  // @ 0x821D6D08

    /** Clears the bits and the time; inlined in the original. */
    void Reset() {
        for (int word = 0; word < m_wordCount; ++word) {
            m_pWords[word] = 0;
        }
        m_time = -1.0f;
    }

    uint8_t ToByte() const;         // @ 0x821D6E18  bit 0 first; more than 8 bits are lost
    void SetFromByte(uint8_t bits); // @ 0x821D6E90
};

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
    uint32_t m_reservedAtStart;                          // +0x00  not compared, purpose unknown
    uint32_t m_number;                                   // +0x04
};
int CompareNumbers(const NumberedEntry* a, const NumberedEntry* b);   // @ 0x82329E68

} // namespace pongnet_misc
