/**
 * frag_type.cpp - the part of rage::fragType that characters use
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "frag_type.hpp"

/** fragType::UsesLocalPose @ 0x820C5378 | size: 0x20 */
bool fragType::UsesLocalPose() const {
    return (m_flags & kUsesLocalPose) != 0;
}
