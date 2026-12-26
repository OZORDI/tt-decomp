/**
 * pong_creature_type.cpp - data shared by all creatures of one type
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "creature_internal.hpp"
#include "game/pong_drawable.hpp"
#include "graphics/grc_texture.hpp"
#include "pong_creature.hpp"
#include "platform/resource_arrays.hpp"

/** pongCreatureType::~pongCreatureType @ 0x820C2E80, deleting destructor @ 0x820C2DA0 | size: 0x100 */
pongCreatureType::~pongCreatureType() {
    hostResource_DeleteArray(m_clips, m_clipCount);
    m_clips = nullptr;

    if (m_fragType) {
        DeleteObject(m_fragType);
        m_fragType = nullptr;
    }
    if (m_drawable) {
        delete m_drawable;
        m_drawable = nullptr;
    }
    if (m_textures) {
        delete m_textures;
        m_textures = nullptr;
    }
}

/**
 * pongAnimationInfo::~pongAnimationInfo, deleting destructor @ 0x820C3040 | size: 0xB4
 *
 * The clip is not owned. The function of the original also deletes arrays.
 */
pongAnimationInfo::~pongAnimationInfo() = default;
