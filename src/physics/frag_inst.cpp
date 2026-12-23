/**
 * frag_inst.cpp — rage::fragInst [vtable @ 0x82032D2C]: an instance of an object
 * that can break. While it needs parts of its own it has an entry of fragCache.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "frag_cache.hpp"
#include "frag_cache_internal.hpp"

#include "game/creature/frag_type.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "ph_articulated_body.hpp"
#include "ph_articulated_collider.hpp"
#include "ph_collider_math.hpp"
#include "ph_level.hpp"
#include "ph_rope.hpp"
#include "ph_world.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/sys_param.hpp"

#include <string.h>

extern void*   g_phSimulatorPtr;             // @ 0x825F5BD0
extern void*   g_pPhLevel;                   // @ 0x826065E4  the physics level
extern uint8_t lbl_825D4520[];               // @ 0x825D4520  type descriptor of rage::phInstBehavior
extern uint8_t lbl_825D4544[];               // @ 0x825D4544  rage::phRope
extern const float g_identityMatrix[16];     // @ 0x825CB800
extern "C" float g_frameTimer[];             // @ 0x825CAEB8  frame timer; [3] is the number of frames in a second

extern "C" void nop_8240E6D0(const char* format, ...);                  // @ 0x8240E6D0  prints in debug builds
int   phArchetype_Release(phArchetypeRef* archetype, bool destroy);     // @ 0x822C9D98
void* rage_DynamicCast(void* object, int offset, void* fromType, void* toType,
                       int isReference);                                    // @ 0x82430978  __RTDynamicCast
void* phSimulator_ActivateInst(void* simulator, uint16_t levelIndex, int, int, int, int);  // @ 0x822C4980 (was pongBallInstance_4980_g)
void  phMatrix34TransposeMultiply(float* matrix, const float* parent);  // @ 0x821181C8
void  phMatrix34_MultiplyTranspose(float* out, const float* matrix, const float* parent);  // @ 0x8211CC88
void  phBoundComposite_CalculateExtents(phBoundCompositeLayout* composite);  // @ 0x8228E888 (was util_E888)  fits the box
float phBoundComposite_CalcRadius(const phBoundCompositeLayout* composite, const phMat44* matrices,
                                  const phVec4* centre);                                  // @ 0x8228ECB0  radius
void  phBoundComposite_MakeSymmetric(phBoundCompositeLayout* composite);  // @ 0x8228F3E0 (was pongCreatureInst_F3E0_v12)  centres the box
void  ph_SinCos(float* outCos, float* outSin, float angle);             // @ 0x820D04F0
void  rage_free(void* block);                                           // @ 0x820C00C0

sysParam PARAM_fragcachewarn("fragcachewarn");  // @ 0x825CA1F0  number of warnings that are printed
int g_fragCacheWarningCount = 0;                // @ 0x826063B4

namespace rage {

void* phInst_Construct(void* object);  // @ 0x822C8F70

namespace {

const uint32_t kVtableFragInst = 0x82032D2C;
const uint16_t kNotInLevel = 0xFFFF;
const float kPi = 3.14159274f;
const float kTwoPi = 6.28318548f;

// Virtual slots
const int kGetVelocity = 4;        // @ 0x822C90F8  zero in phInst
const int kGetAngVelocity = 5;     // @ 0x822C90F8  the same
const int kForceWasApplied = 16;   // empty in fragInst
const int kPoseWasChanged = 28;    // @ 0x8211F2A0
const int kPutIntoCache = 43;
const int kNeedsCacheEntry = 44;
const int kPlaceParts = 47;
const int kAddToLevel = 48;
const int kGetSkeleton = 53;
const int kNoCacheEntryWasFree = 57;
const int kLevelAddInstance = 7;      // of phLevelNew @ 0x822C5798
const int kLevelUpdateInstance = 11;  // @ 0x822C5998

/** A callback in the manager of breakable objects. The value is that at m_unkC0 of the instance. */
struct ManagerCallback {
    uint8_t  m_unk00[0x0C];  // +0x00
    uint32_t m_pFunction;    // +0x0C

    uint32_t Call(uint32_t value) {
        typedef uint32_t (*Function)(ManagerCallback*, uint32_t);
        return reinterpret_cast<Function>(static_cast<uintptr_t>(m_pFunction))(this, value);
    }
};

struct ManagerCallbacks {
    uint8_t         m_unk000[0x32C];
    ManagerCallback m_onAdd;        // +0x32C  the instance gets into the world
    ManagerCallback m_onRemove;     // +0x33C
    ManagerCallback m_onMove;       // +0x34C
    ManagerCallback m_onConstruct;  // +0x35C  gets the instance and returns the value
};

ManagerCallbacks* Callbacks() {
    return static_cast<ManagerCallbacks*>(g_creatureManager);
}

phLevelNew* Level() {
    return static_cast<phLevelNew*>(g_pPhLevel);
}

/** The reverse of fragPackEulers. */
phVec4 UnpackEulers(uint32_t packed) {
    const float x = static_cast<float>(packed & 0x7FF) * (1.0f / 2048.0f);
    const float y = static_cast<float>(packed >> 11 & 0x7FF) * (1.0f / 2048.0f);
    const float z = static_cast<float>(packed >> 22) * (1.0f / 1024.0f);
    return {kPi - x * kTwoPi, kPi - y * kTwoPi, kPi - z * kTwoPi, 0.0f};
}

void SinCos(float angle, float* outSin, float* outCos) {
    if (angle == 0.0f) {
        *outSin = 0.0f;
        *outCos = 1.0f;
    } else {
        ph_SinCos(outCos, outSin, angle);
    }
}

}  // namespace

/**
 * Matrix_FromEulersZYX @ 0x8211CD58 (was pongCreatureInst_CD58_fw) | size: 0x13C
 *
 * Rotation about z, then y, then x: the reverse of Matrix_GetEulersZYX. The
 * fourth lane of the rows stays.
 */
void Matrix_FromEulersZYX(phMat44* matrix, const phVec4* eulers) {
    float sinX, cosX, sinY, cosY, sinZ, cosZ;
    SinCos(eulers->x, &sinX, &cosX);
    SinCos(eulers->y, &sinY, &cosY);
    SinCos(eulers->z, &sinZ, &cosZ);
    matrix->row[0].x = cosZ * cosY;
    matrix->row[0].y = cosZ * sinY * sinX + sinZ * cosX;
    matrix->row[0].z = sinZ * sinX - cosZ * sinY * cosX;
    matrix->row[1].x = -(sinZ * cosY);
    matrix->row[1].y = cosZ * cosX - sinZ * sinY * sinX;
    matrix->row[1].z = sinZ * sinY * cosX + cosZ * sinX;
    matrix->row[2].x = sinY;
    matrix->row[2].y = -(cosY * sinX);
    matrix->row[2].z = cosY * cosX;
}

// ── Life cycle ──────────────────────────────────────────────────────────────

/** fragInst::Construct @ 0x8211D220 (was ke_D220) | size: 0x148 */
fragInstLayout* fragInstLayout::Construct() {
    phInst_Construct(this);
    m_flags = 0;
    m_pVtable = kVtableFragInst;
    m_pCacheEntry = 0;
    m_links.m_pPrevious = 0;
    m_links.m_pNext = 0;
    m_viewCentre.x = 0.0f;
    m_viewCentre.y = 0.0f;
    m_viewCentre.z = 0.0f;
    m_viewRadius = 0.0f;
    m_cacheKey = 0;

    const phMat44& identity = *reinterpret_cast<const phMat44*>(g_identityMatrix);
    m_startPosition = identity.row[3];
    m_unkC0 = Callbacks()->m_onConstruct.Call(AddressOf(this));
    m_matrix = identity;
    m_viewRadius = 0.0f;
    m_viewCentre = identity.row[3];
    m_pTypeStub = 0;
    m_pType = 0;
    alignas(16) float eulers[4];
    Matrix_GetEulersZYX(g_identityMatrix, eulers);
    m_packedEulers = fragPackEulers(eulers);
    return this;
}

/** fragInst::ScalarDestructor @ 0x8211D368 (was fragInst_vfn_0) | size: 0x50 | slot 0 */
fragInstLayout* fragInstLayout::ScalarDestructor(uint32_t flags) {
    reinterpret_cast<pongCreatureInst*>(this)->Detach();
    if ((flags & 1) != 0) {
        rage_free(this);
    }
    return this;
}

/**
 * fragInst::Add @ 0x8211D0E0 (was pongCreatureInst_vfn_41) | size: 0x13C | slot 41
 *
 * False if the instance has a node in the map of the cache and `checkMap` is set.
 */
bool fragInstLayout::Add(bool checkMap) {
    if (checkMap && m_cacheKey != 0) {
        const uint32_t key[2] = {m_cacheKey, 0};
        if (phGuestPtr<const fragCacheMap>(Cache()->m_pMap)->Find(key) != nullptr) {
            return false;
        }
    }
    m_flags |= kIsAdded;
    Callbacks()->m_onAdd.Call(m_unkC0);
    if (GetType(this) != nullptr) {
        phGuestVCall<kAddToLevel>(this);
    }
    if (m_pTypeStub != 0) {
        phGuestPtr<fragTypeStubLayout>(m_pTypeStub)->m_instances.InsertAfterLast(this);
    }
    return true;
}

/** fragInst::AddToLevel @ 0x82121138 (was pongCreatureInst_vfn_48) | size: 0x174 | slot 48 */
void fragInstLayout::AddToLevel() {
    const fragTypeLayout* type = GetType(this);
    m_viewRadius = type->m_centre.w;
    if (type->m_minMoveForce == 0.0f) {
        m_flags |= kMovesFreely;
    }
    if (m_pCacheEntry == 0) {
        phInst_SetArchetype(this, phGuestPtr(type->m_pArchetype));
    }
    if (m_pCacheEntry != 0) {
        fragCacheEntry* entry = phGuestPtr<fragCacheEntry>(m_pCacheEntry);
        entry->Create(entry->m_group, phGuestPtr<const fragSkeletonLayout>(entry->m_pPose), nullptr);
    }
    phGuestVCall<kLevelAddInstance>(static_cast<phSimulator*>(g_phSimulatorPtr)->Level(), AddressOf(this));
    phGuestVCall<kPoseWasChanged>(this);
    if (m_pCacheEntry == 0 && phGuestVCall<kNeedsCacheEntry, bool>(this)) {
        phGuestVCall<kPutIntoCache>(this);
    }
}

/**
 * fragInst::Remove @ 0x8211ECC0 (was pongCreatureInst_vfn_42) | size: 0x300 | slot 42
 *
 * Out of the cache, the level and the list of its type's holder.
 */
void fragInstLayout::Remove() {
    if (m_pCacheEntry != 0) {
        fragCacheEntry* entry = phGuestPtr<fragCacheEntry>(m_pCacheEntry);
        fragCache* cache = Cache();
        entry->Release();
        cache->m_entries.Remove(entry);
        cache->m_entries.InsertAfterLast(entry);
        cache->m_usedCount--;
    }
    if (GetType(this) != nullptr) {
        alignas(16) phVec4 eulers = UnpackEulers(m_packedEulers);
        alignas(16) phMat44 start;
        Matrix_FromEulersZYX(&start, &eulers);
        start.row[3] = m_startPosition;
        m_viewCentre = phTransformPoint(start, GetType(this)->m_centre);
    }
    Callbacks()->m_onRemove.Call(m_unkC0);
    if (m_levelIndex != kNotInLevel) {
        static_cast<phSimulator*>(g_phSimulatorPtr)->RemoveInstance(m_levelIndex);
    }
    if (m_pArchetype != 0) {
        phArchetype_Release(phGuestPtr<phArchetypeRef>(m_pArchetype), true);
    }
    m_pArchetype = 0;

    if (m_pTypeStub != 0) {
        fragList<fragInstLayout>& list = phGuestPtr<fragTypeStubLayout>(m_pTypeStub)->m_instances;
        if (m_links.m_pPrevious != 0 || m_links.m_pNext != 0 || list.m_pLast == AddressOf(this)) {
            list.Remove(this);
        }
    }
    m_flags &= ~kIsAdded;
}

/** fragInst::Reset @ 0x8211F060 (was pongCreatureInst_F060_g) | size: 0x240 — back to the start, in one piece */
void fragInstLayout::Reset() {
    if (m_pCacheEntry != 0) {
        phGuestPtr<fragCacheEntry>(m_pCacheEntry)->Release();
        return;
    }
    alignas(16) phVec4 eulers = UnpackEulers(m_packedEulers);
    alignas(16) phMat44 start;
    Matrix_FromEulersZYX(&start, &eulers);
    start.row[3] = m_startPosition;

    if (m_levelIndex == kNotInLevel && GetType(this) != nullptr) {
        phGuestVCall<kAddToLevel>(this);
    }
    if (m_levelIndex != kNotInLevel && Level()->State(m_levelIndex) == PH_LEVEL_ACTIVE) {
        static_cast<phSimulator*>(g_phSimulatorPtr)->Deactivate(m_levelIndex);
    }
    m_matrix = start;
    if (m_levelIndex != kNotInLevel) {
        phGuestVCall<kLevelUpdateInstance>(Level(), static_cast<uint32_t>(m_levelIndex));
        phGuestVCall<kPoseWasChanged>(this);
    }
}

/** fragInst::AfterReset @ 0x82121488 (was ref_fi_1488) | size: 0x58 | slot 52 */
void fragInstLayout::AfterReset() {
    const fragTypeLayout* type = GetType(this);
    if (type != nullptr && type->m_minMoveForce != 0.0f) {
        m_flags &= ~kMovesFreely;
    }
}

// ── Motion ──────────────────────────────────────────────────────────────────

/** fragInst::Activate @ 0x82121088 (was fragInst_vfn_40) | size: 0x20 | slot 40 */
void fragInstLayout::Activate(void* simulator) {
    phSimulator_ActivateInst(simulator, m_levelIndex, 0, 0, 0, 0);
}

/** fragInst::CanBreak @ 0x8211EC48 (was fragInst_vfn_8) | size: 0x74 | slot 8 */
bool fragInstLayout::CanBreak() const {
    if ((m_flags & kMovesFreely) == 0) {
        return true;  // a hit can make it move
    }
    if (m_pCacheEntry == 0) {
        return false;
    }
    return phGuestPtr<const fragCacheEntry>(m_pCacheEntry)->HasTwoChildren(GetType(this));
}

/** fragInst::ApplyForce @ 0x821210A8 (was pongCreatureInst_vfn_11) | size: 0x8C | slot 11 */
void fragInstLayout::ApplyForce(const phVec4* force, const phVec4* position, int32_t part) {
    phGuestVCall<kForceWasApplied>(this, AddressOf(force), AddressOf(position), part);
    if (m_pCacheEntry != 0) {
        void* rope = phGuestPtr(phGuestPtr<fragCacheEntry>(m_pCacheEntry)->m_state.m_pRope);
        rope = rage_DynamicCast(rope, 0, lbl_825D4520, lbl_825D4544, 0);
        if (rope != nullptr) {
            static_cast<phRopeLayout*>(rope)->AddForce(force, position, part);
        }
    }
}

/** fragInst::HasMoved @ 0x82121530 (was pongCreatureInst_vfn_46) | size: 0x12C | slot 46 */
void fragInstLayout::HasMoved() {
    if (m_pCacheEntry == 0 || GetType(this) == nullptr) {
        return;
    }
    const phBoundLayout* bound =
        phGuestPtr<const phBoundLayout>(FieldAt<uint32_t>(phGuestPtr(m_pArchetype), 0xC));
    m_viewRadius = bound->m_radiusAboutCentroid;
    m_viewCentre = phTransformPoint(m_matrix, bound->m_centroidOffset);
    Callbacks()->m_onMove.Call(m_unkC0);
    phGuestVCall<kPlaceParts>(this);
}

/** The bone in the world, from its parent. */
static void CalcBoneMatrix(fragSkeletonLayout* skeleton, int bone, phMat44& parent) {
    Matrix_Multiply(&skeleton->Bones()[bone].row[0].x, &skeleton->LocalMatrix(bone)->row[0].x, &parent.row[0].x);
}

/** Places the skeleton by the links of the body: the reverse of PlaceParts, for all bones. */
static void PlaceSkeleton(fragInstLayout* inst, const fragTypeLayout* type, fragState& state,
                          fragSkeletonLayout* skeleton) {
    phMat44* matrices = phGuestPtr<phMat44>(state.m_pMatrices);
    const phArticulatedBody* body = phGuestPtr<const phArticulatedBody>(state.m_pBody);
    phMat44* bones = skeleton->Bones();
    const int32_t* parents = skeleton->Parents();
    const int childCount = type->m_childCount;

    int bone = static_cast<int16_t>(GetChild(type, 0)->m_boneIndex);
    for (int i = 0; i < childCount; i++, bone++) {
        const fragTypeChildLayout* child = GetChild(type, i);
        const int childBone = static_cast<int16_t>(child->m_boneIndex);
        if (bone > childBone) {
            bone--;  // another child on the same bone
        }
        for (; bone < childBone; bone++) {
            CalcBoneMatrix(skeleton, bone, bones[parents[bone]]);
        }
        if (state.IsMissing(i)) {
            continue;
        }
        if (state.m_pRope == 0) {
            phGuestPtr<phMat44>(state.m_pLastMatrices)[i] = matrices[i];
        }
        const phArticulatedCollider* collider = phGuestPtr<const phArticulatedCollider>(state.m_pCollider);
        const int linkIndex = collider->LinkOfComponent(i);
        if (linkIndex < 0) {
            continue;
        }

        const phMat44& linkMatrix = body->Link(linkIndex)->m_matrix;
        alignas(16) phMat44 link;
        phTransposeRotation(&link, linkMatrix);
        link.row[3] = linkMatrix.row[3] + collider->m_matrix.row[3];
        phMatrix34TransposeMultiply(&link.row[0].x, &inst->m_matrix.row[0].x);
        alignas(16) phMat44 childInLink = child->m_unkMatrix;
        Matrix_InvertOrthonormalInPlace(&childInLink.row[0].x);
        phMatrix34TransposeMultiply(&childInLink.row[0].x, &child->m_matrix.row[0].x);
        Matrix_Multiply(&matrices[i].row[0].x, &childInLink.row[0].x, &link.row[0].x);
        if (linkIndex == 0) {
            matrices[i].row[3] = matrices[i].row[3] - (type->m_rootCGOffset - type->m_unk030);
        }

        alignas(16) phMat44 matrix;
        Matrix_InvertOrthonormal(&matrix.row[0].x,
                                 &phGuestPtr<const fragDrawableLayout>(child->m_pDrawable)->m_boundMatrix.row[0].x);
        Matrix_PostMultiply(&matrix, &matrices[i]);
        Matrix_PostMultiply(&matrix, &inst->m_matrix);
        if (!ManagerUnkFlag() || !reinterpret_cast<const fragType*>(type)->HasFlagBit2()) {
            bones[bone] = matrix;
            continue;
        }

        // Through the local matrix, so that the extra rotations of the bone stay.
        alignas(16) phMat44 parent;
        if (bone == 0) {
            parent = inst->m_matrix;
            phMatrix34TransposeMultiply(&matrix.row[0].x, &inst->m_matrix.row[0].x);
        } else {
            alignas(16) phMat44 inverse;
            parent = bones[parents[bone]];
            AnimSkeleton_GetBoneMatrixByIndex(reinterpret_cast<const AnimSkeleton*>(skeleton), parents[bone], &inverse.row[0].x);
            Matrix_InvertOrthonormalInPlace(&inverse.row[0].x);
            Matrix_PostMultiply(&matrix, &inverse);
        }
        if (skeleton->HasExtraRotations()) {
            AnimSkeleton_SetJointMatrix(reinterpret_cast<AnimSkeleton*>(skeleton),
                                        reinterpret_cast<const AnimBone*>(skeleton->BoneData() + bone),
                                        &matrix.row[0].x);
        } else {
            *skeleton->LocalMatrix(bone) = matrix;
        }
        CalcBoneMatrix(skeleton, bone, parent);
    }

    for (; bone < skeleton->BoneCount(); bone++) {
        CalcBoneMatrix(skeleton, bone, bones[parents[bone]]);
    }
    if (GetChild(type, 0)->m_boneIndex != 0) {
        // The first bone has no child: place it by the second one.
        Matrix_InvertOrthonormal(&bones[0].row[0].x, &skeleton->LocalMatrix(1)->row[0].x);
        Matrix_PostMultiply(&bones[0], &bones[1]);
    }
}

/** fragInst::PoseWasChanged @ 0x8211F2A0 (was pongCreatureInst_vfn_28) | size: 0x75C | slot 28 */
void fragInstLayout::PoseWasChanged() {
    if (m_pArchetype != 0) {
        const phBoundLayout* bound = phGuestPtr<const phBoundLayout>(FieldAt<uint32_t>(phGuestPtr(m_pArchetype), 0xC));
        if (bound != nullptr) {
            m_viewRadius = bound->m_radiusAboutCentroid;
            m_viewCentre = phTransformPoint(m_matrix, bound->m_centroidOffset);
        }
    }
    Callbacks()->m_onMove.Call(m_unkC0);
    if (m_levelIndex == kNotInLevel) {
        return;
    }

    fragCacheEntry* entry = phGuestPtr<fragCacheEntry>(m_pCacheEntry);
    fragSkeletonLayout* skeleton = phGuestPtr<fragSkeletonLayout>(phGuestVCall<kGetSkeleton, uint32_t>(this));
    if (entry != nullptr && entry->m_state.m_pBody != 0) {
        PlaceSkeleton(this, GetType(this), entry->m_state, skeleton);

        phBoundCompositeLayout* bound =
            phGuestPtr<phBoundCompositeLayout>(FieldAt<uint32_t>(phGuestPtr(m_pArchetype), 0xC));
        const float oldRadius = bound->m_radiusAboutCentroid;
        phBoundComposite_CalculateExtents(bound);
        bound->m_radiusAboutCentroid =
            phBoundComposite_CalcRadius(bound, phGuestPtr<const phMat44>(bound->m_pChildMatrices), &bound->m_centroidOffset);
        phBoundComposite_MakeSymmetric(bound);
        if (oldRadius != bound->m_radiusAboutCentroid) {
            Level()->UpdateRadius(m_levelIndex, oldRadius);
        }
    } else if (skeleton != nullptr) {
        skeleton->m_pRootTransform = AddressOf(&m_matrix);
        AnimSkeleton_CalcBoneMatrices(skeleton);
    }
}

/**
 * fragInst::SetLinksFromPose @ 0x8211FCD0 (was LocomotionStateAnim_FCD0_g) | size: 0x450
 *
 * Gives the links of the body the place of their first child, and the velocity
 * at which it went there from its last place.
 */
void fragInstLayout::SetLinksFromPose() {
    if (m_pCacheEntry == 0) {
        return;
    }
    const float framesPerSecond = g_frameTimer[3];
    fragState& state = phGuestPtr<fragCacheEntry>(m_pCacheEntry)->m_state;
    bool isDone[32] = {};
    const fragTypeLayout* type = GetType(this);
    alignas(16) phVec4 velocity, angVelocity;
    phGuestVCall<kGetVelocity>(this, AddressOf(&velocity));
    phGuestVCall<kGetAngVelocity>(this, AddressOf(&angVelocity));
    const phBoundCompositeLayout* bound =
        phGuestPtr<const phBoundCompositeLayout>(FieldAt<uint32_t>(phGuestPtr(m_pArchetype), 0xC));

    for (int i = 0; i < type->m_childCount; i++) {
        const int index = phGuestPtr<const phArticulatedCollider>(state.m_pCollider)->LinkOfComponent(i);
        if (isDone[index]) {
            continue;
        }
        isDone[index] = true;
        phMat44& matrix = phGuestPtr<phMat44>(state.m_pMatrices)[i];
        const phMat44& lastMatrix = phGuestPtr<const phMat44>(state.m_pLastMatrices)[i];

        const fragTypeChildLayout* child = GetChild(type, i);
        alignas(16) phMat44 linkInChild = child->m_matrix;
        alignas(16) phMat44 world;
        Matrix_PostMultiply(&linkInChild, const_cast<phMat44*>(&child->m_unkMatrix));
        Matrix_Multiply(&world.row[0].x, &linkInChild.row[0].x, &matrix.row[0].x);
        Matrix_PostMultiply(&world, &m_matrix);
        if (index == 0) {
            world.row[3] = world.row[3] + phToWorld(world, type->m_rootCGOffset - type->m_unk030);
        }
        const phArticulatedCollider* collider = phGuestPtr<const phArticulatedCollider>(state.m_pCollider);
        phArticulatedLink* link = phGuestPtr<phArticulatedBody>(state.m_pBody)->Link(index);
        world.row[3] = world.row[3] - collider->m_matrix.row[3];
        link->m_matrix.row[3] = world.row[3];
        phTransposeRotation(&link->m_matrix, world);

        const uint32_t childBound = phGuestPtr<const uint32_t>(bound->m_pChildren)[i];
        if (childBound == 0) {
            continue;
        }
        phMat44 change;
        for (int row = 0; row < 4; row++) {
            change.row[row] = matrix.row[row] - lastMatrix.row[row];
        }
        const phVec4 step = phTransformPoint(change, phGuestPtr<const phBoundLayout>(childBound)->m_cgOffset);
        alignas(16) phMat44 turn;
        alignas(16) float quat[4];
        alignas(16) phVec4 axis;
        float angle;
        phMatrix34_MultiplyTranspose(&turn.row[0].x, &matrix.row[0].x, &lastMatrix.row[0].x);
        Quat_FromMatrix(quat, &turn.row[0].x);
        Quat_ToAxisAngle(quat, &axis.x, &angle);
        link->m_velocity = step * framesPerSecond + velocity;
        link->m_angVelocity = axis * angle * framesPerSecond + angVelocity;
        link->UpdateMotion();
    }
}

/** fragInst::PlaceParts @ 0x8211FAC8 (was pongCreatureInst_vfn_47) | size: 0x208 | slot 47 */
void fragInstLayout::PlaceParts() {
    if (m_pCacheEntry == 0) {
        return;
    }
    fragState& state = phGuestPtr<fragCacheEntry>(m_pCacheEntry)->m_state;
    const fragTypeLayout* type = GetType(this);
    const int childCount = type->m_childCount;
    for (int i = 0; i < childCount; i++) {
        if (state.IsMissing(i)) {
            continue;
        }
        const fragTypeChildLayout* child = GetChild(type, i);
        const int bone = static_cast<int16_t>(child->m_boneIndex);
        phGuestPtr<phMat44>(state.m_pLastMatrices)[i] = phGuestPtr<phMat44>(state.m_pMatrices)[i];

        fragSkeletonLayout* skeleton = phGuestPtr<fragSkeletonLayout>(state.m_pSkeleton);
        alignas(16) phMat44 boneMatrix;
        if (ManagerUnkFlag() && reinterpret_cast<const fragType*>(type)->HasFlagBit2()) {
            AnimSkeleton_GetBoneMatrixByIndex(reinterpret_cast<const AnimSkeleton*>(skeleton), bone, &boneMatrix.row[0].x);
        } else {
            boneMatrix = phGuestPtr<const phMat44>(skeleton->m_pBoneMatrices)[bone];
        }
        alignas(16) phMat44 boundMatrix = phGuestPtr<const fragDrawableLayout>(child->m_pDrawable)->m_boundMatrix;
        phMat44* matrix = phGuestPtr<phMat44>(state.m_pMatrices) + i;
        Matrix_Multiply(&matrix->row[0].x, &boundMatrix.row[0].x, &boneMatrix.row[0].x);
        phMatrix34TransposeMultiply(&matrix->row[0].x, &m_matrix.row[0].x);
    }
}

// ── Cache ───────────────────────────────────────────────────────────────────

/** fragInst::PutIntoCache @ 0x8211EFC0 (was pongCreatureInst_vfn_43) | size: 0xA0 | slot 43 */
fragCacheEntry* fragInstLayout::PutIntoCache() {
    fragCacheEntry* entry = Cache()->Acquire();
    if (entry == nullptr) {
        phGuestVCall<kNoCacheEntryWasFree>(this);
        return nullptr;
    }
    const uint32_t pose = phGuestVCall<kGetSkeleton, uint32_t>(this);
    entry->SetUser(m_pTypeStub, m_pType, &m_matrix, this, fragCacheEntry::kWholeObject,
                   phGuestPtr<const fragSkeletonLayout>(pose), nullptr);
    return entry;
}

/** fragInst::NeedsCacheEntry @ 0x821212B0 (was fragInst_vfn_44) | size: 0x78 | slot 44 — for a rope or lasting events */
bool fragInstLayout::NeedsCacheEntry() const {
    const fragTypeLayout* type = GetType(this);
    if (type->m_becomeRope != 0) {
        return true;
    }
    for (int i = 0; i < type->m_childCount; i++) {
        const uint32_t events = GetChild(type, i)->m_pContinuousEvents;
        if (events != 0 && phGuestPtr<const evtSetLayout>(events)->m_count != 0) {
            return true;
        }
    }
    return false;
}

/** fragInst::GetSkeleton @ 0x821214E0 (was pongCreatureInst_vfn_53) | size: 0x50 | slot 53 */
fragSkeletonLayout* fragInstLayout::GetSkeleton() const {
    if (m_pCacheEntry == 0 || GetType(this) == nullptr) {
        return nullptr;
    }
    return phGuestPtr<fragSkeletonLayout>(phGuestPtr<const fragCacheEntry>(m_pCacheEntry)->m_state.m_pSkeleton);
}

/** fragInst::NoCacheEntryWasFree @ 0x8211FA00 (was ref_fi_FA00) | size: 0xC8 | slot 57 */
void fragInstLayout::NoCacheEntryWasFree() const {
    int maxWarnings = 256;
    PARAM_fragcachewarn.Get(maxWarnings);
    if (g_fragCacheWarningCount >= maxWarnings) {
        return;
    }
    g_fragCacheWarningCount++;
    const char* path = phGuestPtr<const char>(GetType(this)->m_pName);
    const char* slash = strrchr(path, '/');
    const phVec4& position = m_matrix.row[3];
    nop_8240E6D0("Fragment cache entry could not be allocated for instance of type '%s' at <%f %f %f>",
                 slash != nullptr ? slash + 1 : path, position.x, position.y, position.z);
}

}  // namespace rage
