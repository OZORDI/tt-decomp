/**
 * frag_type.cpp - the part of rage::fragType that characters use
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "frag_type.hpp"

/** fragType::HasJointFrames @ 0x820C5378 | size: 0x20 */
bool fragType::HasJointFrames() const {
    return (m_flags & kHasJointFrames) != 0;
}
