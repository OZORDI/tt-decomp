/**
 * pong_creature_type.cpp - data shared by all creatures of one type
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "creature_internal.hpp"
#include "pong_creature.hpp"

extern "C" void atHashMap_Clear(void* table);  // @ 0x8234C0E0

/**
 * pongCreatureType::~pongCreatureType @ 0x820C2DA0 | size: 0x50
 * (body 0x820C2E80, size 0x100)
 */
pongCreatureType::~pongCreatureType() {
    delete[] m_clips;
    m_clips = nullptr;

    if (m_unk18) {
        DeleteObject(m_unk18);
        m_unk18 = nullptr;
    }
    if (m_drawable) {
        DeleteObject(m_drawable);
        m_drawable = nullptr;
    }
    if (m_textures) {
        DeleteObject(m_textures);
        m_textures = nullptr;
    }
    atHashMap_Clear(&m_buckets);
}

/**
 * pongAnimationInfo::~pongAnimationInfo @ 0x820C3040 | size: 0xB4
 *
 * The clip is not owned. The original function also handles the deletion of
 * an array of these, which the compiler generates here.
 */
pongAnimationInfo::~pongAnimationInfo() = default;
