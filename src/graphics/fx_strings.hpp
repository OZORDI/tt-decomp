/**
 * fx_strings.hpp — loose strings of a player's clothes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The objects come out of the resource file of a character and keep the
 * original layout: pointers are 32-bit addresses.
 */
#pragma once

#include <cstdint>

#include "physics/ph_bound_layout.hpp"

namespace rage { class datResourceMap; }
struct AnimSkeleton;

/** A bone at the end of a spring. It also sways to and fro. 0x90 bytes. */
struct fxStringPoint {
    uint32_t m_pLocalMatrix;     // +0x00  in the skeleton
    uint32_t m_pBoneMatrix;      // +0x04  in the skeleton
    uint8_t  m_unk08[8];         // +0x08
    phVec4   m_velocity;         // +0x10
    phVec4   m_position;         // +0x20
    uint8_t  m_isSwayingUp;      // +0x30
    uint8_t  m_unk31[3];         // +0x31
    float    m_swayTime;         // +0x34
    uint8_t  m_unk38;            // +0x38
    char     m_boneName[0x23];   // +0x39
    float    m_mass;             // +0x5C  not above 0: the bone follows the skeleton
    phVec4   m_eulers;           // +0x60  rotation at rest
    phVec4   m_sway;             // +0x70  largest rotation to add
    float    m_stiffness;        // +0x80
    float    m_damping;          // +0x84
    float    m_maxDistance;      // +0x88  from where the skeleton has the bone
    uint8_t  m_unk8C[4];         // +0x8C

    void Update(float timeStep);                      // @ 0x82382C00
};
PH_CHECK_OFFSET(fxStringPoint, m_mass, 0x5C);
static_assert(sizeof(fxStringPoint) == 0x90, "fxStringPoint");

struct fxString {
    uint32_t m_pPoints;          // +0x00  array of fxStringPoint pointers
    uint16_t m_pointCount;       // +0x04
    uint16_t m_pointCapacity;    // +0x06
    uint8_t  m_isReset;          // +0x08  the points still have to move to their bones

    fxString* PlaceResource(const rage::datResourceMap* map);  // @ 0x82382F00
    void Destruct();                                  // @ 0x82382F98
    void Init(const AnimSkeleton* skeleton);          // @ 0x82383070
    void Reset();

    fxStringPoint* Point(int index) const {
        return phGuestPtr<fxStringPoint>(phGuestPtr<uint32_t>(m_pPoints)[index]);
    }
};

/** Has no address of its own: it is part of pongPlayer_Reset. */
inline void fxString::Reset() {
    m_isReset = 1;
    for (int i = 0; i < m_pointCount; ++i) {
        fxStringPoint* const point = Point(i);
        point->m_velocity    = {};
        point->m_position    = {};
        point->m_isSwayingUp = 1;
        point->m_swayTime    = 0.0f;
    }
}

/** fxStringGroup [vtable @ 0x8203A430]. pongPlayer +0x17FC. */
struct fxStringGroup {
    uint32_t m_pVtable;          // +0x00
    uint8_t  m_unk04[0x20];      // +0x04
    uint32_t m_pStrings;         // +0x24  array of fxString pointers
    uint16_t m_stringCount;      // +0x28
    uint16_t m_stringCapacity;   // +0x2A

    fxStringGroup* PlaceResource(const rage::datResourceMap* map);  // @ 0x82383158
    void Destruct();                                  // @ 0x82383220
    fxStringGroup* DeletingDestructor(uint32_t flags);  // [0] @ 0x8218B370
    void Update(float timeStep);                      // @ 0x82383338

    fxString* String(int index) const {
        return phGuestPtr<fxString>(phGuestPtr<uint32_t>(m_pStrings)[index]);
    }
};
PH_CHECK_OFFSET(fxStringGroup, m_pStrings, 0x24);
