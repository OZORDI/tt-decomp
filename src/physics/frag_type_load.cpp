/**
 * frag_type_load.cpp — reads a breakable object (rage::fragType) from its *.type
 * file and builds what an instance needs: bound, archetype, inertias, skeletons
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "frag_type_child.hpp"

#include "frag_cache_internal.hpp"
#include "ph_archetype.hpp"
#include "ph_heap.hpp"
#include "ph_tokenizer.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/fiStreamBuf.h"

#include <initializer_list>
#include <string.h>

struct AnimSkeleton;
struct AnimSkeletonData;
void  AnimSkeleton_CalcBoneMatrices(void* skeleton);                              // @ 0x8214C8F8
void  AnimSkeleton_Construct(AnimSkeleton* skeleton, int boneCount, int unused);  // @ 0x8214C320
void  AnimSkeleton_Init(AnimSkeleton* skeleton, AnimSkeletonData* data, const float* rootTransform);  // @ 0x8214C6D0
void* AnimSkeletonData_FindBone(void* skeletonData, const char* boneName, unsigned int unused2,       // @ 0x8214B8D8
                                unsigned int unused3);
void  AnimSkeleton_GetBoneMatrixByIndex(const AnimSkeleton* skeleton, int boneIndex, float* matrix);  // @ 0x821183B0 (was pongCreatureInst_83B0)  one bone matrix

void* fragDrawable_Constructor(void* object);  // @ 0x82124220
// Loaders of the drawable. The last four call its virtual functions 11 to 14.
void fragDrawable_LoadBound(void* drawable, const rage::fragLoaderArguments* arguments);       // @ 0x82124A90
void fragDrawable_LoadAnimations(void* drawable, const rage::fragLoaderArguments* arguments);  // @ 0x821245E0  TODO: not decompiled yet
void fragDrawable_LoadBoneTag(void* drawable, const rage::fragLoaderArguments* arguments);     // @ 0x821249F0  TODO: not decompiled yet
void fragDrawable_LoadLocator(void* drawable, const rage::fragLoaderArguments* arguments);     // @ 0x82124D30  TODO: not decompiled yet
void fragDrawable_LoadSkeletonType(uint8_t* drawable, void* shapeDesc);                         // @ 0x82124EF0
void pongCreatureInst_CC48_p42(void* drawable);                                                // @ 0x8211CC48
void pongCreatureInst_CC58_p42(void* drawable);                                                // @ 0x8211CC58
void pongCreatureInst_CC68_p42(void* drawable);                                                // @ 0x8211CC68
void pongCreatureInst_CC78_p33(void* drawable);                                                // @ 0x8211CC78

void  phBoundComposite_Allocate(void* self, uint16_t count, phMat44* matrices);  // @ 0x8228DF50
void  phBoundComposite_CalculateCentreOfGravity(void* self);                     // @ 0x8228F098
void  phBoundComposite_CalculateCentroid(void* self);                            // @ 0x8228F250
void  phBoundComposite_SumInertia(phVec4* outInertia, const void* self, float density, const float* masses,
                                  const phVec4* inertias);                       // @ 0x8228EF10
void  phBoundComposite_CalculateExtents(phBoundCompositeLayout* composite);      // @ 0x8228E888 (was util_E888)  fits the box
float phBoundComposite_CalcRadius(const phBoundCompositeLayout* composite, const phMat44* matrices,
                                  const phVec4* centre);                                           // @ 0x8228ECB0  radius
void  phMatrix34TransposeMultiply(float* matrix, const float* parent);           // @ 0x821181C8

extern const float g_identityMatrix[16];                // @ 0x825CB800
extern const float g_phVectorOne[4];                    // @ 0x825CB7C0  { 1, 1, 1, 0 }
extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0  prints in debug builds
extern "C" int _stricmp(const char* a, const char* b);  // @ 0x82433A40
extern void* rage_Alloc(uint32_t size);                 // @ 0x820DEC88

namespace rage {

static int ReadInt(const fragLoaderArguments* arguments) {
    return phTokenizer_GetInt(phGuestPtr<void>(arguments->m_pTokenizer));
}

/** Leaves w as it is. */
static void ReadVector(const fragLoaderArguments* arguments, phVec4* vector) {
    phTokenizer_GetVector3(phGuestPtr<void>(arguments->m_pTokenizer), &vector->x);
}

/** @ 0x82118E70 | size: 0x40 */
void fragType_LoadDamageRegions(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    type->m_damageRegions = static_cast<uint8_t>(ReadInt(arguments));
}

/** @ 0x82123488 | size: 0x3C. The original shares this code with fragTypeChild_LoadMinDamageForce. */
void fragType_LoadMinMoveForce(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    type->m_minMoveForce = phTokenizer_GetFloat(phGuestPtr<void>(arguments->m_pTokenizer));
}

/** @ 0x82118EB0 | size: 0x50 */
void fragType_LoadBecomeRope(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    type->m_becomeRope = ReadInt(arguments) != 0;
}

/** @ 0x82118F00 | size: 0x70 */
void fragType_LoadCloneBoundPartsInCache(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    if (ReadInt(arguments) != 0) {
        type->m_flags |= fragTypeLayout::kCloneBoundPartsInCache;
    } else {
        type->m_flags &= static_cast<uint8_t>(~fragTypeLayout::kCloneBoundPartsInCache);
    }
}

/** @ 0x82118F70 | size: 0x50 */
void fragType_LoadAttachBottomEnd(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    type->m_attachBottomEnd = ReadInt(arguments) != 0;
}

/** @ 0x82118FC0 | size: 0x1C */
void fragType_LoadRootCGOffset(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    ReadVector(arguments, &type->m_rootCGOffset);
}

/** @ 0x82118FE0 | size: 0x1C */
void fragType_LoadDampingLinearC(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    ReadVector(arguments, &type->m_damping[0]);
}

/** @ 0x82119000 | size: 0x1C */
void fragType_LoadDampingLinearV(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    ReadVector(arguments, &type->m_damping[1]);
}

/** @ 0x82119020 | size: 0x1C */
void fragType_LoadDampingLinearV2(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    ReadVector(arguments, &type->m_damping[2]);
}

/** @ 0x82119040 | size: 0x1C */
void fragType_LoadDampingAngularC(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    ReadVector(arguments, &type->m_damping[3]);
}

/** @ 0x82119060 | size: 0x1C */
void fragType_LoadDampingAngularV(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    ReadVector(arguments, &type->m_damping[4]);
}

/** @ 0x82119080 | size: 0x1C */
void fragType_LoadDampingAngularV2(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    ReadVector(arguments, &type->m_damping[5]);
}

/** @ 0x82119180 | size: 0x40 */
void fragType_LoadArtAssetID(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    type->m_artAssetId = static_cast<uint8_t>(ReadInt(arguments));
}

/** Makes room for the pairs that follow. @ 0x821190A0 (was pongNetMessageHolder_90A0_w) | size: 0x58 */
void fragType_LoadSelfCollisionCount(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    fragType_SetSelfCollisionCount(type, static_cast<uint8_t>(ReadInt(arguments)));
    fragType_SetSelfCollisionCount(type, 0);
}

/** @ 0x821190F8 | size: 0x88 */
void fragType_LoadSelfCollision(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    const int kNameSize = 39;
    void* tokenizer = phGuestPtr<void>(arguments->m_pTokenizer);
    char nameA[0x30];
    char nameB[0x30];
    phTokenizer_GetToken(tokenizer, nameA, kNameSize);
    phTokenizer_GetToken(tokenizer, nameB, kNameSize);
    const int index = type->m_selfCollisionCount++;
    fragType_SetSelfCollisionPair(type, index, nameA, nameB);
}

/**
 * @ 0x82118C58 | size: 0xD4
 * Looks for both groups by their names, ignoring case; the last one that fits counts. One that has the first name
 * is not compared with the second.
 */
void fragType_SetSelfCollisionPair(fragTypeLayout* type, int index, const char* nameA, const char* nameB) {
    int groupA = -1;
    int groupB = -1;
    for (int i = 0; i < type->m_groupCount; i++) {
        const char* name = GetGroup(type, i)->m_name;
        if (_stricmp(name, nameA) == 0) {
            groupA = i;
        } else if (_stricmp(name, nameB) == 0) {
            groupB = i;
        }
    }
    if (groupA == -1 || groupB == -1) {
        nop_8240E6D0("Can't find self collision pair %s, %s", nameA, nameB);
        return;
    }
    phGuestPtr<uint8_t>(type->m_pSelfCollisionA)[index] = static_cast<uint8_t>(groupA);
    phGuestPtr<uint8_t>(type->m_pSelfCollisionB)[index] = static_cast<uint8_t>(groupB);
}

/** @ 0x82118D30 (was atSingleton_8D30_p42) | size: 0x88 */
void fragType_LoadEntityClass(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    const uint32_t kManagerClassFinder = 0x38C;
    char name[0x40] = {};
    phTokenizer_GetToken(phGuestPtr<void>(arguments->m_pTokenizer), name, sizeof(name));

    void* finder = SubObject(g_creatureManager, kManagerClassFinder);
    typedef uint8_t (*FindClass)(void*, const char*);
    const FindClass find = reinterpret_cast<FindClass>(static_cast<uintptr_t>(FieldAt<uint32_t>(finder, 0xC)));
    type->m_entityClass = find(finder, name);
}

// =============================================================================
// The whole file
// =============================================================================

namespace {

const int kMaxParts = 0x100;  // groups or children
const int kMaxBones = 0x800;
const int kSetMass = 13;        // virtual slots of phArchetypeDamp
const int kSetAngInertia = 14;
const uint8_t kComposite = 9;  // phBoundLayout::m_type
const float kMinInertiaShare = 0.001f;

typedef void (*LoadFunction)(void*, const fragLoaderArguments*);
const LoadFunction kLoadLodGroup = reinterpret_cast<LoadFunction>(&pongCreatureInst_CC48_p42);
const LoadFunction kLoadSkeleton = reinterpret_cast<LoadFunction>(&pongCreatureInst_CC58_p42);
const LoadFunction kLoadShaders = reinterpret_cast<LoadFunction>(&pongCreatureInst_CC68_p42);
const LoadFunction kLoadEdges = reinterpret_cast<LoadFunction>(&pongCreatureInst_CC78_p33);

/** AnimSkeletonData */
struct SkeletonDataLayout {
    uint32_t m_pBones;     // +0x00  fragBoneLayout[]
    uint32_t m_unk04[2];   // +0x04
    uint16_t m_boneCount;  // +0x0C
    uint32_t m_unk10;      // +0x10
    uint32_t m_flags;      // +0x14
};

/** Which bones have children already. An entry is made for the first child of each bone. */
struct BoneEntries {
    int32_t m_entryOfBone[kMaxBones];   // -1 = none
    int32_t m_childOfEntry[kMaxBones];
    int     m_count;

    /** The original also sets the first element of both to 0. */
    BoneEntries() : m_count(0) {
        memset(m_entryOfBone, 0xFF, sizeof(m_entryOfBone));
        memset(m_childOfEntry, 0xFF, sizeof(m_childOfEntry));
        m_entryOfBone[0] = 0;
        m_childOfEntry[0] = 0;
    }

    void Add(int bone, int child) {
        m_childOfEntry[m_count] = child;
        m_entryOfBone[bone] = m_count++;
    }
};

fragDrawableLayout* CommonDrawable(const fragTypeLayout* type) {
    return phGuestPtr<fragDrawableLayout>(type->m_pCommonDrawable);
}

fragDrawableLayout* DrawableOf(const fragTypeChildLayout* child) {
    return phGuestPtr<fragDrawableLayout>(child->m_pDrawable);
}

fragTypeChildLayout* ChildAt(const fragTypeLayout* type, int index) {
    return const_cast<fragTypeChildLayout*>(GetChild(type, index));
}

int BoneOf(const fragTypeChildLayout* child) {
    return static_cast<int16_t>(child->m_boneIndex);
}

fragDrawableLayout* ConstructDrawable(void* memory) {
    return static_cast<fragDrawableLayout*>(memory != nullptr ? fragDrawable_Constructor(memory) : nullptr);
}

/** Of the sections that an object has once. */
void RegisterCommonLoaders(rmcTypeFileParser& parser, fragTypeLayout* type) {
    void* drawable = CommonDrawable(type);
    fragRegister(parser, "animation", drawable, &fragDrawable_LoadAnimations, "anim");
    fragRegister(parser, "bonetag", drawable, &fragDrawable_LoadBoneTag);
    fragRegister(parser, "entityclass", type, &fragType_LoadEntityClass, "class");

    const char* fragments = "fragments";
    fragRegister(parser, fragments, type, &fragType_LoadChild, "child");
    fragRegister(parser, fragments, type, &fragType_LoadDamageRegions, "damageRegions");
    fragRegister(parser, fragments, type, &fragType_LoadGroup, "group");
    fragRegister(parser, fragments, type, &fragType_LoadMinMoveForce, "minMoveForce");
    fragRegister(parser, fragments, type, &fragType_LoadBecomeRope, "becomeRope");
    fragRegister(parser, fragments, type, &fragType_LoadAttachBottomEnd, "attachBottomEnd");
    fragRegister(parser, fragments, type, &fragType_LoadCloneBoundPartsInCache, "cloneBoundPartsInCache");
    fragRegister(parser, fragments, type, &fragType_LoadRootCGOffset, "rootCGOffset");
    fragRegister(parser, fragments, type, &fragType_LoadDampingLinearC, "dampingLinearC");
    fragRegister(parser, fragments, type, &fragType_LoadDampingLinearV, "dampingLinearV");
    fragRegister(parser, fragments, type, &fragType_LoadDampingLinearV2, "dampingLinearV2");
    fragRegister(parser, fragments, type, &fragType_LoadDampingAngularC, "dampingAngularC");
    fragRegister(parser, fragments, type, &fragType_LoadDampingAngularV, "dampingAngularV");
    fragRegister(parser, fragments, type, &fragType_LoadDampingAngularV2, "dampingAngularV2");
    fragRegister(parser, fragments, type, &fragType_LoadSelfCollisionCount, "selfCollisionCount");
    fragRegister(parser, fragments, type, &fragType_LoadSelfCollision, "selfCollision");
    fragRegister(parser, fragments, type, &fragType_LoadArtAssetID, "artAssetID");

    fragRegister(parser, "locator", drawable, &fragDrawable_LoadLocator);
    fragRegister(parser, "shadinggroup", drawable, kLoadShaders, "shadinggroup");
    fragRegister(parser, "skel", drawable, kLoadSkeleton, "skel");
    fragRegister(parser, "skeletontype", drawable, reinterpret_cast<LoadFunction>(&fragDrawable_LoadSkeletonType));
}

/** Goes back to the start of the file, as InitializeAsciiTokenizerState does with its own layout. */
void Rewind(phTokenizerStorage* tokenizer) {
    fiStreamBuf_Reset(phGuestPtr<fiStreamBuf>(tokenizer->m_pStream), 0);
    tokenizer->m_pushbackCount = 0;
    tokenizer->m_lineNumber = 1;
    tokenizer->m_currentChar = ' ';
    tokenizer->m_pushback[0] = '\0';
    tokenizer->m_pDelimiters = 0;
    tokenizer->m_lineState = 2;
}

evtSetLayout* CreateEventSet() {
    evtSetLayout* set = phGuestPtr<evtSetLayout>(phHeap_Allocate(sizeof(evtSetLayout)));
    if (set != nullptr) {
        evtSet_Init(set);
    }
    return set;
}

/**
 * For a file without groups: one group with the whole object, and a child for each bound. The bounds are at the top
 * of the file, so it is read again.
 */
void LoadWithoutGroups(fragTypeLayout* type, void* tokenizer, const char* name) {
    rmcTypeFileParser parser;
    fragDrawableLayout* drawable = ConstructDrawable(rage_Alloc(sizeof(fragDrawableLayout)));
    fragRegister<void>(parser, "bound", drawable, &fragDrawable_LoadBound);
    fragRegister<void>(parser, "lodgroup", CommonDrawable(type), kLoadLodGroup);
    fragRegister<void>(parser, "edge", CommonDrawable(type), kLoadEdges);
    Rewind(static_cast<phTokenizerStorage*>(tokenizer));
    parser.Parse(*static_cast<fiAsciiTokenizer*>(tokenizer), true);

    type->m_pUnkChild = 0;
    fragTypeChildLayout* child = static_cast<fragTypeChildLayout*>(rage_Alloc(sizeof(fragTypeChildLayout)));
    if (child != nullptr) {
        child = fragTypeChild_Constructor(child, nullptr, nullptr, 100.0f, 1000.0f, 0.8f, -1.0f, -1.0f,
                                          fragTypeGroupLayout::kNone, false, 0);
    }
    child->m_pDrawable = AddressOf(drawable);
    const float mass = fragTypeChild_GetBoundMass(child, drawable);
    child->m_damagedMass = mass != 0.0f ? mass : 1.0f;
    child->m_pristineMass = child->m_damagedMass;

    type->m_minMoveForce = 0.0f;
    type->m_becomeRope = 0;
    type->m_attachBottomEnd = 0;
    type->m_rootGroupCount = 1;
    type->m_groupCount = 1;

    fragTypeGroupLayout* group = static_cast<fragTypeGroupLayout*>(rage_Alloc(sizeof(fragTypeGroupLayout)));
    phGuestPtr<uint32_t>(type->m_pGroups)[0] = AddressOf(group);
    group->m_firstChild = 0;
    group->m_childCount = static_cast<uint8_t>(drawable->m_extraBoundCount + 1);
    group->m_groupCount = 0;
    group->m_firstGroup = fragTypeGroupLayout::kNone;
    group->m_parentGroup = fragTypeGroupLayout::kNone;
    group->m_strength = 0.0f;
    group->m_forceTransmissionScaleUp = 0.0f;
    group->m_forceTransmissionScaleDown = 0.0f;
    group->m_jointStiffness = 0.0f;
    group->m_rotationSpeed = 0.0f;
    group->m_rotationStrength = 0.0f;

    uint32_t* children = phGuestPtr<uint32_t>(type->m_pChildren);
    const int extraCount = drawable->m_extraBoundCount;
    for (int i = 0; i < extraCount; i++) {
        fragDrawableLayout* part = ConstructDrawable(phGuestPtr(phHeap_Allocate(sizeof(fragDrawableLayout))));
        uint32_t* bounds = phGuestPtr<uint32_t>(drawable->m_pExtraBounds);
        part->m_pBound = bounds[i];
        bounds[i] = 0;
        part->m_boundMatrix = phGuestPtr<const phMat44>(drawable->m_pExtraBoundMatrices)[i];

        fragTypeChildLayout* copy =
            phGuestPtr<fragTypeChildLayout>(phHeap_Allocate(sizeof(fragTypeChildLayout)));
        if (copy != nullptr) {
            copy = fragTypeChild_Constructor(copy, part, nullptr, child->m_minDamageForce, child->m_damageHealth,
                                             child->m_latchBreak, child->m_pristineMass, child->m_damagedMass, 0,
                                             false, child->m_boneIndex);
        }
        children[i + 1] = AddressOf(copy);
    }

    if (const char* slash = strrchr(name, '/')) {
        strncpy(group->m_name, slash + 1, sizeof(group->m_name));
        group->m_name[sizeof(group->m_name) - 1] = '\0';
    } else {
        group->m_name[0] = '\0';
    }

    child->m_pContinuousEvents = AddressOf(CreateEventSet());
    evtSetLayout* collisionEvents = CreateEventSet();
    child->m_pCollisionEvents = AddressOf(collisionEvents);
    evtPlayer_SetEventSet(&child->m_collisionPlayer, collisionEvents);
    evtSetLayout* breakEvents = CreateEventSet();
    child->m_pBreakEvents = AddressOf(breakEvents);
    evtPlayer_SetEventSet(&child->m_breakPlayer, breakEvents);

    type->m_childCount = static_cast<uint8_t>(drawable->m_extraBoundCount + 1);
    children[0] = AddressOf(child);
}

/** Moves the lists of groups and children to the heap and puts the groups in their final order. */
void StoreParts(fragTypeLayout* type, const uint32_t* groups, const uint32_t* children) {
    const uint32_t childrenSize = type->m_childCount * static_cast<uint32_t>(sizeof(uint32_t));
    type->m_pChildren = phHeap_Allocate(childrenSize);
    memcpy(phGuestPtr(type->m_pChildren), children, type->m_childCount * sizeof(uint32_t));
    type->m_pGroups = phHeap_Allocate(phHeap_ArraySize(type->m_groupCount, sizeof(uint32_t)));

    uint8_t newIndices[kMaxParts];
    fragType_SortGroups(groups, phGuestPtr<uint32_t>(type->m_pGroups), type->m_groupCount,
                        phGuestPtr<const uint32_t>(type->m_pChildren), newIndices);
    for (int i = 0; i < type->m_groupCount; i++) {
        for (int j = 0; j < type->m_groupCount; j++) {
            if (i != j && _stricmp(GetGroup(type, i)->m_name, GetGroup(type, j)->m_name) == 0) {
                nop_8240E6D0("Group %d and group %d have the same name %s, tuning could be problematic!", i, j,
                             GetGroup(type, i)->m_name);
            }
        }
    }
    for (int i = 0; i < type->m_selfCollisionCount; i++) {
        uint8_t* first = phGuestPtr<uint8_t>(type->m_pSelfCollisionA) + i;
        *first = newIndices[*first];
        uint8_t* second = phGuestPtr<uint8_t>(type->m_pSelfCollisionB) + i;
        *second = newIndices[*second];
    }
}

bool HasModel(const fragTypeLayout* type) {
    if (CommonDrawable(type)->m_radius > 0.0f) {
        return true;
    }
    for (int i = 0; i < type->m_childCount; i++) {
        if (DrawableOf(GetChild(type, i))->m_radius > 0.0f) {
            return true;
        }
    }
    return false;
}

/** Reads the file again for a model at the top of it. */
void LoadCommonModel(fragTypeLayout* type, void* tokenizer) {
    rmcTypeFileParser parser;
    fragRegister<void>(parser, "lodgroup", CommonDrawable(type), kLoadLodGroup);
    Rewind(static_cast<phTokenizerStorage*>(tokenizer));
    parser.Parse(*static_cast<fiAsciiTokenizer*>(tokenizer), true);
}

/** A composite bound with room for the children, and an archetype. */
void CreateBoundAndArchetype(fragTypeLayout* type) {
    void* composite = phGuestPtr(phHeap_Allocate(sizeof(phBoundCompositeLayout)));
    if (composite != nullptr) {
        phBoundComposite_Constructor(composite);
    }
    type->m_pBound = AddressOf(composite);

    type->m_pChildMatrices = phHeap_Allocate(phHeap_ArraySize(type->m_childCount, sizeof(phMat44)));
    for (int i = 0; i < type->m_childCount; i++) {
        phGuestPtr<phMat44>(type->m_pChildMatrices)[i] = DrawableOf(GetChild(type, i))->m_boundMatrix;
    }
    phBoundComposite_Allocate(composite, type->m_childCount, phGuestPtr<phMat44>(type->m_pChildMatrices));

    void* archetype = phGuestPtr(phHeap_Allocate(sizeof(phArchetypeDamp)));
    type->m_pArchetype = AddressOf(archetype != nullptr ? phArchetypeDamp::Construct(archetype) : nullptr);
    if (g_phBoundRefCounting != 0) {
        phGuestPtr<phArchetype>(type->m_pArchetype)->m_refCount++;
    }
}

/** A skeleton in its rest pose. */
fragSkeletonLayout* CreateSkeleton(SkeletonDataLayout* data) {
    void* memory = phGuestPtr(phHeap_Allocate(fragSkeletonLayout::kSize));
    if (memory != nullptr) {
        AnimSkeleton_Construct(static_cast<AnimSkeleton*>(memory), data->m_boneCount, 1);
    }
    AnimSkeleton_Init(static_cast<AnimSkeleton*>(memory), reinterpret_cast<AnimSkeletonData*>(data), nullptr);
    return static_cast<fragSkeletonLayout*>(memory);
}

void ClearRotations(fragSkeletonLayout* skeleton, const SkeletonDataLayout* data) {
    for (int i = 0; i < data->m_boneCount; i++) {
        SetIdentityAxes(skeleton->LocalMatrix(i));
    }
}

/** Turns a bone about the z axis, if the skeleton has it. */
void TurnBone(fragSkeletonLayout* skeleton, SkeletonDataLayout* data, const char* name, float angle) {
    const void* bone = AnimSkeletonData_FindBone(data, name, 0, 0);
    if (bone != nullptr) {
        const uint16_t boneIndex = static_cast<const uint16_t*>(bone)[10];  // +0x14
        float eulers[3] = {0.0f, 0.0f, angle};
        Matrix_FromEulersXYZ(skeleton->LocalMatrix(boneIndex), eulers);
    }
}

/** Creates both skeletons. Gets the bone matrices of the rest pose, in the object. */
void CreateSkeletons(fragTypeLayout* type, SkeletonDataLayout* data, phMat44* boneMatrices) {
    const float kQuarterPi = 0.785398185f;
    const uint32_t kUnkDataFlag = 1 << 2;
    if (ManagerUnkFlag() && (data->m_flags & kUnkDataFlag) != 0) {
        type->m_flags |= fragTypeLayout::kUnkBit2;
    }
    int32_t axisCount = 0;
    alignas(16) phVec4 axis, low, high;
    if (fragType_GetRootTurn(type, reinterpret_cast<const phMat44*>(g_identityMatrix), &axisCount, &axis, &low,
                             &high)) {
        type->m_flags |= fragTypeLayout::kNeedsCacheEntry;
    }

    fragSkeletonLayout* rest = CreateSkeleton(data);
    type->m_pSkeletons[1] = AddressOf(rest);
    if (ManagerUnkFlag()) {
        ClearRotations(rest, data);
        AnimSkeleton_CalcBoneMatrices(rest);
    }
    if (ManagerUnkFlag() && (type->m_flags & fragTypeLayout::kUnkBit2) != 0) {
        for (int i = 0; i < data->m_boneCount; i++) {
            AnimSkeleton_GetBoneMatrixByIndex(reinterpret_cast<const AnimSkeleton*>(rest), i, &boneMatrices[i].row[0].x);
        }
    } else {
        for (int i = 0; i < data->m_boneCount; i++) {
            boneMatrices[i] = rest->Bones()[i];
        }
    }

    fragSkeletonLayout* armsDown = CreateSkeleton(data);
    type->m_pSkeletons[0] = AddressOf(armsDown);
    ClearRotations(armsDown, data);
    TurnBone(armsDown, data, "arm_l", -kQuarterPi);
    TurnBone(armsDown, data, "arm_r", kQuarterPi);
    AnimSkeleton_CalcBoneMatrices(armsDown);
}

/** The entry of the nearest group around this one with a child at a bone that has an entry, or 0. */
int FindParentEntry(const fragTypeLayout* type, const fragTypeChildLayout* child, const BoneEntries& entries) {
    uint8_t groupIndex = child->m_groupIndex;
    while (groupIndex != 0 && groupIndex != fragTypeGroupLayout::kNone) {
        const fragTypeGroupLayout* group = GetGroup(type, groupIndex);
        const int entry = entries.m_entryOfBone[BoneOf(GetChild(type, group->m_firstChild))];
        if (entry != -1) {
            return entry;
        }
        groupIndex = group->m_parentGroup;
    }
    return entries.m_entryOfBone[0];
}

/**
 * Sets the matrices of a child. The first child of a bone that can turn has the matrix of its bound; others have
 * that of the bone's first child, or of the nearest bone around it.
 */
void PlaceChild(fragTypeLayout* type, int index, const SkeletonDataLayout* data, const phMat44* boneMatrices,
                BoneEntries* entries) {
    fragTypeChildLayout* child = ChildAt(type, index);
    const int bone = BoneOf(child);
    if (boneMatrices != nullptr) {
        alignas(16) phMat44 matrix = boneMatrices[bone];
        if (type->m_pChildMatrices != 0) {
            phMat44* childMatrix = &phGuestPtr<phMat44>(type->m_pChildMatrices)[index];
            Matrix_PostMultiply(childMatrix, &matrix);
            matrix = *childMatrix;
        }
        Matrix_Invert(&child->m_unkMatrix.row[0].x, &matrix.row[0].x);
        type->m_placedChildCount++;
    } else {
        SetIdentityAxes(&child->m_unkMatrix);
        child->m_unkMatrix.row[3] = phSplat(0.0f);
    }
    child->m_matrix = child->m_unkMatrix;
    if (data == nullptr) {
        return;
    }

    const fragBoneLayout* boneData = phGuestPtr<const fragBoneLayout>(data->m_pBones) + bone;
    bool x, y, z;
    const bool turns = util_84E0(boneData, &x, &y, &z);
    if (index != 0 && (!turns || entries->m_entryOfBone[bone] != -1)) {
        if (entries->m_entryOfBone[bone] == -1) {
            entries->m_entryOfBone[bone] = FindParentEntry(type, child, *entries);
        }
        child->m_matrix = GetChild(type, entries->m_childOfEntry[entries->m_entryOfBone[bone]])->m_matrix;
    } else {
        entries->Add(bone, index);
        phMatrix34TransposeMultiply(&child->m_matrix.row[0].x, &child->m_unkMatrix.row[0].x);
        SetIdentityAxes(&child->m_matrix);
        const uint32_t bound = DrawableOf(child)->m_pBound;
        if (bound != 0) {
            const phMat44& unkMatrix = child->m_unkMatrix;
            phVec4 centre = phUnrotate(unkMatrix, phGuestPtr<const phBoundLayout>(bound)->m_cgOffset - unkMatrix.row[3]);
            centre.w = centre.y;  // as the vector code leaves it
            child->m_matrix.row[3] = centre;
        }
    }
    if (util_84E0(boneData, &x, &y, &z)) {
        type->m_flags |= fragTypeLayout::kHasTurningChildren;
    }
}

phVec4 InertiaOf(uint32_t bound, float mass) {
    // Slot 9 returns a vector: the result pointer comes before `this`.
    const uint32_t* vtable = phGuestPtr<const uint32_t>(phGuestPtr<const phBoundLayout>(bound)->m_pVtable);
    typedef const phVec4* (*GetInertia)(phVec4*, void*, float);
    alignas(16) phVec4 inertia;
    return *reinterpret_cast<GetInertia>(static_cast<uintptr_t>(vtable[9]))(&inertia, phGuestPtr(bound), mass);
}

/** Puts the bound of a child into that of the object and gets its inertias. Returns the mass it adds. */
float AddChildBound(fragTypeLayout* type, int index, bool* hasNestedBounds) {
    const fragTypeChildLayout* child = GetChild(type, index);
    phBoundCompositeLayout* composite = phGuestPtr<phBoundCompositeLayout>(type->m_pBound);
    uint32_t bound = 0;
    const fragTypeChildLayout* withDamagedBound = nullptr;
    if (child->m_pDrawable != 0) {
        bound = phGuestPtr<const uint32_t>(composite->m_pChildren)[index];
        if (bound != 0) {
            withDamagedBound = phGuestPtr<const fragTypeChildLayout>(type->m_pUnkChild);
        } else {
            bound = DrawableOf(child)->m_pBound;
            if (bound != 0) {
                if (!*hasNestedBounds && phGuestPtr<const phBoundLayout>(bound)->m_type == kComposite) {
                    *hasNestedBounds = true;
                    nop_8240E6D0("Fragment type '%s' has nested composite bounds!  Objects of this type will not "
                                 "behave properly when breaking!", phGuestPtr<const char>(type->m_pName));
                }
                SetChildBound(composite, index, bound);
                withDamagedBound = child;
            }
        }
    }
    uint32_t damagedBound = 0;
    if (withDamagedBound != nullptr && withDamagedBound->m_pDamagedDrawable != 0) {
        damagedBound = phGuestPtr<const fragDrawableLayout>(withDamagedBound->m_pDamagedDrawable)->m_pBound;
    }

    const phVec4& unitInertia = *reinterpret_cast<const phVec4*>(g_phVectorOne);
    phGuestPtr<phVec4>(type->m_pPristineInertias)[index] =
        bound != 0 ? InertiaOf(bound, child->m_pristineMass) : unitInertia;
    phGuestPtr<phVec4>(type->m_pDamagedInertias)[index] =
        damagedBound != 0 ? InertiaOf(damagedBound, child->m_damagedMass) : unitInertia;
    return bound != 0 ? child->m_pristineMass : 0.0f;
}

float LargestInertia(const fragTypeLayout* type) {
    float largest = 0.0f;
    for (int i = 0; i < type->m_childCount; i++) {
        for (const uint32_t inertias : {type->m_pPristineInertias, type->m_pDamagedInertias}) {
            const phVec4& inertia = phGuestPtr<const phVec4>(inertias)[i];
            for (const float value : {inertia.x, inertia.y, inertia.z}) {
                largest = phSelect(largest - value, largest, value);
            }
        }
    }
    return largest;
}

/** Finishes bound and archetype, once the bound has its children. */
void FinishBound(fragTypeLayout* type, float mass) {
    phBoundCompositeLayout* composite = phGuestPtr<phBoundCompositeLayout>(type->m_pBound);
    if ((type->m_flags & fragTypeLayout::kHasTurningChildren) != 0) {
        // An articulated body has the centre of its first part.
        phVec4 centre =
            phGuestPtr<const phBoundLayout>(phGuestPtr<const uint32_t>(composite->m_pChildren)[0])->m_cgOffset;
        if (type->m_pChildMatrices != 0) {
            centre = phTransformPoint(phGuestPtr<const phMat44>(type->m_pChildMatrices)[0], centre);
        }
        composite->m_cgOffset = centre;
        composite->m_hasCGOffset = 1;
        type->m_rootCGOffset = centre;
        type->m_unk030 = centre;
    } else {
        phBoundComposite_CalculateCentreOfGravity(composite);
    }
    phBoundComposite_CalculateCentroid(composite);
    phBoundComposite_CalculateExtents(composite);
    composite->m_radiusAboutCentroid =
        phBoundComposite_CalcRadius(composite, phGuestPtr<const phMat44>(composite->m_pChildMatrices), &composite->m_centroidOffset);

    phArchetypeDamp* archetype = phGuestPtr<phArchetypeDamp>(type->m_pArchetype);
    archetype->SetBound(composite);
    archetype->m_mass = mass;
    if (mass != 0.0f) {
        archetype->m_invMass = 1.0f / mass;
    }
    alignas(16) phVec4 inertia;
    phBoundComposite_SumInertia(&inertia, phGuestPtr(archetype->m_pBound), 0.0f, nullptr,
                                phGuestPtr<const phVec4>(type->m_pPristineInertias));
    phGuestVCall<kSetAngInertia>(archetype, &inertia);
}

/** Bound, archetype and skeletons for an object with groups. */
void BuildFromParts(fragTypeLayout* type, void* tokenizer, const uint32_t* groups, const uint32_t* children) {
    StoreParts(type, groups, children);
    if (!HasModel(type)) {
        LoadCommonModel(type, tokenizer);
    }
    CreateBoundAndArchetype(type);
    type->m_pDamagedInertias = phHeap_Allocate(phHeap_ArraySize(type->m_childCount, sizeof(phVec4)));
    type->m_pPristineInertias = phHeap_Allocate(phHeap_ArraySize(type->m_childCount, sizeof(phVec4)));

    SkeletonDataLayout* skeletonData = phGuestPtr<SkeletonDataLayout>(CommonDrawable(type)->m_pSkeletonData);
    phMat44* boneMatrices = nullptr;
    if (skeletonData != nullptr) {
        boneMatrices = static_cast<phMat44*>(__builtin_alloca(skeletonData->m_boneCount * sizeof(phMat44)));
        CreateSkeletons(type, skeletonData, boneMatrices);
    }
    if (type->m_groupCount > 1) {
        type->m_flags |= fragTypeLayout::kNeedsCacheEntry;
    }

    BoneEntries entries;
    bool hasNestedBounds = false;
    float mass = 0.0f;
    for (int i = 0; i < type->m_childCount; i++) {
        PlaceChild(type, i, skeletonData, boneMatrices, &entries);
        mass += AddChildBound(type, i, &hasNestedBounds);
    }
    type->m_maxAngInertia = LargestInertia(type);
    type->m_minAngInertia = type->m_maxAngInertia * kMinInertiaShare;
    FinishBound(type, mass);
}

uint32_t CreateSimpleArchetype(const fragDrawableLayout* drawable) {
    void* memory = rage_Alloc(sizeof(phArchetypeDamp));
    phArchetypeDamp* archetype = memory != nullptr ? phArchetypeDamp::Construct(memory) : nullptr;
    if (g_phBoundRefCounting != 0) {
        archetype->m_refCount++;
    }
    archetype->SetBound(phGuestPtr(drawable->m_pBound));
    return AddressOf(archetype);
}

/** For an object with a child, but no groups. */
bool BuildFromUnkChild(fragTypeLayout* type, const char* name) {
    const fragTypeChildLayout* child = phGuestPtr<const fragTypeChildLayout>(type->m_pUnkChild);
    if (DrawableOf(child)->m_pBound == 0) {
        nop_8240E6D0("Entity.type for banger archetype %s is simple but has no bounds! - aborting", name);
        return false;
    }
    type->m_pArchetype = CreateSimpleArchetype(DrawableOf(child));
    phGuestVCall<kSetMass>(phGuestPtr(type->m_pArchetype), child->m_pristineMass);
    if (child->m_pDamagedDrawable != 0) {
        type->m_pDamagedArchetype =
            CreateSimpleArchetype(phGuestPtr<const fragDrawableLayout>(child->m_pDamagedDrawable));
        phGuestVCall<kSetMass>(phGuestPtr(type->m_pDamagedArchetype), child->m_damagedMass);
    }
    return true;
}

/** The sphere is that of the model of the whole object, else of its first part. */
void SetCentre(fragTypeLayout* type) {
    const fragDrawableLayout* drawable = CommonDrawable(type);
    if (!(drawable->m_radius > 0.0f)) {
        const fragTypeChildLayout* child = type->m_pUnkChild != 0
                                               ? phGuestPtr<const fragTypeChildLayout>(type->m_pUnkChild)
                                               : GetChild(type, GetGroup(type, 0)->m_firstChild);
        drawable = DrawableOf(child);
    }
    type->m_centre = drawable->m_centre;
    type->m_centre.w = drawable->m_radius;
}

}  // namespace

/** @ 0x82119398 (was ph_9398) | size: 0x2168 */
bool fragType_Load(fragTypeLayout* type, void* tokenizer, const char* name, bool isMainFile) {
    uint32_t groups[kMaxParts];
    uint32_t children[kMaxParts];
    type->m_groupCount = 0;
    type->m_childCount = 0;
    type->m_placedChildCount = 0;
    type->m_pChildMatrices = 0;
    type->m_pGroups = AddressOf(groups);
    type->m_pChildren = AddressOf(children);
    type->m_pCommonDrawable = AddressOf(ConstructDrawable(phGuestPtr(phHeap_Allocate(sizeof(fragDrawableLayout)))));

    {
        rmcTypeFileParser parser;
        RegisterCommonLoaders(parser, type);
        parser.Parse(*static_cast<fiAsciiTokenizer*>(tokenizer), true);
    }
    if (type->m_rootGroupCount == 0) {
        LoadWithoutGroups(type, tokenizer, name);
    }
    type->m_pGroups = 0;
    type->m_pChildren = 0;
    if (type->m_childCount != 0) {
        BuildFromParts(type, tokenizer, groups, children);
    } else if (isMainFile && !BuildFromUnkChild(type, name)) {
        return false;
    }
    SetCentre(type);

    type->m_pGroupNames = phHeap_Allocate(type->m_groupCount * static_cast<uint32_t>(sizeof(uint32_t)));
    for (int i = 0; i < type->m_groupCount; i++) {
        phGuestPtr<uint32_t>(type->m_pGroupNames)[i] = AddressOf(GetGroup(type, i)->m_name);
    }
    return true;
}

}  // namespace rage
