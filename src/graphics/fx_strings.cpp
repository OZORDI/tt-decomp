/**
 * fx_strings.cpp — loose strings of a player's clothes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "fx_strings.hpp"

#include <cmath>
#include <new>

#include "physics/ph_collider_math.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/data/resource_map.hpp"

extern "C" void rage_free(void* memory);                            // @ 0x820C00C0
extern "C" void nop_8240E6D0(const char* format, ...);                  // @ 0x8240E6D0
extern void* AnimSkeletonData_FindBone(void* data, const char* name, unsigned int, unsigned int);  // @ 0x8214B8D8

namespace {

/** Moves the address of an array and the addresses in it. */
void PlaceArray(const rage::ResourceMap& map, uint32_t& array, int count) {
    rage::Relocate(array, map);
    for (int i = 0; i < count; ++i) {
        rage::Relocate(phGuestPtr<uint32_t>(array)[i], map);
    }
}

float Clamp(float value, float lower, float upper) {
    const float atLeast = phSelect(value - lower, value, lower);
    return phSelect(atLeast - upper, upper, atLeast);
}

} // namespace

// ── Strings ─────────────────────────────────────────────────────────────────

/** fxString::PlaceResource @ 0x82382F00 | size: 0x98 (was fxBallTrail_2F00_p46) */
fxString* fxString::PlaceResource(const rage::ResourceMap& map) {
    PlaceArray(map, m_pPoints, m_pointCount);
    return this;
}

/** fxString::Destruct @ 0x82382F98 | size: 0xD4 (was atSingleton_2F98_fw) */
void fxString::Destruct() {
    for (int i = 0; i < m_pointCount; ++i) {
        ::operator delete(Point(i));
    }
    ::operator delete(phGuestPtr<void>(m_pPoints));
    m_pPoints       = 0;
    m_pointCount    = 0;
    m_pointCapacity = 0;
}

/** fxString::Init @ 0x82383070 | size: 0xE4. A bone that is missing makes the game crash, as in the original. */
void fxString::Init(const AnimSkeleton* skeleton) {
    m_isReset = 1;
    for (int i = 0; i < m_pointCount; ++i) {
        const void* const bone = AnimSkeletonData_FindBone(skeleton->m_data, Point(i)->m_boneName, 0, 0);
        if (bone == nullptr) {
            nop_8240E6D0("fxString::Init() - cannot find bone '%s'!", Point(i)->m_boneName);
        }
        const uint16_t index = static_cast<const AnimBone*>(bone)->m_index;
        Point(i)->m_pBoneMatrix  = phGuestAddress(&skeleton->m_boneMatrices[index]);
        Point(i)->m_pLocalMatrix = phGuestAddress(&skeleton->m_localBones[index]);
        Matrix_FromEulersXYZ(phGuestPtr<void>(Point(i)->m_pLocalMatrix), &Point(i)->m_eulers);
    }
}

/**
 * fxStringPoint::Update @ 0x82382C00 | size: 0x300 (was LocomotionStateAnim_2C00_fw)
 *
 * The bone is pulled to where the skeleton has it. The farther away it is,
 * the wider and the slower it sways.
 */
void fxStringPoint::Update(float timeStep) {
    constexpr float kSwayTime = 0.1f;
    phVec4& bonePosition = phGuestPtr<phMat44>(m_pBoneMatrix)->row[3];
    phVec4 sway = {};
    if (m_mass > 0.0f) {
        m_position = m_position + m_velocity * timeStep;
        const phVec4 way = m_position - bonePosition;
        const float distance = sqrtf(phDot3(way, way));
        if (distance > m_maxDistance) {
            m_position = phScale3(way, 1.0f / distance) * m_maxDistance + bonePosition;
        }
        const phVec4 force = (bonePosition - m_position) * m_stiffness + m_velocity * -m_damping;
        m_velocity = m_velocity + phScale3(force, 1.0f / m_mass) * timeStep;

        if (m_maxDistance > 0.0f) {
            float stretch = distance / m_maxDistance;
            if (stretch > 1.0f) {
                stretch = 1.0f;
            }
            const float limit = stretch == 0.0f ? 0.0f : kSwayTime / stretch;
            m_swayTime = Clamp(m_swayTime, -limit, limit);
            if (m_isSwayingUp) {
                m_swayTime += timeStep;
                if (m_swayTime > limit) {
                    m_swayTime    = limit;
                    m_isSwayingUp = 0;
                }
            } else {
                m_swayTime -= timeStep;
                if (m_swayTime < -limit) {
                    m_swayTime    = -limit;
                    m_isSwayingUp = 1;
                }
            }
            sway = m_sway * stretch * (limit == 0.0f ? 0.0f : m_swayTime / limit);
        }
    } else {
        m_velocity = {};
        m_position = bonePosition;
    }
    phGuestPtr<phMat44>(m_pBoneMatrix)->row[3] = m_position;
    phVec4 eulers = sway + m_eulers;
    Matrix_FromEulersXYZ(phGuestPtr<void>(m_pLocalMatrix), &eulers);
}

// ── Groups ──────────────────────────────────────────────────────────────────

/** fxStringGroup::PlaceResource @ 0x82383158 | size: 0xC8 (was game_3158) */
fxStringGroup* fxStringGroup::PlaceResource(const rage::ResourceMap& map) {
    m_pVtable = 0x8203A430;
    rage::Relocate(m_pStrings, map);
    for (int i = 0; i < m_stringCount; ++i) {
        uint32_t& string = phGuestPtr<uint32_t>(m_pStrings)[i];
        rage::Relocate(string, map);
        if (string != 0) {
            phGuestPtr<fxString>(string)->PlaceResource(map);
        }
    }
    return this;
}

/** fxStringGroup::Destruct @ 0x82383220 | size: 0x114 (was atSingleton_3220) */
void fxStringGroup::Destruct() {
    m_pVtable = 0x8203A430;
    for (int i = 0; i < m_stringCount; ++i) {
        if (fxString* const string = String(i)) {
            string->Destruct();
            rage_free(string);
        }
    }
    ::operator delete(phGuestPtr<void>(m_pStrings));
    m_pStrings       = 0;
    m_stringCount    = 0;
    m_stringCapacity = 0;
    m_pVtable = 0x820276C4;
}

/** fxStringGroup::DeletingDestructor @ 0x8218B370 | size: 0x4C (was fxStringGroup_vfn_0) */
fxStringGroup* fxStringGroup::DeletingDestructor(uint32_t flags) {
    Destruct();
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** fxStringGroup::Update @ 0x82383338 | size: 0xEC (was game_3338) */
void fxStringGroup::Update(float timeStep) {
    for (int i = 0; i < m_stringCount; ++i) {
        fxString* const string = String(i);
        if (string->m_isReset) {
            string->m_isReset = 0;
            for (int j = 0; j < string->m_pointCount; ++j) {
                fxStringPoint* const point = string->Point(j);
                point->m_position = phGuestPtr<phMat44>(point->m_pBoneMatrix)->row[3];
            }
        }
        for (int j = 0; j < string->m_pointCount; ++j) {
            string->Point(j)->Update(timeStep);
        }
    }
}
