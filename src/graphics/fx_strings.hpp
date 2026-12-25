/**
 * fx_strings.hpp — loose strings of a player's clothes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "physics/ph_bound_layout.hpp"
#include "rage/at_array.hpp"
#include "rage/data/dat_base.hpp"

namespace rage { struct ResourceMap; }
struct AnimLocalBone;
struct AnimSkeleton;

/** A bone at the end of a spring. It also sways to and fro. 0x90 bytes. */
struct fxStringPoint {
    AnimLocalBone* m_pLocalBone;  // +0x00  in the skeleton
    phMat44* m_pBoneMatrix;      // +0x04  in the skeleton
    uint8_t  m_paddingAfterBoneMatrix[8];  // +0x08
    phVec4   m_velocity;         // +0x10
    phVec4   m_position;         // +0x20
    bool     m_isSwayingUp;      // +0x30
    float    m_swayTime;         // +0x34
    uint8_t  m_reservedBeforeBoneName;  // +0x38  purpose unknown
    char     m_boneName[0x23];   // +0x39
    float    m_mass;             // +0x5C  not above 0: the bone follows the skeleton
    phVec4   m_eulers;           // +0x60  rotation at rest
    phVec4   m_sway;             // +0x70  largest rotation to add
    float    m_stiffness;        // +0x80
    float    m_damping;          // +0x84
    float    m_maxDistance;      // +0x88  from where the skeleton has the bone
    uint8_t  m_paddingAfterMaxDistance[4];  // +0x8C

    void Update(float timeStep);                      // @ 0x82382C00
};
static_assert(sizeof(void*) != 4 || sizeof(fxStringPoint) == 0x90, "fxStringPoint");

struct fxString {
    /** For an object in a resource file. @ 0x82382F00 */
    explicit fxString(const rage::ResourceMap& map);
    ~fxString();                                      // @ 0x82382F98

    /** Looks up the bones of the points. @ 0x82383070 */
    void Init(const AnimSkeleton* skeleton);
    /** Brings all points to rest. Expanded inline in the original. */
    void Reset();

    atArray<fxStringPoint*> m_points;    // +0x00
    bool m_isReset;                      // +0x08  the points still have to move to their bones
};

inline void fxString::Reset() {
    m_isReset = true;
    for (fxStringPoint* point : m_points) {
        point->m_velocity    = {};
        point->m_position    = {};
        point->m_isSwayingUp = true;
        point->m_swayTime    = 0.0f;
    }
}

/** All the strings of a character [vtable @ 0x8203A430]. pongPlayer +0x17FC. */
class fxStringGroup : public rage::datBase {
public:
    /** For an object in a resource file. @ 0x82383158 */
    explicit fxStringGroup(const rage::ResourceMap& map);
    ~fxStringGroup() override;                        // [0] @ 0x8218B370, body @ 0x82383220

    void Update(float timeStep);                      // @ 0x82383338

    uint8_t  m_reservedAtStart[0x20];                 // +0x04  purpose unknown
    atArray<fxString*> m_strings;                     // +0x24
};
static_assert(sizeof(void*) != 4 || sizeof(fxStringGroup) == 0x2C, "fxStringGroup");
