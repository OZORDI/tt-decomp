/**
 * frag_type.hpp - the part of rage::fragType that characters use
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class itself, a kind of breakable object, is fragTypeLayout in
 * physics/frag_type_child.hpp.
 */
#pragma once

#include <cstdint>

namespace rage {

struct fragType {
    enum Flags : uint8_t { kHasJointFrames = 1 << 2 };  // some bone has rotations of its own

    uint8_t m_skippedBeforeFlags[0x1AF];   // +0x000  not described here
    uint8_t m_flags;                       // +0x1AF

    bool HasJointFrames() const;           // @ 0x820C5378
};

}  // namespace rage

using rage::fragType;
