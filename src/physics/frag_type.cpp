/**
 * frag_type.cpp — rage::fragType, a kind of breakable object: construction,
 * loading by name, and tuning
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "frag_type_child.hpp"

#include "frag_cache_internal.hpp"
#include "ph_archetype.hpp"
#include "ph_heap.hpp"
#include "ph_resource.hpp"
#include "ph_tokenizer.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/fiStreamBuf.h"

#include <new>
#include <string.h>

struct phArchetypeRef;  // an archetype

void* rage_DynamicCast(void* object, int offset, void* fromType, void* toType,
                       int isReference);                                    // @ 0x82430978  __RTDynamicCast
int   phArchetype_Release(phArchetypeRef* archetype, bool destroy);     // @ 0x822C9D98
extern "C" void nop_8240E6D0(const char* format, ...);                  // @ 0x8240E6D0  prints in debug builds
void  phNormalizePath(char* out, const char* path, int size);           // @ 0x820F0908  a bounded copy

extern "C" uint32_t g_pEventTypes;  // @ 0x8271A370
extern uint8_t lbl_825D43D0[];      // @ 0x825D43D0  type descriptor of rage::pgAssetBase
extern uint8_t lbl_825D43F0[];      // @ 0x825D43F0  rage::fragTypeStub

namespace rage {

namespace {

constexpr uint32_t kVtableDatBase = 0x820276C4;
constexpr uint32_t kVtableFragType = 0x82032CA4;
constexpr int      kGroupNameSize = 39;
constexpr int      kAddToLevel = 48;  // virtual slot of fragInst

void DeleteObject(uint32_t object) {
    if (object != 0) {
        phGuestVCall<0>(phGuestPtr(object), 1);
    }
}

void FreeBlock(uint32_t block) {
    if (block != 0) {
        phHeap_Free(block);
    }
}

/** Without reference counting nobody else can have it. */
void ReleaseArchetype(uint32_t archetype) {
    if (g_phBoundRefCounting == 0) {
        DeleteObject(archetype);
    } else if (archetype != 0) {
        phArchetype_Release(phGuestPtr<phArchetypeRef>(archetype), true);
    }
}

void SetDamping(phVec4* damping, float value) {
    damping->x = value;
    damping->y = value;
    damping->z = value;
}

/** Allocates like operator new, and constructs. */
fragTypeLayout* ConstructAt(uint32_t memory) {
    return memory != 0 ? fragType_Constructor(phGuestPtr<fragTypeLayout>(memory)) : nullptr;
}

}  // namespace

// =============================================================================
// Construction
// =============================================================================

/** @ 0x8211BB30 (was pongCreatureInst_BB30_p42) | size: 0x1DC. m_damageRegions stays as it is. */
fragTypeLayout* fragType_Constructor(fragTypeLayout* type) {
    type->m_pVtable = kVtableFragType;
    type->m_minMoveForce = 0.0f;
    type->m_minAngInertia = 0.0f;
    type->m_maxAngInertia = 0.0f;
    type->m_pName = 0;
    type->m_pCommonDrawable = 0;
    type->m_pUnkChild = 0;
    type->m_pGroupNames = 0;
    type->m_pGroups = 0;
    type->m_pChildren = 0;
    type->m_pArchetype = 0;
    type->m_pDamagedArchetype = 0;
    type->m_pBound = 0;
    type->m_pPristineInertias = 0;
    type->m_pDamagedInertias = 0;
    type->m_pChildMatrices = 0;
    type->m_pSelfCollisionA = 0;
    type->m_pSelfCollisionB = 0;
    type->m_pCollisionEvents = 0;
    evtPlayer_Init(&type->m_collisionPlayer);
    type->m_selfCollisionCount = 0;
    type->m_selfCollisionCapacity = 0;
    type->m_groupCount = 0;
    type->m_childCount = 0;
    type->m_rootGroupCount = 0;
    type->m_placedChildCount = 0;
    type->m_flags = 0;
    type->m_unk1B0 = 0;
    type->m_pSkeletons[0] = 0;
    type->m_pSkeletons[1] = 0;
    type->m_entityClass = 0;
    type->m_becomeRope = 0;
    type->m_artAssetId = fragTypeLayout::kNoArtAsset;
    type->m_attachBottomEnd = 0;
    if (g_pEventTypes != 0) {
        evtPlayer_CopyParameters(&type->m_collisionPlayer, evtPlayer_CollisionParameters());
    }

    type->m_rootCGOffset = phSplat(0.0f);
    type->m_unk030 = phSplat(0.0f);
    SetDamping(&type->m_damping[0], 0.02f);
    SetDamping(&type->m_damping[1], 0.02f);
    SetDamping(&type->m_damping[2], 0.01f);
    SetDamping(&type->m_damping[3], 0.02f);
    SetDamping(&type->m_damping[4], 0.02f);
    SetDamping(&type->m_damping[5], 0.01f);
    fragType_CopyDamping(type, phGuestPtr<phArchetypeDamp>(type->m_pArchetype));
    fragType_CopyDamping(type, phGuestPtr<phArchetypeDamp>(type->m_pDamagedArchetype));
    memset(type->m_unk1C0, 0, sizeof(type->m_unk1C0));
    return type;
}

/** @ 0x8211C5A0 (was rage_C5A0) | size: 0x428 */
void fragType_Destructor(fragTypeLayout* type) {
    type->m_pVtable = kVtableFragType;
    rage_free(phGuestPtr(type->m_pSelfCollisionB));
    rage_free(phGuestPtr(type->m_pSelfCollisionA));
    if (type->m_pChildren != 0 && phGuestPtr<const uint32_t>(type->m_pChildren)[0] == type->m_pUnkChild) {
        // It is deleted with the children, and its drawable is that of the whole object.
        phGuestPtr<fragTypeChildLayout>(type->m_pUnkChild)->m_pDrawable = 0;
        type->m_pUnkChild = 0;
    }
    for (const uint32_t skeleton : type->m_pSkeletons) {
        if (skeleton != 0) {
            AnimSkeleton_Delete(phGuestPtr<AnimSkeleton>(skeleton));
        }
    }
    for (int i = 0; i < type->m_childCount; i++) {
        DeleteObject(phGuestPtr<const uint32_t>(type->m_pChildren)[i]);
    }
    FreeBlock(type->m_pChildren);
    FreeBlock(type->m_pName);
    FreeBlock(type->m_pGroupNames);
    ReleaseArchetype(type->m_pDamagedArchetype);
    ReleaseArchetype(type->m_pArchetype);
    FreeBlock(type->m_pPristineInertias);
    FreeBlock(type->m_pDamagedInertias);
    FreeBlock(type->m_pChildMatrices);
    if (g_phBoundRefCounting == 0) {
        DeleteObject(type->m_pBound);
    } else if (type->m_pBound != 0) {
        phBound_Release(phGuestPtr(type->m_pBound), 1);
    }
    for (int i = 0; i < type->m_groupCount; i++) {
        FreeBlock(phGuestPtr<const uint32_t>(type->m_pGroups)[i]);
    }
    FreeBlock(type->m_pGroups);
    DeleteObject(type->m_pUnkChild);
    DeleteObject(type->m_pCommonDrawable);
    evtPlayer_Destroy(&type->m_collisionPlayer);
    type->m_pVtable = kVtableDatBase;
}

/** @ 0x8211BD10 (was fragType_vfn_0) | size: 0x50 */
void* fragType_Delete(fragTypeLayout* type, uint32_t flags) {
    fragType_Destructor(type);
    if ((flags & 1) != 0) {
        rage_free(type);
    }
    return type;
}

/** Places a pointer and constructs what it points to, or makes it null. */
template <class Object>
static void PlaceAndConstruct(uint32_t* pointer) {
    if (!phResource_IsLoading(pointer)) {
        *pointer = 0;
        return;
    }
    phResource_Fixup(pointer, grcResourceMap::GetCurrent());
    const grcResourceMap* map = grcResourceMap::GetCurrent();
    if (*pointer != 0) {
        new (phGuestPtr(*pointer)) Object(*reinterpret_cast<const ResourceMap*>(map));
    }
}

/** @ 0x8211CB18 | size: 0x130 */
void AnimSkeletonPointer_ResourceConstruct(uint32_t* pointer) {
    PlaceAndConstruct<AnimSkeleton>(pointer);
}

/** Whether the bone turns about an axis: it has a limit there, which leaves some room. */
static bool TurnsAbout(const fragBoneLayout* bone, uint32_t turns, uint32_t limits, float low, float high) {
    return (bone->m_flags & limits) != 0 && (bone->m_flags & turns) != 0 && low != high;
}

/** fragBone_GetTurnAxes @ 0x821184E0 (was util_84E0) | size: 0xE0 */
bool fragBone_GetTurnAxes(const fragBoneLayout* bone, bool* x, bool* y, bool* z) {
    typedef fragBoneLayout Bone;
    const phVec4& low = bone->m_lowEulers;
    const phVec4& high = bone->m_highEulers;
    *x = TurnsAbout(bone, Bone::kTurnsAboutX, Bone::kLimitsX, low.x, high.x);
    *y = TurnsAbout(bone, Bone::kTurnsAboutY, Bone::kLimitsY, low.y, high.y);
    *z = TurnsAbout(bone, Bone::kTurnsAboutZ, Bone::kLimitsZ, low.z, high.z);
    return *x || *y || *z;
}

/** @ 0x8211C508 (was fragType_vfn_1) | size: 0x94 */
void fragType_WasLoaded(fragTypeLayout* type, void* holder) {
    const fragTypeStubLayout* typeStub =
        static_cast<const fragTypeStubLayout*>(rage_DynamicCast(holder, 0, lbl_825D43D0, lbl_825D43F0, 0));
    phArchetypeDamp* archetype = phGuestPtr<phArchetypeDamp>(type->m_pArchetype);
    archetype->m_typeFlags = Manager()->m_typeFlags;
    archetype->m_includeFlags = Manager()->m_includeFlags;
    for (uint32_t inst = typeStub->m_instances.m_pLast; inst != 0;
         inst = phGuestPtr<fragInstLayout>(inst)->m_links.m_pPrevious) {
        phGuestVCall<kAddToLevel>(phGuestPtr(inst));
    }
}

// =============================================================================
// Loading
// =============================================================================

/**
 * @ 0x82118BB0 (was pongNetMessageHolder_8BB0_w) | size: 0xA8
 * The capacity becomes the next power of two above the count, which is 0 for more than 127. The original does not
 * free the old arrays.
 */
void fragType_SetSelfCollisionCount(fragTypeLayout* type, uint8_t count) {
    if (count > type->m_selfCollisionCapacity) {
        uint32_t mask = count;
        mask |= mask >> 1;
        mask |= mask >> 2;
        mask |= mask >> 4;
        const uint8_t capacity = static_cast<uint8_t>(mask + 1);
        void* first = rage_Alloc(capacity);
        void* second = rage_Alloc(capacity);
        memcpy(first, phGuestPtr(type->m_pSelfCollisionA), type->m_selfCollisionCount);
        memcpy(second, phGuestPtr(type->m_pSelfCollisionB), type->m_selfCollisionCount);
        type->m_pSelfCollisionA = AddressOf(first);
        type->m_pSelfCollisionB = AddressOf(second);
        type->m_selfCollisionCapacity = capacity;
    }
    type->m_selfCollisionCount = count;
}

/**
 * @ 0x821191C0 (was LocomotionStateAnim_91C0_w) | size: 0x134
 * Only the first child of a group gets the new index of the group.
 */
void fragType_SortGroups(const uint32_t* groups, uint32_t* sorted, uint8_t groupCount, const uint32_t* children,
                         uint8_t* newIndices) {
    const uint8_t kNone = fragTypeGroupLayout::kNone;
    uint8_t newParents[0x100];
    uint8_t count = 0;
    for (int parent = -1; parent < groupCount; parent++) {
        const uint8_t parentIndex = parent < 0 ? kNone : static_cast<uint8_t>(parent);
        for (int i = 0; i < groupCount; i++) {
            const fragTypeGroupLayout* group = phGuestPtr<const fragTypeGroupLayout>(groups[i]);
            if (group->m_parentGroup != parentIndex) {
                continue;
            }
            newIndices[i] = count;
            sorted[count] = groups[i];
            newParents[count] = parent == -1 ? kNone : newIndices[parent];
            if (group->m_firstChild != kNone) {
                phGuestPtr<fragTypeChildLayout>(children[group->m_firstChild])->m_groupIndex = count;
            }
            count++;
        }
    }
    for (int i = 0; i < groupCount; i++) {
        fragTypeGroupLayout* group = phGuestPtr<fragTypeGroupLayout>(sorted[i]);
        group->m_parentGroup = newParents[i];
        group->m_firstGroup = group->m_groupCount != 0 ? newIndices[group->m_firstGroup] : kNone;
    }
}

/** The group with this name, or null. One that begins with the whole other name fits as well. */
static const fragTypeGroupLayout* FindGroup(const fragTypeLayout* type, const char* name, int firstTry) {
    char key[0x30];
    phNormalizePath(key, name, kGroupNameSize);
    const size_t keyLength = strlen(key);
    int index = firstTry;
    for (int i = 0; i < type->m_groupCount; i++, index++) {
        if (index >= type->m_groupCount) {
            index = 0;
        }
        const fragTypeGroupLayout* group = GetGroup(type, index);
        char groupKey[0x30];
        phNormalizePath(groupKey, group->m_name, kGroupNameSize);
        const size_t length = strlen(groupKey) < keyLength ? strlen(groupKey) : keyLength;
        if (strncmp(groupKey, key, length) == 0) {
            return group;
        }
    }
    return nullptr;
}

/** @ 0x8211B750 (was pongNetMessageHolder_B750_w) | size: 0x3E0 */
void fragType_ApplyTuning(fragTypeLayout* type, const fragTypeLayout* tuning) {
    const char* name = phGuestPtr<const char>(type->m_pName);
    if (tuning->m_childCount != type->m_childCount || tuning->m_groupCount != type->m_groupCount) {
        nop_8240E6D0("Tuning data for fragment type %s might be wrong, the hierarchy has changed.", name);
    }

    float mass = 0.0f;
    int missingCount = 0;
    for (int i = 0; i < type->m_groupCount; i++) {
        fragTypeGroupLayout* group = const_cast<fragTypeGroupLayout*>(GetGroup(type, i));
        const fragTypeGroupLayout* tuned = FindGroup(tuning, group->m_name, i - missingCount);
        if (tuned == nullptr) {
            nop_8240E6D0("Couldn't find the group %s in the fragment tune file for %s", group->m_name, name);
            missingCount++;
            continue;
        }
        if (group->m_childCount != tuned->m_childCount) {
            // The original does not pass the two numbers.
            nop_8240E6D0("Child count changed in group %s in fragment type %s, from %d to %d, could result in a mismatch",
                         group->m_name, name);
        }
        group->m_strength = tuned->m_strength;
        group->m_forceTransmissionScaleUp = tuned->m_forceTransmissionScaleUp;
        group->m_forceTransmissionScaleDown = tuned->m_forceTransmissionScaleDown;
        group->m_jointStiffness = tuned->m_jointStiffness;
        group->m_rotationSpeed = tuned->m_rotationSpeed;
        group->m_rotationStrength = tuned->m_rotationStrength;

        const int childCount = group->m_childCount;
        const int firstChild = group->m_firstChild;
        const int firstTuned = tuned->m_firstChild;
        const int lastTuned = tuned->m_childCount - 1;
        for (int j = 0; j < childCount; j++) {
            const fragTypeChildLayout* from = GetChild(tuning, firstTuned + (j < lastTuned ? j : lastTuned));
            fragTypeChildLayout* child = const_cast<fragTypeChildLayout*>(GetChild(type, firstChild + j));
            const float oldPristineMass = child->m_pristineMass;
            const float oldDamagedMass = child->m_damagedMass;
            mass += from->m_pristineMass;
            fragTypeChild_CopyTuning(child, from);
            phVec4* pristineInertia = &phGuestPtr<phVec4>(type->m_pPristineInertias)[firstChild + j];
            phVec4* damagedInertia = &phGuestPtr<phVec4>(type->m_pDamagedInertias)[firstChild + j];
            *pristineInertia = *pristineInertia * (from->m_pristineMass / oldPristineMass);
            *damagedInertia = *damagedInertia * (from->m_damagedMass / oldDamagedMass);
        }
    }

    phArchetypeDamp* archetype = phGuestPtr<phArchetypeDamp>(type->m_pArchetype);
    archetype->m_mass = mass;
    if (mass != 0.0f) {
        archetype->m_invMass = 1.0f / mass;
    }
    memcpy(type->m_damping, tuning->m_damping, sizeof(type->m_damping));
    if (type->m_pUnkChild != 0 && tuning->m_pUnkChild != 0) {
        fragTypeChild_CopyTuning(phGuestPtr<fragTypeChildLayout>(type->m_pUnkChild),
                                 phGuestPtr<const fragTypeChildLayout>(tuning->m_pUnkChild));
    }
    type->m_minMoveForce = tuning->m_minMoveForce;
    type->m_becomeRope = tuning->m_becomeRope;
    type->m_attachBottomEnd = tuning->m_attachBottomEnd;
    type->m_artAssetId = tuning->m_artAssetId;
    const uint8_t cloneFlag = fragTypeLayout::kCloneBoundPartsInCache;
    type->m_flags = static_cast<uint8_t>((type->m_flags & ~cloneFlag) | (tuning->m_flags & cloneFlag));

    const int pairCount = tuning->m_selfCollisionCount;
    fragType_SetSelfCollisionCount(type, static_cast<uint8_t>(pairCount));
    for (int i = 0; i < pairCount; i++) {
        phGuestPtr<uint8_t>(type->m_pSelfCollisionA)[i] = phGuestPtr<const uint8_t>(tuning->m_pSelfCollisionA)[i];
        phGuestPtr<uint8_t>(type->m_pSelfCollisionB)[i] = phGuestPtr<const uint8_t>(tuning->m_pSelfCollisionB)[i];
    }
}

/** @ 0x8211B500 (was xe_B500) | size: 0x24C. The tuning data are a type of their own, which only lives here. */
fragTypeLayout* fragType_LoadFiles(void* tokenizer, void* tuneTokenizer, const char* name) {
    fragTypeLayout* tuning = nullptr;
    if (tuneTokenizer != nullptr) {
        phBaseHeapScope baseHeap;
        tuning = ConstructAt(AddressOf(rage_Alloc(sizeof(fragTypeLayout))));
        fragType_Load(tuning, tuneTokenizer, name, false);
    }

    fragTypeLayout* type = ConstructAt(phHeap_Allocate(sizeof(fragTypeLayout)));
    const uint32_t ownName = phHeap_Allocate(static_cast<uint32_t>(strlen(name) + 1));
    strcpy(phGuestPtr<char>(ownName), name);
    type->m_pName = ownName;
    if (!fragType_Load(type, tokenizer, name, true)) {
        nop_8240E6D0("Ascii load failed for fragment type %s.  Moving on to the next one", name);
    }
    if (tuning != nullptr) {
        fragType_ApplyTuning(type, tuning);
        phBaseHeapScope baseHeap;
        DeleteObject(AddressOf(tuning));
    }
    return type;
}

/**
 * @ 0x82118990 (was rage_8990) | size: 0x220
 * The name must have a folder. The tuning data are in a file with the last part of the folder as its name.
 */
fragTypeLayout* fragType_LoadByName(const char* name) {
    fiStreamBuf* stream = fiStreamBuf_OpenAll(&g_assetManager, name, "type", 1, true);
    char folder[0x100];
    phNormalizePath(folder, name, sizeof(folder));
    *strrchr(folder, '/') = '\0';
    char parentFolder[0x100];
    strcpy(parentFolder, folder);
    const char* tuneName = parentFolder;
    if (char* slash = strrchr(parentFolder, '/')) {
        *slash = '\0';
        tuneName = slash + 1;
    }
    if (stream == nullptr) {
        return nullptr;
    }

    const uint32_t tuneFolder = Tuning() != nullptr ? Tuning()->m_pTuneFolder : 0;
    fiAssetManager_PushFolder(&g_assetManager,
                              tuneFolder != 0 ? phGuestPtr<const char>(tuneFolder) : "$/tune/types/fragments");
    fiStreamBuf* tuneStream = fiStreamBuf_OpenAll(&g_assetManager, tuneName, "tune", 1, true);
    g_assetManager.m_folderDepth--;
    nop_8240E6D0("\x1b[34mRegenerating fragment type %s", folder);
    rage::fiAsciiTokenizer tokenizer;
    rage::fiAsciiTokenizer tuneTokenizer;
    tokenizer.Start("fragment.type", stream);
    if (tuneStream != nullptr) {
        nop_8240E6D0("\x1b[34m...found tuning data %s", tuneName);
        tuneTokenizer.Start(folder, tuneStream);
    }

    char path[0x100];
    fiAssetManager_RemoveFileName(path, sizeof(path), name);
    fiAssetManager_PushFolder(&g_assetManager, path);
    fragTypeLayout* type = fragType_LoadFiles(&tokenizer, tuneStream != nullptr ? &tuneTokenizer : nullptr, folder);
    g_assetManager.m_folderDepth--;
    if (tuneStream != nullptr) {
        fiStreamBuf_Close(tuneStream);
    }
    fiStreamBuf_Close(stream);
    return type;
}

}  // namespace rage
