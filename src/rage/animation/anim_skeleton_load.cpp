/**
 * anim_skeleton_load.cpp - skeletons from text files (.skel) and resources
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A file has the number of bones and then the root bone. Each bone lists its
 * axes and the bones below it between braces.
 */

#include "rage/animation/anim_frame.hpp"

#include "rage/animation/anim_math.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiStreamBuf.h"

#include <cstring>
#include <new>
#include <utility>

struct phMat44;
extern void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);  // @ 0x820C3BC8, 3x3 only

struct fiAssetManager;
extern fiAssetManager g_assetManager;  // @ 0x825D0080
extern "C" void* fiStreamBuf_OpenAll(void* assetManager, const char* name, const char* extension, int unknown,
                                     int unknown2);                    // @ 0x822E3040
extern "C" int32_t fiStreamBuf_Close(fiStreamBuf* stream);             // @ 0x822E3B38
extern bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume);       // @ 0x822E5908
extern bool fiAsciiTokenizer_CheckTokenNoCase(void* tokenizer, const char* name, int consume);  // @ 0x822E59C8
extern "C" char* rage_strDuplicate(const char* text);                  // @ 0x820C29E0
extern "C" void rage_free(void* memory);                               // @ 0x820C00C0
extern "C" int  _stricmp(const char* a, const char* b);                // @ 0x82433A40
extern "C" void nop_8240E6D0(const char* format, ...);                 // empty in the retail build

using rage::fiAsciiTokenizer;

namespace {

constexpr int   kMaxMirroredBones = 128;
constexpr float kNoRotationSq = 1.1920929e-07f;  // @ 0x82079E68
constexpr float kPi = 3.14159274f;

// ---------------------------------------------------------------------------
// Bones
// ---------------------------------------------------------------------------

/** An axis along or about which a bone can move. */
struct BoneAxis {
    enum Kind { kRotation, kTranslation, kScale };

    const char* m_name;
    Kind        m_kind;
    int         m_axis;
    uint32_t    m_freeFlag;   // of AnimBone::m_flags
    uint32_t    m_limitFlag;
};

const BoneAxis kBoneAxes[] = {
    {"rotX", BoneAxis::kRotation, 0, 1 << 1, 1 << 4},
    {"rotY", BoneAxis::kRotation, 1, 1 << 2, 1 << 5},
    {"rotZ", BoneAxis::kRotation, 2, 1 << 3, 1 << 6},
    {"transX", BoneAxis::kTranslation, 0, 1 << 7, 1 << 10},
    {"transY", BoneAxis::kTranslation, 1, 1 << 8, 1 << 11},
    {"transZ", BoneAxis::kTranslation, 2, 1 << 9, 1 << 12},
    {"scaleX", BoneAxis::kScale, 0, 1 << 13, 1 << 16},
    {"scaleY", BoneAxis::kScale, 1, 1 << 14, 1 << 17},
    {"scaleZ", BoneAxis::kScale, 2, 1 << 15, 1 << 18},
};

const BoneAxis* FindAxis(const char* token) {
    for (const BoneAxis& axis : kBoneAxes) {
        if (_stricmp(token, axis.m_name) == 0) {
            return &axis;
        }
    }
    return nullptr;
}

/** Vectors for the numbers of an axis; nullptr drops the number. */
struct AxisTargets {
    float* m_value;
    float* m_low;
    float* m_high;
};

void SetName(AnimBone& bone, const char* name) {
    char* const copy = rage_strDuplicate(name);
    rage_free(const_cast<char*>(bone.m_name));
    bone.m_name = copy;
}

/** Takes the next bone of the array and makes it the last child of another one. */
AnimBone* AddChild(AnimBone& parent, AnimBone** nextBone) {
    AnimBone* const child = (*nextBone)++;
    if (child != nullptr) {
        child->m_parent = &parent;
    }
    if (parent.m_firstChild == nullptr) {
        parent.m_firstChild = child;
    } else {
        AnimBone* last = parent.m_firstChild;
        while (last->m_nextSibling != nullptr) {
            last = last->m_nextSibling;
        }
        last->m_nextSibling = child;
    }
    return child;
}

/** A bone that turns about all axes without limits needs no tests of the single axes. */
void SetTurnsFreely(AnimBone& bone) {
    constexpr uint32_t kAllTurns = AnimBone::kTurnsAboutX | AnimBone::kTurnsAboutY | AnimBone::kTurnsAboutZ;
    if ((bone.m_flags & ~AnimBone::kIsVisible) == kAllTurns) {
        bone.m_flags |= AnimBone::kTurnsFreely;
    }
}

/** Reads a vector that may be missing, and is zero then. */
void ReadOptionalVector(fiAsciiTokenizer& tokenizer, const char* name, float (&vector)[4]) {
    std::memset(vector, 0, sizeof(vector));
    if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, name, 1)) {
        tokenizer.GetVector3NoStage(vector);
    }
}

/**
 * crBoneData::LoadDof @ 0x8214D9B8 | size: 0xE4 (was atSingleton_D9B8_w; the name is a guess)
 *
 * An axis is free unless it is locked at a value. Returns whether it is.
 */
bool ReadAxis(fiAsciiTokenizer* tokenizer, uint32_t* flags, uint32_t freeFlag, uint32_t limitFlag, float* value,
              float* low, float* high) {
    bool isFree = true;
    *flags |= freeFlag;
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "lock", 1)) {
        isFree = false;
        *flags &= ~freeFlag;
        *value = tokenizer->GetFloat();
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "limit", 1)) {
        *flags |= limitFlag;
        *low = tokenizer->GetFloat();
        *high = tokenizer->GetFloat();
    }
    return isFree;
}

/** Reads what follows the name of an axis and counts the axis if it is free. */
void ReadAxis(fiAsciiTokenizer& tokenizer, AnimBone& bone, const BoneAxis& axis, const AxisTargets& targets) {
    float unused;
    const auto target = [&](float* vector) { return vector != nullptr ? vector + axis.m_axis : &unused; };
    uint8_t* const counts[] = {&bone.m_rotationAxisCount, &bone.m_translationAxisCount, &bone.m_scaleAxisCount};
    *counts[axis.m_kind] += ReadAxis(&tokenizer, &bone.m_flags, axis.m_freeFlag, axis.m_limitFlag,
                                     target(targets.m_value), target(targets.m_low), target(targets.m_high));
}

/** Whether the bone is to be drawn. The number is not used. */
void ReadVisibility(fiAsciiTokenizer& tokenizer, AnimBone& bone) {
    bone.m_flags &= ~AnimBone::kIsVisible;
    tokenizer.GetInt();
}

void ClearAxes(AnimBone& bone) {
    bone.m_flags = AnimBone::kIsVisible;
    bone.m_translationAxisCount = 0;
    bone.m_scaleAxisCount = 0;
    bone.m_rotationAxisCount = 0;
}

/**
 * crBoneData::Load_v100 @ 0x8214D6E8 | size: 0x2CC (was atSingleton_D6E8)
 *
 * The first format: only the root moves, and all bones turn freely.
 */
bool LoadBoneV100(AnimBone* bone, fiAsciiTokenizer* tokenizer, AnimBone** nextBone, int* nextIndex) {
    char token[128];
    bone->m_index = bone->m_id = static_cast<uint16_t>(*nextIndex);
    tokenizer->GetToken(token, sizeof(token));
    SetName(*bone, token);

    bone->m_scaleAxisCount = 0;
    bone->m_translationAxisCount = 0;
    bone->m_rotationAxisCount = 3;
    if (_stricmp(bone->m_name, "root") == 0) {
        bone->m_flags = AnimBone::kTurnsAboutX | AnimBone::kTurnsAboutY | AnimBone::kTurnsAboutZ | kBoneMoves;
        bone->m_translationAxisCount = 3;
    } else {
        bone->m_flags = kBoneRotates;
    }

    char brace[64] = {'\0'};
    tokenizer->GetToken(brace, sizeof(brace));
    tokenizer->MatchVector3NoStageField("offset", bone->m_restTranslation);
    if (fiAsciiTokenizer_CheckToken(tokenizer, "rotmin", true)) {
        tokenizer->GetVector3NoStage(bone->m_lowEulers);
    }
    if (fiAsciiTokenizer_CheckToken(tokenizer, "rotmax", true)) {
        tokenizer->GetVector3NoStage(bone->m_highEulers);
    }

    tokenizer->GetToken(token, sizeof(token));
    while (std::strcmp(token, "bone") == 0) {
        AnimBone* const child = AddChild(*bone, nextBone);
        ++*nextIndex;
        LoadBoneV100(child, tokenizer, nextBone, nextIndex);
        tokenizer->GetToken(token, sizeof(token));
    }
    if (std::strcmp(token, "}") != 0) {
        nop_8240E6D0("crBoneData:Load_v100() - error in file");
        return false;
    }
    return true;
}

/**
 * crBoneData::Load_v101 @ 0x8214DAA0 | size: 0x53C (was atSingleton_DAA0)
 *
 * Each axis has an entry of its own. A locked one gives the rest pose.
 */
bool LoadBoneV101(AnimBone* bone, fiAsciiTokenizer* tokenizer, AnimBone** nextBone, int* nextIndex) {
    char token[128];
    bone->m_index = bone->m_id = static_cast<uint16_t>(*nextIndex);
    tokenizer->GetToken(token, sizeof(token));
    SetName(*bone, token);

    char brace[64];
    brace[0] = '\0';
    tokenizer->GetToken(brace, sizeof(brace));
    ReadOptionalVector(*tokenizer, "offset", bone->m_restTranslation);
    std::memset(bone->m_restEulers, 0, sizeof(bone->m_restEulers));
    ClearAxes(*bone);

    const AxisTargets targets[] = {
        {bone->m_restEulers, bone->m_lowEulers, bone->m_highEulers},
        {bone->m_restTranslation, nullptr, nullptr},
        {nullptr, nullptr, nullptr},
    };
    for (;;) {
        bool isChild = false;
        tokenizer->GetToken(token, sizeof(token));
        if (std::strncmp(token, "bone", 4) == 0) {
            AnimBone* const child = AddChild(*bone, nextBone);
            ++*nextIndex;
            LoadBoneV101(child, tokenizer, nextBone, nextIndex);
            isChild = true;
        } else if (_stricmp(token, "}") == 0) {
            break;
        } else if (const BoneAxis* const axis = FindAxis(token)) {
            ReadAxis(*tokenizer, *bone, *axis, targets[axis->m_kind]);
        } else if (_stricmp(token, "visibility") == 0) {
            ReadVisibility(*tokenizer, *bone);
        }
        if (!isChild && bone->m_scaleAxisCount + bone->m_rotationAxisCount + bone->m_translationAxisCount == 0) {
            nop_8240E6D0("crBoneData:Load_v101(): Name is %s, buffer is %s - error in file", bone->m_name, token);
        }
    }
    SetTurnsFreely(*bone);
    return true;
}

/**
 * crBoneData::Load_v104 @ 0x8214DFE0 | size: 0x638 (was atSingleton_DFE0; named after the first version that
 * uses it)
 *
 * The rest pose has entries of its own, and a bone can have extra rotations.
 */
bool LoadBoneV104(AnimBone* bone, fiAsciiTokenizer* tokenizer, AnimBone** nextBone, int* nextIndex) {
    char token[128];
    bone->m_index = static_cast<uint16_t>(*nextIndex);
    tokenizer->GetToken(token, sizeof(token));
    SetName(*bone, token);

    char brace[64];
    brace[0] = '\0';
    tokenizer->GetToken(brace, sizeof(brace));
    bone->m_id = bone->m_index;
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "boneid", 1)) {
        bone->m_id = static_cast<uint16_t>(tokenizer->GetInt());
    }
    ReadOptionalVector(*tokenizer, "offset", bone->m_restTranslation);
    ReadOptionalVector(*tokenizer, "euler", bone->m_restEulers);
    ReadOptionalVector(*tokenizer, "orient", bone->m_preEulers);
    ReadOptionalVector(*tokenizer, "sorient", bone->m_postEulers);
    ReadOptionalVector(*tokenizer, "scale", bone->m_restScale);
    ClearAxes(*bone);

    const AxisTargets targets[] = {
        {nullptr, bone->m_lowEulers, bone->m_highEulers},
        {nullptr, bone->m_lowTranslation, bone->m_highTranslation},
        {nullptr, nullptr, nullptr},
    };
    for (;;) {
        tokenizer->GetToken(token, sizeof(token));
        if (std::strncmp(token, "bone", 4) == 0) {
            AnimBone* const child = AddChild(*bone, nextBone);
            ++*nextIndex;
            LoadBoneV104(child, tokenizer, nextBone, nextIndex);
        } else if (_stricmp(token, "}") == 0) {
            break;
        } else if (const BoneAxis* const axis = FindAxis(token)) {
            ReadAxis(*tokenizer, *bone, *axis, targets[axis->m_kind]);
        } else if (_stricmp(token, "visibility") == 0) {
            ReadVisibility(*tokenizer, *bone);
        }
    }
    SetTurnsFreely(*bone);
    return true;
}

// ---------------------------------------------------------------------------
// What follows from the bones
// ---------------------------------------------------------------------------

/**
 * crSkeletonData::BuildBoneIds @ 0x8214C160 | size: 0x1BC (was cmOperatorCtor_C160_w; the name is a guess)
 *
 * Lists the bones by id, unless the ids are the indices.
 */
void BuildBoneIds(AnimSkeletonData* data) {
    bool hasOwnIds = false;
    for (uint16_t i = 0; i < data->m_boneCount; ++i) {
        if (data->m_bones[i].m_id != i) {
            hasOwnIds = true;
            break;
        }
    }
    if (!hasOwnIds) {
        return;
    }

    AnimBoneId* const ids = data->m_boneCount != 0 ? new AnimBoneId[data->m_boneCount] : nullptr;
    data->m_boneIds = ids;
    data->m_boneIdCapacity = data->m_boneCount;
    for (uint16_t i = 0; i < data->m_boneCount; ++i) {
        AnimBoneId& entry = ids[data->m_boneIdCount++];
        entry.m_id = data->m_bones[i].m_id;
        entry.m_index = i;
    }

    bool isSorted;
    int count = data->m_boneCount;
    do {
        isSorted = true;
        for (int i = 1; i < count; ++i) {
            if (!(ids[i - 1].m_id < ids[i].m_id)) {
                isSorted = false;
                std::swap(ids[i - 1], ids[i]);
            }
        }
        --count;
    } while (!isSorted);
}

/**
 * crSkeletonData::FindMirrorBones @ 0x8214C028 | size: 0x138 (was cmOperatorCtor_C028_wrh; the name is a guess)
 *
 * Pairs each bone whose name ends in "_l" with the one that ends in "_r".
 */
void FindMirrorBones(AnimSkeletonData* data) {
    for (int i = 0; i < data->m_boneCount; ++i) {
        AnimBone& bone = data->m_bones[i];
        const int length = static_cast<int>(std::strlen(bone.m_name));
        if (length < 3 || bone.m_name[length - 1] != 'l' || bone.m_name[length - 2] != '_') {
            continue;
        }
        char mirrorName[128];
        std::strcpy(mirrorName, bone.m_name);
        mirrorName[length - 1] = 'r';

        AnimBone* mirror = nullptr;  // the last one if there are more
        for (int j = 0; j < data->m_boneCount; ++j) {
            if (_stricmp(data->m_bones[j].m_name, mirrorName) == 0) {
                mirror = &data->m_bones[j];
            }
        }
        if (mirror == nullptr) {
            bone.m_mirrorIndex = bone.m_index;
        } else {
            bone.m_mirrorIndex = static_cast<uint8_t>(mirror->m_index);
            mirror->m_mirrorIndex = static_cast<uint8_t>(bone.m_index);
        }
    }
}

/** crSkeletonData::CountAxes @ 0x8214BEE8 | size: 0x13C (was atSingleton_BEE8_2hr; the name is a guess) */
void CountAxes(AnimSkeletonData* data) {
    data->m_translationAxisCount = 0;
    data->m_rotationAxisCount = 0;
    data->m_scaleAxisCount = 0;
    for (int i = 0; i < data->m_boneCount; ++i) {
        for (const BoneAxis& axis : kBoneAxes) {
            if ((data->m_bones[i].m_flags & axis.m_freeFlag) != 0) {
                uint16_t* const counts[] = {&data->m_rotationAxisCount, &data->m_translationAxisCount,
                                            &data->m_scaleAxisCount};
                ++*counts[axis.m_kind];
            }
        }
    }
}

bool HasRotation(const float (&eulers)[4]) {
    return eulers[0] * eulers[0] + eulers[1] * eulers[1] + eulers[2] * eulers[2] > kNoRotationSq;
}

/**
 * The extra rotations of each bone and all above it. The first three lanes
 * of a row are set, and the fourth keeps what the new memory held.
 */
void BuildJointFrames(AnimSkeletonData* data) {
    float(*const frames)[16] = new float[data->m_boneCount][16];
    data->m_jointFrames = frames;
    for (int i = 0; i < data->m_boneCount; ++i) {
        float* const frame = frames[i];
        for (int row = 0; row < 3; ++row) {
            for (int column = 0; column < 3; ++column) {
                frame[row * 4 + column] = row == column ? 1.0f : 0.0f;
            }
        }
        std::memset(&frame[12], 0, 4 * sizeof(float));
        for (AnimBone* bone = &data->m_bones[i]; bone != nullptr; bone = bone->m_parent) {
            alignas(16) float turn[16];
            Matrix_FromEulersXYZ(turn, bone->m_postEulers);
            Matrix_MultiplyColumns(reinterpret_cast<phMat44*>(frame), reinterpret_cast<const phMat44*>(turn));
            Matrix_FromEulersXYZ(turn, bone->m_preEulers);
            Matrix_MultiplyColumns(reinterpret_cast<phMat44*>(frame), reinterpret_cast<const phMat44*>(turn));
        }
    }
}

/**
 * crSkeletonData::Finish @ 0x8214B988 | size: 0x490 (was cmOperatorCtor_B988_w; the name is a guess)
 *
 * Works out everything that is not in the file.
 */
void FinishLoading(AnimSkeletonData* data) {
    BuildBoneIds(data);
    if (data->m_boneIdCount != 0) {
        data->m_flags |= AnimSkeletonData::kHasBoneIds;
    }
    if (data->m_boneCount < kMaxMirroredBones) {
        FindMirrorBones(data);
    } else {
        nop_8240E6D0("Really big skeleton, mirroring won't work");
    }

    CountAxes(data);
    if (data->m_translationAxisCount == 3 && data->m_rotationAxisCount == data->m_boneCount * 3 &&
        data->m_scaleAxisCount == 0) {
        data->m_flags |= AnimSkeletonData::kRootTranslationOnly;
    }

    for (int i = 0; i < data->m_boneCount; ++i) {
        AnimBone& bone = data->m_bones[i];
        float position[4];
        std::memcpy(position, bone.m_restTranslation, sizeof(position));
        for (const AnimBone* parent = bone.m_parent; parent != nullptr; parent = parent->m_parent) {
            for (int lane = 0; lane < 4; ++lane) {
                position[lane] += parent->m_restTranslation[lane];
            }
        }
        std::memcpy(bone.m_restPosition, position, sizeof(position));
    }

    for (int i = 0; i < data->m_boneCount; ++i) {
        const AnimBone& bone = data->m_bones[i];
        if (HasRotation(bone.m_preEulers) || HasRotation(bone.m_postEulers)) {
            data->m_flags |= AnimSkeletonData::kHasJointFrames;
            break;
        }
    }
    if ((data->m_flags & AnimSkeletonData::kHasJointFrames) != 0) {
        BuildJointFrames(data);
    }
    if ((data->m_flags & AnimSkeletonData::kHasJointFrames) == 0) {
        data->m_flags |= AnimSkeletonData::kPlainLocalMatrices;
    }

    int32_t* const parents = new int32_t[data->m_boneCount];
    data->m_parentIndices = parents;
    for (int i = 0; i < data->m_boneCount; ++i) {
        const AnimBone* const parent = data->m_bones[i].m_parent;
        parents[i] = parent != nullptr ? parent->m_index : 0;
    }
}

/** The number of bones is in front of them, for AnimSkeletonData_Release. */
AnimBone* NewBones(uint32_t count) {
    constexpr size_t kHeaderSize = 16;
    void* const memory = operator new[](kHeaderSize + count * sizeof(AnimBone));
    if (memory == nullptr) {
        return nullptr;
    }
    *static_cast<uint32_t*>(memory) = count;
    AnimBone* const bones = reinterpret_cast<AnimBone*>(static_cast<uint8_t*>(memory) + kHeaderSize);
    for (uint32_t i = 0; i < count; ++i) {
        new (&bones[i]) AnimBone();
    }
    return bones;
}

/** crSkeletonData::Load @ 0x8214B638 | size: 0x2A0 (was ph_B638) */
bool LoadSkeleton(AnimSkeletonData* data, const char* name, fiStreamBuf* stream) {
    fiAsciiTokenizer tokenizer;
    tokenizer.Start(name, stream);
    data->m_flags = 0;

    int version = 100;
    if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, "version:", 1)) {
        version = tokenizer.GetInt();
    }
    char label[64];
    label[0] = '\0';
    tokenizer.GetToken(label, sizeof(label));
    data->m_boneCount = static_cast<uint16_t>(tokenizer.GetInt());
    char token[256];
    tokenizer.GetToken(token, sizeof(token));
    if (std::strncmp(token, "bone", 4) != 0) {
        return false;
    }

    AnimBone* const root = NewBones(data->m_boneCount);
    data->m_bones = root;
    AnimBone* nextBone = root + 1;
    int nextIndex = 0;
    bool isLoaded = false;
    switch (version) {
        case 100:
            isLoaded = LoadBoneV100(root, &tokenizer, &nextBone, &nextIndex);
            break;
        case 101:
        case 102:
        case 103:
            isLoaded = LoadBoneV101(root, &tokenizer, &nextBone, &nextIndex);
            break;
        case 104:
        case 105:
        case 106:
        case 107:
            isLoaded = LoadBoneV104(root, &tokenizer, &nextBone, &nextIndex);
            break;
        case 108:
            if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, "AuthoredOrientation", 1) && tokenizer.GetInt() != 0) {
                data->m_flags |= AnimSkeletonData::kPlainLocalMatrices;
            }
            isLoaded = LoadBoneV104(data->m_bones, &tokenizer, &nextBone, &nextIndex);
            break;
        default:
            break;
    }
    if (isLoaded) {
        FinishLoading(data);
    }
    return isLoaded;
}

}  // namespace

/** AnimBone::AnimBone @ 0x8214D620 | size: 0xC4 (was LocomotionStateAnim_D620_p46) */
AnimBone::AnimBone()
    : m_name(nullptr), m_flags(0), m_nextSibling(nullptr), m_firstChild(nullptr), m_parent(nullptr), m_index(0),
      m_id(0), m_mirrorIndex(0), m_translationAxisCount(0), m_rotationAxisCount(0), m_scaleAxisCount(0) {
    // The fourth lanes stay as they are.
    for (int axis = 0; axis < 3; ++axis) {
        m_restTranslation[axis] = 0.0f;
        m_restEulers[axis] = 0.0f;
        m_restScale[axis] = 0.0f;
        m_restPosition[axis] = 0.0f;
        m_preEulers[axis] = 0.0f;
        m_postEulers[axis] = 0.0f;
        m_lowTranslation[axis] = 0.0f;
        m_highTranslation[axis] = 0.0f;
        m_lowEulers[axis] = -kPi;
        m_highEulers[axis] = kPi;
    }
}

/** crSkeletonData::AllocateAndLoad @ 0x8214B4E8 | size: 0x150 */
AnimSkeletonData* AnimSkeletonData_AllocateAndLoad(const char* name, fiStreamBuf* openStream) {
    AnimSkeletonData* const data = new AnimSkeletonData();
    bool isLoaded = false;
    if (openStream != nullptr) {
        isLoaded = LoadSkeleton(data, name, openStream);
    } else if (auto* const stream =
                   static_cast<fiStreamBuf*>(fiStreamBuf_OpenAll(&g_assetManager, name, "skel", 0, 1))) {
        isLoaded = LoadSkeleton(data, name, stream);
        fiStreamBuf_Close(stream);
    }
    if (isLoaded) {
        return data;
    }
    nop_8240E6D0("crSkeketonData::AllocateAndLoad - failed to load skeleton '%s'", name);
    if (data != nullptr) {
        AnimSkeletonData_Delete(data);
    }
    return nullptr;
}

/** AnimSkeletonData::AnimSkeletonData @ 0x8214B370 | size: 0x174 (was SinglesNetworkClient_B370_w) */
AnimSkeletonData::AnimSkeletonData(const rage::ResourceMap& map) {
    rage::Relocate(m_boneIds, map);
    rage::Relocate(m_bones, map);
    for (int i = 0; i < m_boneCount; ++i) {
        AnimBone& bone = m_bones[i];
        rage::Relocate(bone.m_name, map);
        rage::RelocateOrClear(bone.m_nextSibling);
        rage::RelocateOrClear(bone.m_firstChild);
        rage::RelocateOrClear(bone.m_parent);
    }
    rage::Relocate(m_parentIndices, map);
    rage::Relocate(m_jointFrames, map);
}
