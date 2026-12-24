/**
 * fx_strings.cpp — loose strings of a player's clothes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "fx_strings.hpp"

#include <cmath>

#include "physics/ph_collider_math.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/data/resource_map.hpp"

extern "C" void rage_DebugLog(const char* format, ...);                              // @ 0x8240E6D0
extern void* AnimSkeletonData_FindBone(void* data, const char* name, unsigned int, unsigned int);  // @ 0x8214B8D8

namespace {

float Clamp(float value, float lower, float upper) {
    const float atLeast = phSelect(value - lower, value, lower);
    return phSelect(atLeast - upper, upper, atLeast);
}

} // namespace

// ── Strings ─────────────────────────────────────────────────────────────────

/** fxString::fxString @ 0x82382F00 | size: 0x98 (was fxBallTrail_2F00_p46) */
fxString::fxString(const rage::ResourceMap& map) : m_points(map), m_isReset(m_isReset) {
    for (fxStringPoint*& point : m_points) {
        rage::Relocate(point, map);
    }
}

/** fxString::~fxString @ 0x82382F98 | size: 0xD4 (was atSingleton_2F98_fw) */
fxString::~fxString() {
    for (fxStringPoint* point : m_points) {
        delete point;
    }
    m_points.Reset();
}

/** fxString::Init @ 0x82383070 | size: 0xE4. A bone that is missing makes the game crash, as in the original. */
void fxString::Init(const AnimSkeleton* skeleton) {
    m_isReset = true;
    for (fxStringPoint* point : m_points) {
        const void* const bone = AnimSkeletonData_FindBone(skeleton->m_data, point->m_boneName, 0, 0);
        if (bone == nullptr) {
            rage_DebugLog("fxString::Init() - cannot find bone '%s'!", point->m_boneName);
        }
        const uint16_t index = static_cast<const AnimBone*>(bone)->m_index;
        point->m_pBoneMatrix = reinterpret_cast<phMat44*>(&skeleton->m_boneMatrices[index]);
        point->m_pLocalBone  = &skeleton->m_localBones[index];
        Matrix_FromEulersXYZ(point->m_pLocalBone->m_matrix, &point->m_eulers);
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
    phVec4& bonePosition = m_pBoneMatrix->row[3];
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
                    m_isSwayingUp = false;
                }
            } else {
                m_swayTime -= timeStep;
                if (m_swayTime < -limit) {
                    m_swayTime    = -limit;
                    m_isSwayingUp = true;
                }
            }
            sway = m_sway * stretch * (limit == 0.0f ? 0.0f : m_swayTime / limit);
        }
    } else {
        m_velocity = {};
        m_position = bonePosition;
    }
    m_pBoneMatrix->row[3] = m_position;
    phVec4 eulers = sway + m_eulers;
    Matrix_FromEulersXYZ(m_pLocalBone->m_matrix, &eulers);
}

// ── Groups ──────────────────────────────────────────────────────────────────

/** fxStringGroup::fxStringGroup @ 0x82383158 | size: 0xC8 (was game_3158) */
fxStringGroup::fxStringGroup(const rage::ResourceMap& map) : m_strings(map) {
    for (fxString*& string : m_strings) {
        rage::RelocateObject(string, map);
    }
}

/** fxStringGroup::~fxStringGroup @ 0x82383220 | size: 0x114 (was atSingleton_3220) */
fxStringGroup::~fxStringGroup() {
    for (fxString* string : m_strings) {
        delete string;
    }
    m_strings.Reset();
}

/** fxStringGroup::Update @ 0x82383338 | size: 0xEC (was game_3338) */
void fxStringGroup::Update(float timeStep) {
    for (fxString* string : m_strings) {
        if (string->m_isReset) {
            string->m_isReset = false;
            for (fxStringPoint* point : string->m_points) {
                point->m_position = point->m_pBoneMatrix->row[3];
            }
        }
        for (fxStringPoint* point : string->m_points) {
            point->Update(timeStep);
        }
    }
}
