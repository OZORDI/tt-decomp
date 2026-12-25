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
    enum Flags : uint8_t { kUsesLocalPose = 1 << 2 };  // named by its use in pongCreature_UpdateCollisionPose

    uint8_t m_skippedBeforeFlags[0x1AF];   // +0x000  see fragTypeLayout
    uint8_t m_flags;                       // +0x1AF

    /** The skeleton of the collision shape gets the local matrices of the bones, not the final ones. */
    bool UsesLocalPose() const;            // @ 0x820C5378
};
