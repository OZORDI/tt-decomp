/**
 * frag_type.hpp - the part of rage::fragType that characters use
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class itself, a kind of breakable object, is fragTypeLayout in
 * physics/frag_type_child.hpp.
 */
#pragma once

#include <cstdint>

struct fragType {
    enum Flags : uint8_t { kUnkBit2 = 1 << 2 };    // tested by HasFlagBit2

    uint8_t m_unk000[0x1AF];               // +0x000
    uint8_t m_flags;                       // +0x1AF

    bool HasFlagBit2() const;              // @ 0x820C5378
};
