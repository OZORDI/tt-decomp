/**
 * frag_cache_setup.cpp — how an entry of rage::fragCache gets its parts.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "frag_cache_internal.hpp"

#include "ph_articulated_collider.hpp"
#include "ph_heap.hpp"
#include "ph_level.hpp"
#include "ph_rope.hpp"
#include "ph_world.hpp"
#include "game/network/pong_network_helpers.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/event/evt_player.hpp"

#include <string.h>

extern void*   g_phSimulatorPtr;   // @ 0x825F5BD0
extern void*   lbl_826065E4;       // @ 0x826065E4  the physics level
extern "C" uint32_t g_savedHeaps[8];   // @ 0x825EBCC0  heaps of the thread that others replace for a while
extern "C" int32_t  g_savedHeapCount;  // @ 0x825EBCE0
extern uint8_t lbl_825D4740[];  // @ 0x825D4740  type descriptor of rage::phCollider
extern uint8_t lbl_825D4760[];  // @ 0x825D4760  rage::phArticulatedCollider

extern "C" uint32_t g_continuousEventParameters[5];  // @ 0x82619B80  rage::evtParameterListLayout
extern "C" int32_t  g_matrixEventParameter;          // @ 0x825F33C8  number of the matrix among all parameters

extern "C" void nop_8240E6D0(const char* format, ...);                  // @ 0x8240E6D0  prints in debug builds
void* rlEvent_Init(void* object, int offset, void* fromType, void* toType,
                   int isReference);                          // @ 0x82430978  __RTDynamicCast
void  phInst_SetArchetype(void* instance, void* archetype);   // @ 0x822C9030
void  phBoundComposite_Allocate(void* self, uint16_t count, phMat44* matrices);  // @ 0x8228DF50
struct AnimSkeleton;
struct AnimSkeletonData;
void  AnimSkeleton_CalcBoneMatrices(void* skeleton);          // @ 0x8214C8F8
void  AnimSkeleton_CalcLocalMatrices(void* skeleton);         // @ 0x8214CAA0
void  AnimSkeleton_Construct(AnimSkeleton* skeleton, int boneCount, int unused);  // @ 0x8214C320
void  AnimSkeleton_Init(AnimSkeleton* skeleton, AnimSkeletonData* data, const float* rootTransform,
                        int unused);                          // @ 0x8214C6D0

namespace rage {

namespace {

const uint16_t kNotInLevel = 0xFFFF;
const uint8_t  kCapsule = 1;  // phBoundLayout::m_type
const uint32_t kHolderOfMatrixVtable = 0x82033290;  // rage::atAny::Holder<const Matrix34*>

// Virtual functions
const int kBoundClone = 35;         // of phBound
const int kInstPoseWasSet = 47;     // of fragInst @ 0x8211FAC8
const int kInstGetSkeleton = 53;    // of fragInst @ 0x821214E0

// In the manager of breakable objects
const uint32_t kManagerUnkFlag = 0x309;     // unknown; if set, a skeleton starts without rotations

/** Copies the axes only; w keeps what it has. */
void SetIdentityAxes(phMat44* matrix) {
    for (int i = 0; i < 3; i++) {
        phVec4& row = matrix->row[i];
        row.x = i == 0 ? 1.0f : 0.0f;
        row.y = i == 1 ? 1.0f : 0.0f;
        row.z = i == 2 ? 1.0f : 0.0f;
    }
}

BitSetLayout* CreateBitSet() {
    BitSetLayout* set = phGuestPtr<BitSetLayout>(phHeap_Allocate(sizeof(BitSetLayout)));
    if (set != nullptr) {
        set->m_pWords = 0;
        set->m_wordCount = 0;
    }
    return set;
}

/** Puts a copy of a child's bound in its place. Returns the copy. */
uint32_t CloneChild(phBoundCompositeLayout* composite, int index) {
    void* child = phGuestPtr(phGuestPtr<const uint32_t>(composite->m_pChildren)[index]);
    const uint32_t clone = phGuestVCall<kBoundClone, uint32_t>(child);
    if (clone != 0) {
        AddBoundReference(clone);
    }
    uint32_t* slot = phGuestPtr<uint32_t>(composite->m_pChildren) + index;
    if (*slot != 0) {
        phBound_Release(phGuestPtr(*slot), 1);
    }
    phGuestPtr<uint32_t>(composite->m_pChildren)[index] = clone;
    return clone;
}

}  // namespace

// ── Parts ───────────────────────────────────────────────────────────────────

/** fragCacheEntry::CreateDamage @ 0x82127D50 (was cmOperatorCtor_7D50_w) | size: 0x1E8 */
void fragCacheEntry::CreateDamage(const fragState* from) {
    const fragTypeLayout* type = GetType(Inst());
    const int healthCount = type->m_damageRegions + type->m_childCount - 1;
    m_state.m_pDamageHealth = phHeap_Allocate(phHeap_ArraySize(healthCount, sizeof(float)));
    m_state.m_pMissingGroups = AddressOf(CreateBitSet());
    m_state.m_pMissingChildren = AddressOf(CreateBitSet());

    if (from != nullptr) {
        BitSet_Assign(phGuestPtr<BitSetLayout>(m_state.m_pMissingGroups),
                      phGuestPtr<const BitSetLayout>(from->m_pMissingGroups));
        BitSet_Assign(phGuestPtr<BitSetLayout>(m_state.m_pMissingChildren),
                      phGuestPtr<const BitSetLayout>(from->m_pMissingChildren));
        memcpy(phGuestPtr(m_state.m_pDamageHealth), phGuestPtr(from->m_pDamageHealth), healthCount * sizeof(float));
        return;
    }
    phGuestPtr<pongnet_misc::TimedBitSet>(m_state.m_pMissingGroups)->Resize(type->m_groupCount);
    phGuestPtr<pongnet_misc::TimedBitSet>(m_state.m_pMissingChildren)->Resize(type->m_childCount);
    for (int i = 0; i < healthCount; i++) {
        phGuestPtr<float>(m_state.m_pDamageHealth)[i] = 1.0f;
    }
}

/** fragCacheEntry::CreateBound @ 0x82127F38 (was ph_7F38) | size: 0x2C8 */
void fragCacheEntry::CreateBound(const fragState* from) {
    const fragTypeLayout* type = GetType(Inst());
    const uint32_t matricesSize = type->m_childCount * sizeof(phMat44);
    m_state.m_pMatrices = phHeap_Allocate(matricesSize);
    m_state.m_pLastMatrices = phHeap_Allocate(matricesSize);
    if (type->m_artAssetId != fragTypeLayout::kNoArtAsset) {
        m_state.m_pUnkMatrices[0] = AddressOf(rage_Alloc(matricesSize));
        m_state.m_pUnkMatrices[1] = AddressOf(rage_Alloc(matricesSize));
    }

    phMat44* matrices = phGuestPtr<phMat44>(m_state.m_pMatrices);
    if (from != nullptr) {
        memcpy(matrices, phGuestPtr(from->m_pMatrices), matricesSize);
        memcpy(phGuestPtr(m_state.m_pLastMatrices), phGuestPtr(from->m_pLastMatrices), matricesSize);
    } else {
        if (type->m_pChildMatrices != 0) {
            memcpy(matrices, phGuestPtr(type->m_pChildMatrices), matricesSize);
        } else {
            for (int i = 0; i < type->m_childCount; i++) {
                SetIdentityAxes(&matrices[i]);
                matrices[i].row[3] = phVec4{0.0f, 0.0f, 0.0f, 0.0f};
            }
        }
        memcpy(phGuestPtr(m_state.m_pLastMatrices), matrices, matricesSize);
    }

    const phBoundCompositeLayout* source = phGuestPtr<const phBoundCompositeLayout>(type->m_pBound);
    void* memory = phGuestPtr(phHeap_Allocate(sizeof(phBoundCompositeLayout)));
    if (memory != nullptr) {
        phBoundComposite_Constructor(memory);
    }
    m_pBound = AddressOf(memory);
    AddBoundReference(m_pBound);
    phBoundCompositeLayout* bound = phGuestPtr<phBoundCompositeLayout>(m_pBound);
    phBoundComposite_Allocate(bound, source->m_maxChildren, phGuestPtr<phMat44>(source->m_pOwnMatrices));
    bound->m_pChildMatrices = m_state.m_pMatrices;
    bound->m_pLastChildMatrices = m_state.m_pLastMatrices;

    for (int i = 0; i < source->m_childCount; i++) {
        const uint32_t child = phGuestPtr<const uint32_t>(source->m_pChildren)[i];
        if (child != 0) {
            AddBoundReference(child);
        }
        const uint32_t old = phGuestPtr<const uint32_t>(bound->m_pChildren)[i];
        if (old != 0) {
            phBound_Release(phGuestPtr(old), 1);
        }
        phGuestPtr<uint32_t>(bound->m_pChildren)[i] = child;
    }
}

/** fragCacheEntry::SetPose @ 0x82128200 (was LocomotionStateAnim_8200_g) | size: 0x150 */
void fragCacheEntry::SetPose(const fragState* from, const fragSkeletonLayout* pose) {
    fragSkeletonLayout* skeleton = phGuestPtr<fragSkeletonLayout>(m_state.m_pSkeleton);
    if (skeleton == nullptr) {
        return;
    }
    const uint32_t matricesSize = skeleton->BoneCount() * sizeof(phMat44);
    if (from != nullptr) {
        const fragSkeletonLayout* source = phGuestPtr<const fragSkeletonLayout>(from->m_pSkeleton);
        memcpy(phGuestPtr(skeleton->m_pBoneMatrices), phGuestPtr(source->m_pBoneMatrices), matricesSize);
        AnimSkeleton_CalcLocalMatrices(skeleton);
    } else if (pose != nullptr) {
        memcpy(phGuestPtr(skeleton->m_pBoneMatrices), phGuestPtr(pose->m_pBoneMatrices), matricesSize);
        phGuestVCall<kInstPoseWasSet>(phGuestPtr(m_pInst));
    } else {
        if (g_creatureManager != nullptr && FieldAt<uint8_t>(g_creatureManager, kManagerUnkFlag) != 0) {
            for (int i = 0; i < skeleton->BoneCount(); i++) {
                SetIdentityAxes(phGuestPtr<phMat44>(skeleton->m_pLocalBones + i * fragSkeletonLayout::kLocalBoneSize));
            }
        }
        skeleton->m_pRootTransform = AddressOf(&Inst()->m_matrix);
        AnimSkeleton_CalcBoneMatrices(skeleton);
    }
}

/** fragCacheEntry::InitArchetype @ 0x82128350 (was ph_8350) | size: 0x390 */
void fragCacheEntry::InitArchetype(uint16_t group) {
    fragInstLayout* inst = Inst();
    const fragTypeLayout* type = GetType(inst);
    float oldRadius = 0.0f;
    if (inst->m_levelIndex != kNotInLevel) {
        oldRadius = phGuestPtr<const phBoundLayout>(phGuestPtr<const phArchetype>(inst->m_pArchetype)->m_pBound)
                        ->m_radiusAboutCentroid;
    }

    phInst_SetArchetype(inst, &m_archetype);
    m_archetype.SetBound(phGuestPtr(m_pBound));
    const phArchetype* typeArchetype = phGuestPtr<const phArchetype>(type->m_pArchetype);
    m_archetype.m_typeFlags = typeArchetype->m_typeFlags;
    m_archetype.m_includeFlags = typeArchetype->m_includeFlags;
    fragType_CopyDamping(type, &m_archetype);

    m_state.m_pBody = 0;
    m_state.m_pCollider = 0;
    for (uint32_t& constraint : m_state.m_pConstraints) {
        constraint = 0;
    }
    m_state.m_pRope = 0;
    m_state.m_pEventPlayers = phHeap_Allocate(type->m_childCount * sizeof(uint32_t));
    memset(phGuestPtr(m_state.m_pEventPlayers), 0, type->m_childCount * sizeof(uint32_t));

    float mass = 0.0f;
    if (group != kWholeObject) {
        for (uint16_t other = 0; other < type->m_rootGroupCount; other++) {
            if (other != group) {
                uint32_t childBits[4] = {};
                uint32_t groupBits[4] = {};
                fragType_CollectGroup(this, type, other, childBits, groupBits, group);
                mass = RemoveParts(childBits, groupBits);
            }
        }
    }
    if (group == kWholeObject || mass == 0.0f) {
        mass = fragState::GetMass(this, type, &m_state);
    }

    if ((type->m_flags & fragTypeLayout::kCloneBoundPartsInCache) != 0) {
        phBoundCompositeLayout* bound = phGuestPtr<phBoundCompositeLayout>(m_pBound);
        for (int i = 0; i < bound->m_childCount; i++) {
            if (phGuestPtr<const uint32_t>(bound->m_pChildren)[i] != 0) {
                CloneChild(bound, i);
                // The composite has the only reference.
                phBound_Release(phGuestPtr(phGuestPtr<const uint32_t>(bound->m_pChildren)[i]), 1);
            }
        }
    }
    SetMass(mass);

    inst = Inst();
    if (inst->m_levelIndex != kNotInLevel &&
        phGuestPtr<const phBoundLayout>(m_pBound)->m_radiusAboutCentroid != oldRadius) {
        static_cast<phLevelNew*>(lbl_826065E4)->UpdateRadius(inst->m_levelIndex, oldRadius);
    }
}

/** fragCacheEntry::CreateRope @ 0x821286E0 (was ph_ctor_86E0) | size: 0x2D8 */
void fragCacheEntry::CreateRope() {
    const fragTypeLayout* type = GetType(Inst());
    if (type->m_becomeRope == 0) {
        return;
    }
    phBoundCompositeLayout* bound = phGuestPtr<phBoundCompositeLayout>(m_pBound);
    for (int i = 0; i < type->m_childCount; i++) {
        if (!m_state.IsMissing(i) &&
            phGuestPtr<const phBoundLayout>(phGuestPtr<const uint32_t>(bound->m_pChildren)[i])->m_type != kCapsule) {
            nop_8240E6D0("Fragment type %s requests rope in its tuning, but has non-capsules bounds.",
                         phGuestPtr<const char>(type->m_pName));
            return;
        }
    }

    // The rope moves the capsules, so they must not be those of the type. The
    // original counts one more reference to each, which nothing gives back.
    for (int i = 0; i < type->m_childCount; i++) {
        if (!m_state.IsMissing(i)) {
            AddBoundReference(CloneChild(bound, i));
        }
    }

    void* memory = phGuestPtr(phHeap_Allocate(sizeof(phRopeLayout)));
    phRopeLayout* rope = memory != nullptr ? phRopeLayout::Construct(memory) : nullptr;
    m_state.m_pRope = AddressOf(rope);
    rope->Init(phGuestPtr(m_pInst), m_state.m_pMatrices, m_state.m_pLastMatrices, 0.4f);
}

// ── Events ──────────────────────────────────────────────────────────────────

/** phAny_SetMatrix @ 0x8212ABC8 (was xe_ABC8) | size: 0xC8 */
void phAny_SetMatrix(uint32_t* any, const uint32_t* matrix) {
    struct Holder {
        uint32_t m_pVtable;
        uint32_t m_pMatrix;
    };
    if (*any != 0) {
        phGuestPtr<Holder>(*any)->m_pMatrix = *matrix;  // taken to be a matrix before too
        return;
    }
    Holder* holder = phGuestPtr<Holder>(phHeap_Allocate(sizeof(Holder)));
    if (holder != nullptr) {
        holder->m_pMatrix = *matrix;
        holder->m_pVtable = kHolderOfMatrixVtable;
    }
    const uint32_t old = *any;
    *any = AddressOf(holder);
    if (old != 0) {
        phGuestVCall<0>(phGuestPtr(old), 1);
    }
}

/**
 * fragCacheEntry::CreateEventPlayers @ 0x8212A3B0 (was xe_A3B0) | size: 0x1A8
 *
 * One for each child with events that go on all the time. They happen at the
 * child's bone, or at the object if it has no skeleton.
 */
void fragCacheEntry::CreateEventPlayers() {
    const fragTypeLayout* type = GetType(Inst());
    for (int i = 0; i < type->m_childCount; i++) {
        if (m_state.IsMissing(i)) {
            continue;
        }
        const fragTypeChildLayout* child = GetChild(type, i);
        evtSetLayout* events = phGuestPtr<evtSetLayout>(child->m_pContinuousEvents);
        if (events == nullptr || events->m_count == 0) {
            continue;
        }
        evtPlayerLayout* player = static_cast<evtPlayerLayout*>(rage_Alloc(sizeof(evtPlayerLayout)));
        if (player != nullptr) {
            evtPlayer_Init(player);
        }
        phGuestPtr<uint32_t>(m_state.m_pEventPlayers)[i] = AddressOf(player);

        uint32_t matrix = AddressOf(&Inst()->m_matrix);
        const uint32_t skeleton = phGuestVCall<kInstGetSkeleton, uint32_t>(phGuestPtr(m_pInst));
        if (skeleton != 0) {
            const int16_t bone = static_cast<int16_t>(GetChild(type, i)->m_boneIndex);
            matrix = phGuestPtr<const fragSkeletonLayout>(skeleton)->m_pBoneMatrices + bone * sizeof(phMat44);
        }
        evtPlayer_CopyParameters(player, reinterpret_cast<const phAnyArrayLayout*>(g_continuousEventParameters));
        // The list says where each of all parameters is among its own.
        const evtParameterListLayout* list = phGuestPtr<const evtParameterListLayout>(player->m_pParameterSource);
        const int32_t index = phGuestPtr<const int32_t>(list->m_pItems2)[g_matrixEventParameter];
        phAny_SetMatrix(phGuestPtr<uint32_t>(player->m_parameters.m_pItems) + index, &matrix);
        evtPlayer_SetEventSet(player, events);
    }
}

/** fragCacheEntry::StartContinuousEvents @ 0x8212AAF0 (was atSingleton_AAF0_p46) | size: 0xD8 */
void fragCacheEntry::StartContinuousEvents() {
    const fragTypeLayout* type = GetType(Inst());
    for (int i = 0; i < type->m_childCount; i++) {
        if (m_state.IsMissing(i)) {
            continue;
        }
        const evtSetLayout* events = phGuestPtr<const evtSetLayout>(GetChild(type, i)->m_pContinuousEvents);
        if (events != nullptr && events->m_count != 0) {
            const uint32_t player = phGuestPtr<const uint32_t>(m_state.m_pEventPlayers)[i];
            evtPlayer_Play(phGuestPtr<evtPlayerLayout>(player), 0.0f, true);
        }
    }
}

// ── Collisions of the object with itself ────────────────────────────────────

/** Adds a pair of parts. Inlined in the original. */
static void SetPartsCanCollide(phArticulatedCollider* collider, int partA, int partB) {
    int count = 0;
    while (count < collider->m_selfCollisionA.m_count && collider->m_selfCollisionA[count] != -1) {
        const int a = collider->m_selfCollisionA[count];
        const int b = collider->m_selfCollisionB[count];
        if ((a == partA && b == partB) || (a == partB && b == partA)) {
            nop_8240E6D0("Redundant collision requested in phArticulatedCollider::SetPartsCanCollide");
            return;
        }
        count++;
    }
    // There is no test whether the arrays are full.
    collider->m_selfCollisionA[count] = partA;
    collider->m_selfCollisionB[count] = partB;
    collider->m_hasSelfCollision = 1;
}

/** fragCacheEntry::SetSelfCollision @ 0x8212A558 (was SinglesNetworkClient_A558_w) | size: 0x1A8 */
void fragCacheEntry::SetSelfCollision() {
    const fragTypeLayout* type = GetType(Inst());
    if (m_state.m_pBody == 0) {
        return;
    }
    phArticulatedCollider* collider = static_cast<phArticulatedCollider*>(
        rlEvent_Init(phGuestPtr(m_state.m_pCollider), 0, lbl_825D4740, lbl_825D4760, 0));
    const uint32_t* groups = phGuestPtr<const uint32_t>(type->m_pGroups);
    for (int i = 0; i < type->m_selfCollisionCount; i++) {
        const uint32_t groupA = groups[phGuestPtr<const uint8_t>(type->m_pSelfCollisionA)[i]];
        const uint32_t groupB = groups[phGuestPtr<const uint8_t>(type->m_pSelfCollisionB)[i]];
        if (groupA == groupB) {
            continue;
        }
        const fragTypeGroupLayout* a = phGuestPtr<const fragTypeGroupLayout>(groupA);
        const fragTypeGroupLayout* b = phGuestPtr<const fragTypeGroupLayout>(groupB);
        for (int childA = 0; childA < a->m_childCount; childA++) {
            // The original has the count of the first group here too.
            for (int childB = 0; childB < a->m_childCount; childB++) {
                SetPartsCanCollide(collider, a->m_firstChild + childA, b->m_firstChild + childB);
            }
        }
    }
}

// ── All of it ───────────────────────────────────────────────────────────────

/** fragPackEulers @ 0x8223F968 (was lvlLevelMgr_F968_p46) | size: 0xF0. For angles from -pi to pi. */
uint32_t fragPackEulers(const float* eulers) {
    const float kInvPi = 0.318309873f;
    const int kMax[3] = {0x7FF, 0x7FF, 0x3FF};
    const float kHalf[3] = {1024.0f, 1024.0f, 512.0f};
    uint32_t packed[3];
    for (int i = 0; i < 3; i++) {
        const int value = static_cast<int>(kHalf[i] - eulers[i] * kInvPi * kHalf[i]);
        packed[i] = value < 0 ? 0 : value > kMax[i] ? kMax[i] : value;
    }
    return packed[2] << 22 | packed[1] << 11 | packed[0];
}

/** fragCacheEntry::SetUser @ 0x8212A700 (was ph_A700) | size: 0x108 */
void fragCacheEntry::SetUser(uint32_t typeHolder, uint32_t type, const phMat44* matrix, fragInstLayout* inst,
                             uint16_t group, const fragSkeletonLayout* pose, const fragState* from) {
    m_flags |= kIsRequested;
    if (inst != nullptr) {
        m_pInst = AddressOf(inst);
    } else {
        m_pInst = AddressOf(&m_ownInst);
        m_ownInst.m_matrix = *matrix;
        m_ownInst.m_viewCentre = matrix->row[3];
        m_ownInst.m_pTypeHolder = typeHolder;
        m_ownInst.m_pType = type;
        float eulers[3];
        Matrix_GetEulersZYX(&matrix->row[0].x, eulers);
        m_ownInst.m_packedEulers = fragPackEulers(eulers);
    }
    Inst()->m_pCacheEntry = AddressOf(this);
    if (GetType(Inst()) != nullptr) {
        Create(group, pose, from);
    } else {
        m_group = group;
        m_pPose = AddressOf(pose);
    }
}

/** fragCacheEntry::Create @ 0x8212A808 (was ph_A808) | size: 0x2E8 */
void fragCacheEntry::Create(uint16_t group, const fragSkeletonLayout* pose, const fragState* from) {
    if ((m_flags & kIsRequested) == 0) {
        return;
    }
    m_state.m_pMatrices = 0;
    m_state.m_pLastMatrices = 0;
    m_state.m_pRope = 0;

    // All that follows takes its memory from the entry.
    phHeapSelection* heaps = phHeap_Selection();
    g_fragHeapEntry = AddressOf(this);
    g_savedHeaps[g_savedHeapCount++] = heaps->m_pCurrent;
    heaps->m_pCurrent = AddressOf(&g_fragHeapAllocator);

    m_state.m_pSkeleton = 0;
    const uint32_t drawable = GetType(Inst())->m_pCommonDrawable;
    const uint32_t bones = drawable != 0 ? phGuestPtr<const fragDrawableLayout>(drawable)->m_pSkeletonData : 0;
    if (bones != 0) {
        const int boneCount = FieldAt<uint16_t>(phGuestPtr(bones), 0xC);
        if (boneCount > 0) {
            AnimSkeleton* skeleton = static_cast<AnimSkeleton*>(rage_Alloc(fragSkeletonLayout::kSize));
            if (skeleton != nullptr) {
                AnimSkeleton_Construct(skeleton, boneCount, 1);
            }
            m_state.m_pSkeleton = AddressOf(skeleton);
            AnimSkeleton_Init(skeleton, phGuestPtr<AnimSkeletonData>(bones), &Inst()->m_matrix.row[0].x, 0);
        }
    }
    CreateDamage(from);
    CreateBound(from);
    SetPose(from, pose);
    InitArchetype(group);
    CreateRope();
    CreateArticulatedBody(from);
    CreateConstraints();
    CreateEventPlayers();
    SetSelfCollision();
    heaps->m_pCurrent = g_savedHeaps[--g_savedHeapCount];

    StartContinuousEvents();
    if (m_state.m_pRope != 0) {
        phSimulator* simulator = static_cast<phSimulator*>(g_phSimulatorPtr);
        phGuestPtr<uint32_t>(simulator->m_pEntries)[simulator->m_entryCount] = m_state.m_pRope;
        simulator->m_entryCount++;
    }

    fragCacheMap* map = phGuestPtr<fragCacheMap>(Cache()->m_pMap);
    const uint32_t key = Inst()->m_cacheKey;
    fragCacheMap::Node* node = map->Find(&key);
    if (node == nullptr) {
        node = map->Add(key);
    }
    node->m_count++;

    m_flags = (m_flags & ~(kIsCreated | kIsRequested)) | kIsCreated;
    if (from != nullptr) {
        const BitSetLayout* missing = phGuestPtr<const BitSetLayout>(m_state.m_pMissingGroups);
        phGuestPtr<uint32_t>(missing->m_pWords)[group >> 5] |= 1u << (group & 31);
    }
}

}  // namespace rage
