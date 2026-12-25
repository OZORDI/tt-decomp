/**
 * fx_hair.cpp - hair that hangs from the head and swings, such as a ponytail
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "fx_hair.hpp"

#include "fx_cloth.hpp"
#include "physics/ph_cloth_topology.hpp"
#include "pong_creature.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/math/rounded_product.hpp"
#include "rage/time_manager.hpp"

#include <cmath>
#include <cstring>

struct netCallback;

extern "C" void rage_DebugLog(const char* format, ...);

extern void* AnimSkeletonData_FindBone(void* skeletonData, const char* boneName, unsigned int unused1,
                                       unsigned int unused2);                         // @ 0x8214B8D8
extern void Matrix_FromAxisAngle(phMat44* matrix, const float* axis, float angle);    // @ 0x820C3DA0, 3x3 only
extern void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);            // @ 0x820C3BC8, 3x3 only
/** Turns a matrix by the rotation from one direction to another. @ 0x820FE860 */
extern void phMatrix33_TurnTowards(phMat44* matrix, const phVec4* from, const phVec4* to);
/** Whether the rows are unit vectors at right angles. The tolerance is not used. @ 0x820FE710 */
extern bool phMatrix33_IsOrthonormal(const phMat44* matrix, float tolerance);

namespace {

constexpr int   kPointsPerRing = 3;
constexpr float kAirDrag = 0.25f;              // @ 0x825C8080, a writable global in the original
constexpr float kUnitTolerance = 1e-4f;        // @ 0x82079B18
constexpr float kOrthonormalTolerance = 0.01f; // @ 0x825C8078

bool IsUnit(const phVec4& v) {
    return std::fabs(phDot3(v, v) - 1.0f) <= kUnitTolerance;
}

void SetIdentity(phMat44& matrix) {  // the w lanes of the rows stay undefined
    for (int row = 0; row < 3; ++row) {
        matrix.row[row].x = row == 0 ? 1.0f : 0.0f;
        matrix.row[row].y = row == 1 ? 1.0f : 0.0f;
        matrix.row[row].z = row == 2 ? 1.0f : 0.0f;
    }
    matrix.row[3] = phSplat(0.0f);
}

/** v * s, each lane rounded before it goes into a sum. */
phVec4 RoundedScale(const phVec4& v, float s) {
    return {rage::RoundedProduct(v.x, s), rage::RoundedProduct(v.y, s), rage::RoundedProduct(v.z, s),
            rage::RoundedProduct(v.w, s)};
}

void TurnAbout(phMat44& matrix, const phVec4& axis, float angle) {
    alignas(16) phMat44 turn;
    Matrix_FromAxisAngle(&turn, &axis.x, angle);
    Matrix_MultiplyColumns(&matrix, &turn);
}

}  // namespace

// ---------------------------------------------------------------------------
// fxHair
// ---------------------------------------------------------------------------

/** fxHair::fxHair @ 0x820FEB38 | size: 0x320 (was pongShadowMap_EB38_p46) */
fxHair::fxHair(const rage::ResourceMap& map) : m_segments(map), m_restPoints(map), m_reservedLists{atArray<uint32_t>(map), atArray<uint32_t>(map)} {
    for (Segment*& segment : m_segments) {
        rage::Relocate(segment, map);
        if (segment != nullptr) {
            rage::Relocate(segment->m_boneMatrix, map);
        }
    }
    rage::Relocate(m_simulation, map);
    if (m_simulation != nullptr) {
        rage::phVerletCloth_Place(m_simulation, &map);
    }
    rage::Relocate(m_topology, map);
    if (m_topology != nullptr) {
        rage::phClothTopology_Place(m_topology, &map);
    }
    rage::Relocate(m_pTurnMatrices[0], map);
    rage::Relocate(m_pTurnMatrices[1], map);
    SetIdentity(m_turnedRootMatrix);
    SetIdentity(m_turnedParentMatrix);
}

/** fxHair::~fxHair @ 0x820FEE58, deleting destructor @ 0x820FEAE8 | size: 0x21C (was atSingleton_EE58_fw) */
fxHair::~fxHair() {
    for (Segment* segment : m_segments) {
        rage_free(segment);
    }
    m_segments.Reset();
}

/** fxHair::Init @ 0x820FF078 | size: 0x110 */
void fxHair::Init(const pongCreature* creature) {
    const AnimSkeleton* const skeleton = creature->m_skeleton;
    for (int i = 0; i < m_segments.GetCount(); ++i) {
        Segment* const segment = m_segments[i];
        const auto* const bone =
            static_cast<const crBoneData*>(AnimSkeletonData_FindBone(skeleton->m_data, segment->m_boneName, 0, 0));
        if (bone == nullptr) {
            rage_DebugLog("fxHair::Init() - cannot find bone '%s'!", segment->m_boneName);  // and then fails
        }
        if (i == 0) {
            m_parentBone = bone->m_parent;
            m_parentMatrix = reinterpret_cast<phMat44*>(skeleton->m_boneMatrices[m_parentBone->m_index]);
            m_parentLocalBone = &skeleton->m_localBones[m_parentBone->m_index];
        }
        segment->m_boneMatrix = reinterpret_cast<phMat44*>(skeleton->m_boneMatrices[bone->m_index]);
        segment->m_localBone = &skeleton->m_localBones[bone->m_index];
    }
    phVerletCloth_UpdateAfterJump(m_simulation);
}

/** fxHair::Reset @ 0x820FF188 | size: 0xD4 (was game_F188) */
void fxHair::Reset() {
    const rage::phVerletCloth& simulation = *m_simulation;
    for (int i = 0; i < m_restPoints.GetCount(); ++i) {
        const phVec4 position = phTransformPoint(*m_segments[0]->m_boneMatrix, m_restPoints[i]);
        GetLastPositions(simulation)[i] = position;
        GetPositions(simulation)[i] = position;
    }
    phVerletCloth_UpdateAfterJump(m_simulation);
}

/** fxHair::Update @ 0x820FF260 | size: 0x4E4 (was phBoundCapsule_F260_g) */
void fxHair::Update() {
    // Turns the head and the first bone about the x axis of the head.
    const float z = (m_restTurnMatrices[1].row[1].z - m_pTurnMatrices[1]->row[1].z) + (m_restTurnMatrices[0].row[1].z - m_pTurnMatrices[0]->row[1].z);
    const float x = (m_restTurnMatrices[1].row[2].x - m_pTurnMatrices[1]->row[2].x) + (m_restTurnMatrices[0].row[2].x - m_pTurnMatrices[0]->row[2].x);
    const float angle = m_turnAbsoluteScale * std::fabs(x) + m_turnScale * z + m_turnOffset;
    alignas(16) const phVec4 axis = m_parentMatrix->row[0];
    alignas(16) phMat44 turn = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {}}};
    TurnAbout(turn, axis, angle);

    m_turnedParentMatrix = *m_parentMatrix;
    TurnAbout(m_turnedParentMatrix, axis, angle);

    const phMat44& root = *m_segments[0]->m_boneMatrix;
    const phVec4 offset = root.row[3] - m_parentMatrix->row[3];
    m_turnedRootMatrix = root;
    m_turnedRootMatrix.row[3] = m_turnedRootMatrix.row[3] + (phRotate(turn, offset) - offset);

    const rage::phVerletCloth& simulation = *m_simulation;
    int point = 0;
    for (; point < kPointsPerRing; ++point) {
        const phVec4 position = phTransformPoint(m_turnedRootMatrix, m_restPoints[point]);
        GetLastPositions(simulation)[point] = position;
        GetPositions(simulation)[point] = position;
    }
    for (const Segment* segment : m_segments) {
        for (int i = 0; i < kPointsPerRing; ++i, ++point) {
            const phVec4 rest = phTransformPoint(m_turnedRootMatrix, m_restPoints[point]);
            phVec4& position = GetPositions(simulation)[point];
            const phVec4 result = phAddScaled(position, rest - position, segment->m_stiffness);
            GetLastPositions(simulation)[point] = result;
            position = result;
        }
    }
    if (m_isRigid) {
        Reset();
    }

    // The air slows down what moves across the surface.
    auto* const normals = static_cast<phVec4*>(__builtin_alloca(simulation.m_vertexCount * sizeof(phVec4)));
    phVerletCloth_CalcNormals(m_simulation, normals, m_topology);
    const float drag = g_timeManager.m_timeScale * kAirDrag;
    for (int i = m_simulation->m_firstFree; i < simulation.m_vertexCount; ++i) {
        phVec4& position = GetPositions(simulation)[i];
        const phVec4 movement = position - GetLastPositions(simulation)[i];
        position = position - RoundedScale(normals[i] * phDot3(normals[i], movement), drag);
    }
    m_simulation->UpdateAttached(g_timeManager.m_frameTime, nullptr);
}

/** fxHair::UpdateBones @ 0x820FF748 | size: 0x490 (was LocomotionStateAnim_F748_g) */
void fxHair::UpdateBones() {
    *m_parentMatrix = m_turnedParentMatrix;
    *m_segments[0]->m_boneMatrix = m_turnedRootMatrix;

    int i = 1;
    for (; i < m_segments.GetCount(); ++i) {
        phMat44& previous = *m_segments[i - 1]->m_boneMatrix;
        phMat44& matrix = *m_segments[i]->m_boneMatrix;
        std::memcpy(&matrix, m_segments[i]->m_localBone->m_matrix, sizeof(matrix));
        Matrix_PostMultiply(&matrix, &previous);

        // The bone goes to its ring, and the one before it turns towards it.
        alignas(16) const phVec4 oldDirection = phNormalize3(matrix.row[3] - previous.row[3]);
        const auto* const ring =
            &GetPositions(*m_simulation)[i * kPointsPerRing];
        matrix.row[3] = ring[0] * 0.25f + ring[1] * 0.25f + ring[2] * 0.5f;
        alignas(16) const phVec4 newDirection = phNormalize3(matrix.row[3] - previous.row[3]);
        if (IsUnit(oldDirection) && IsUnit(newDirection)) {
            const phMat44 saved = previous;
            phMatrix33_TurnTowards(&previous, &oldDirection, &newDirection);
            Matrix_Orthonormalize(&previous.row[0].x);
            if (!phMatrix33_IsOrthonormal(&previous, kOrthonormalTolerance)) {
                previous = saved;
            }
        }
    }

    // Nothing comes after the last bone, so it points where the one before it does.
    const phMat44& previous = *m_segments[i - 2]->m_boneMatrix;
    phMat44& last = *m_segments[i - 1]->m_boneMatrix;
    for (int row = 0; row < 3; ++row) {
        last.row[row] = previous.row[row];
    }
}

// ---------------------------------------------------------------------------
// fxHairGroup
// ---------------------------------------------------------------------------

/** fxHairGroup::fxHairGroup @ 0x820FFBD8 | size: 0xD0 (was game_FBD8) */
fxHairGroup::fxHairGroup(const rage::ResourceMap& map) : m_hairs(map) {
    for (int i = 0; i < m_hairs.GetCount(); ++i)
        rage::RelocateObject(m_hairs[i], map);
}

/** fxHairGroup::~fxHairGroup @ 0x820FFCA8, deleting destructor @ 0x820FEA98 | size: 0x118 (was atSingleton_FCA8_fw) */
fxHairGroup::~fxHairGroup() {
    for (fxHair* hair : m_hairs) {
        delete hair;
    }
    m_hairs.Reset();
}

/** fxHairGroup::UpdatePose @ 0x820FFDC0 | size: 0x140 (was LocomotionStateAnim_FDC0_g) */
void fxHairGroup::UpdatePose(crAnimFrame* frame, AnimSkeleton* skeleton) {
    for (fxHair* hair : m_hairs) {
        hair->UpdateBones();
        AnimSkeleton_CalcLocalMatricesFrom(skeleton, hair->m_parentBone);

        // The bones only turn, so they keep their lengths.
        const crBoneData* bone = hair->m_parentBone;
        std::memcpy(&hair->m_parentLocalBone->m_matrix[12], bone->m_restTranslation, sizeof(bone->m_restTranslation));
        for (fxHair::Segment* segment : hair->m_segments) {
            bone = bone->m_firstChild;
            std::memcpy(&segment->m_localBone->m_matrix[12], bone->m_restTranslation, sizeof(bone->m_restTranslation));
        }
    }
    for (int i = 0; i < frame->m_dofs.m_count; ++i) {
        AnimSkeleton_ReadDof(frame->m_dofs[i], 0.0f, skeleton);
    }
}
