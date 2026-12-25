/**
 * pong_drawable_sections.cpp — sections of a *.type file that only a pongDrawable knows
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The game's own data has its drawables as resources, see pong_drawable_resource.cpp.
 */
#include "game/pong_drawable.hpp"

#include <cmath>
#include <cstdlib>
#include <cstring>

#if defined(_MSC_VER)
#include <malloc.h>
#else
#define alloca __builtin_alloca
#endif

#include "game/creature/fx_cloth.hpp"
#include "game/random_order.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/data/at_string_map.hpp"
#include "rage/grmodel/grm_internal.hpp"
#include "rage/memory/alternate_allocator.hpp"
#include "rage/mesh/msh_mesh.hpp"
#include "rage/sys_param.hpp"

using rage::cmMatrix34;
using rage::cmVec4;

extern sysParam g_crowdMergeOption;    // @ 0x825D0F2C

namespace {

constexpr float kPi = 3.14159274f;                      // @ 0x82079B30
constexpr float kTwoPi = 6.28318548f;                   // @ 0x8202C02C
constexpr float kMaxSlotTurn = 0.349065870f;            // @ 0x8207A108  20 degrees
constexpr float kThirdRandomScale = 3.57627869e-07f;    // @ 0x82079FA0  3 / 2^23
constexpr float kSixthRandomScale = 7.15255737e-07f;    // @ 0x8207A100  6 / 2^23
constexpr float kHairCombScale = 155.593826f;           // @ 0x8207A394  meaning not known

constexpr int kAnimationMapSize = 101;
constexpr int kMaxTokenSize = 64;
constexpr int kMaxNameSize = 128;

// Channels of a mesh with the parts of the vector that a vertex of the hair is combed along.
constexpr int kHairCombX = 0x12;
constexpr int kHairCombY = 0x13;
constexpr int kHairCombZ = 0x14;

/** A random number below 2^23. */
float NextSmallRandom() {
    return static_cast<float>(NextRandom() & 0x7FFFFF);
}

/** Reads a token that is not needed. */
void SkipName(rage::fiAsciiTokenizer& tokenizer) {
    char text[kMaxTokenSize];
    text[0] = '\0';
    tokenizer.GetToken(text, sizeof(text));
}

mshMesh* LoadTemporaryMesh(const char* pName) {
    AlternateAllocatorScope usesTemporaryMemory;
    mshMesh* const pMesh = new mshMesh;
    mshLoadMesh(pName, *pMesh);
    return pMesh;
}

/** One number for each vertex. */
float GetChannelValue(const mshChannel& channel, int vertex) {
    float value;
    std::memcpy(&value, &channel.At(vertex, 0), sizeof(value));
    return value;
}

/** Both cloth sections are the same. */
void LoadCloth(pongDrawable& drawable, rage::fiAsciiTokenizer& tokenizer, fxCloth*& pCloth, int movesFixedPointsFirst) {
    fiAsciiTokenizer_CheckToken(&tokenizer, "{", true);
    fiAsciiTokenizer_CheckToken(&tokenizer, "mesh", true);
    char name[kMaxNameSize];
    tokenizer.GetToken(name, sizeof(name));
    mshMesh* const pMesh = LoadTemporaryMesh(name);
    const int model = tokenizer.GetInt();

    delete pCloth;
    pCloth = new fxCloth(&drawable, name, *pMesh, model, movesFixedPointsFirst);
    {
        AlternateAllocatorScope usesTemporaryMemory;
        delete pMesh;
    }

    if (fiAsciiTokenizer_CheckToken(&tokenizer, "boneCount", true)) {
        const int count = tokenizer.GetInt();
        if (count > 0) {
            pCloth->AllocateBoneNames(count);
            for (int i = 0; i < count; ++i) {
                fiAsciiTokenizer_CheckToken(&tokenizer, "bone", true);
                tokenizer.GetToken(name, sizeof(name));
                pCloth->AddBoneName(name);
            }
        }
    }
    fiAsciiTokenizer_CheckToken(&tokenizer, "}", true);
}

}  // namespace

// ── Clothes ──────────────────────────────────────────────────────────────────────────────────────

/** pongDrawable::LoadShirt @ 0x822244F8 | size: 0x2C8 */
void pongDrawable::LoadShirt(const rmcTypeFileParser::Arguments& arguments) {
    LoadCloth(*this, *arguments.m_pTokenizer, m_pShirt, 0);
}

/** pongDrawable::LoadShorts @ 0x822247C0 | size: 0x2C8 */
void pongDrawable::LoadShorts(const rmcTypeFileParser::Arguments& arguments) {
    LoadCloth(*this, *arguments.m_pTokenizer, m_pShorts, 1);
}

// ── Hair ─────────────────────────────────────────────────────────────────────────────────────────

/**
 * pongDrawable::LoadHairComb @ 0x822240E8 | size: 0x410
 *
 * Copies how the hair is combed from three channels of the first material. If
 * there is only the first of them, the original takes the other numbers from in
 * front of the list of channels.
 */
void pongDrawable::LoadHairComb(const rmcTypeFileParser::Arguments& arguments) {
    rage::fiAsciiTokenizer& tokenizer = *arguments.m_pTokenizer;
    fiAsciiTokenizer_CheckToken(&tokenizer, "{", true);
    fiAsciiTokenizer_CheckToken(&tokenizer, "mesh", true);
    char name[kMaxNameSize];
    tokenizer.GetToken(name, sizeof(name));
    m_hairModel = tokenizer.GetInt();

    mshMesh* const pMesh = LoadTemporaryMesh(name);
    const mshMaterial& material = pMesh->m_materials[0];
    const int channelX = material.FindChannel(kHairCombX);
    m_hairVertexCount = channelX >= 0 ? material.m_channels[channelX].m_count : 0;
    m_pHairComb = new float[static_cast<uint32_t>(m_hairVertexCount)][4];

    const int channelY = material.FindChannel(kHairCombY);
    const int channelZ = material.FindChannel(kHairCombZ);
    if (channelX >= 0) {
        for (int i = 0; i < material.m_channels[channelX].m_count; ++i) {
            m_pHairComb[i][0] = GetChannelValue(material.m_channels[channelX], i) * kHairCombScale;
            m_pHairComb[i][1] = GetChannelValue(material.m_channels[channelY], i) * kHairCombScale;
            m_pHairComb[i][2] = GetChannelValue(material.m_channels[channelZ], i) * kHairCombScale;
        }
    }

    AlternateAllocatorScope usesTemporaryMemory;
    delete pMesh;
}

// ── Animations ───────────────────────────────────────────────────────────────────────────────────

/** pongDrawable::LoadAnimations @ 0x82223608 | size: 0x238 */
void pongDrawable::LoadAnimations(const rmcTypeFileParser::Arguments& arguments) {
    if (m_pAnimationMap == nullptr) {
        m_pAnimationMap = atListedStringMap::Create(kAnimationMapSize, 0, 0x20, true);
    }
    rage::fiAsciiTokenizer& tokenizer = *arguments.m_pTokenizer;
    SkipName(tokenizer);
    SkipName(tokenizer);
    const int count = tokenizer.GetInt();
    m_animations.Create(static_cast<uint16_t>(count));

    for (int i = 0; i < count; ++i) {
        SkipName(tokenizer);
        char name[kMaxTokenSize];
        tokenizer.GetToken(name, sizeof(name));
        const int boneCount = tokenizer.GetInt();
        SkipName(tokenizer);
        int32_t* const pBones = static_cast<int32_t*>(alloca(boneCount * sizeof(int32_t)));
        for (int bone = 0; bone < boneCount; ++bone) {
            pBones[bone] = tokenizer.GetInt();
        }
        // The first two have no effect.
        fiAsciiTokenizer_CheckToken(&tokenizer, "autoplay", true);
        fiAsciiTokenizer_CheckToken(&tokenizer, "hide", true);
        const bool isForRootsOnly = fiAsciiTokenizer_CheckToken(&tokenizer, "rootsonly", true);
        AddAnimation(name, boneCount, pBones, isForRootsOnly);
    }
    SkipName(tokenizer);
}

/** pongDrawable::AddAnimation @ 0x82223F28 | size: 0x1C0 */
void pongDrawable::AddAnimation(const char* pName, int boneCount, const int32_t* pBones, bool isForRootsOnly) {
    Animation* const pAnimation = new Animation;
    pAnimation->m_pClip = new AnimClip;
    pAnimation->m_pClip->Load(pName, 0, false);

    char* const pOwnName = rage_strDuplicate(pName);
    rage_free(pAnimation->m_pName);
    pAnimation->m_pName = pOwnName;
    pAnimation->m_boneCount = boneCount;
    pAnimation->m_pBones = new int32_t[static_cast<uint32_t>(boneCount)];
    for (int i = 0; i < boneCount; ++i) {
        pAnimation->m_pBones[i] = pBones[i];
    }
    pAnimation->m_bIsForRootsOnly = isForRootsOnly;

    m_animations.Append(16) = pAnimation;
    m_pAnimationMap->Insert(pName, pAnimation);
}

// ── Places for spectators ────────────────────────────────────────────────────────────────────────

/** Inlined in LoadLocator. */
pongDrawable::CrowdSlot::CrowdSlot() : m_randomValue(NextSmallRandom() * kThirdRandomScale) {
}

/** Inlined in LoadLocator. */
void pongDrawable::CrowdSlotList::Append(CrowdSlot* pSlot) {
    CrowdSlot* const pPrevious = m_pLast;
    m_pLast = pSlot;
    if (pPrevious != nullptr) {
        pPrevious->m_pNext = pSlot;
    }
    if (m_pFirst == nullptr) {
        m_pFirst = pSlot;
    }
    ++m_count;
}

/** Angle of a direction about the y axis, from 0 to two pi. @ 0x822238A8 | size: 0x70 (was phBoundCapsule_38A8_fw) */
static float GetHeading(const cmVec4& direction) {
    float heading = atan2f(direction.x, direction.z);
    while (heading < 0.0f) {
        heading += kTwoPi;
    }
    while (heading >= kTwoPi) {
        heading -= kTwoPi;
    }
    return heading;
}

/** Turns a vector about an axis of length 1. @ 0x82223918 | size: 0x148 (was phBoundCapsule_3918_g) */
static cmVec4 RotateAboutAxis(const cmVec4& vector, float angle, const cmVec4& axis) {
    const float cosine = cosf(angle);
    const float sine = sinf(angle);
    const float rest = 1.0f - cosine;
    cmVec4 result;
    result.x = (axis.x * axis.x * rest + cosine) * vector.x + (axis.x * axis.y * rest - axis.z * sine) * vector.y +
               (axis.x * axis.z * rest + axis.y * sine) * vector.z;
    result.y = (axis.x * axis.y * rest + axis.z * sine) * vector.x + (axis.y * axis.y * rest + cosine) * vector.y +
               (axis.y * axis.z * rest - axis.x * sine) * vector.z;
    result.z = (axis.x * axis.z * rest - axis.y * sine) * vector.x + (axis.y * axis.z * rest + axis.x * sine) * vector.y +
               (axis.z * axis.z * rest + cosine) * vector.z;
    return result;
}

/**
 * pongDrawable::LoadLocator @ 0x82223A60 | size: 0x4C8
 *
 * A locator "CrowdSlot:n" is a place for a spectator in list n. Its z axis is
 * turned towards the direction away from the origin, by up to 20 degrees.
 */
void pongDrawable::LoadLocator(const rmcTypeFileParser::Arguments& arguments) {
    static const char kCrowdSlotPrefix[] = "CrowdSlot:";

    rage::fiAsciiTokenizer& tokenizer = *arguments.m_pTokenizer;
    char name[kMaxNameSize];
    tokenizer.GetToken(name, sizeof(name));
    tokenizer.GetInt();
    cmVec4 position;
    cmVec4 eulers;
    SkipName(tokenizer);
    tokenizer.GetVector3NoStage(&position.x);
    SkipName(tokenizer);
    tokenizer.GetVector3NoStage(&eulers.x);
    SkipName(tokenizer);
    tokenizer.GetToken(name, sizeof(name));

    if (strstr(name, kCrowdSlotPrefix) != nullptr) {
        CrowdSlotList*& pList = m_pCrowdSlots[atoi(name + sizeof(kCrowdSlotPrefix) - 1)];
        if (pList == nullptr) {
            pList = new CrowdSlotList;
        }

        cmMatrix34 matrix;
        cmVec4& xAxis = matrix.m_aRows[0];
        cmVec4& yAxis = matrix.m_aRows[1];
        cmVec4& zAxis = matrix.m_aRows[2];
        Matrix_FromEulersXYZ(&matrix, &eulers);
        matrix.m_aRows[3] = position;

        float turn = GetHeading(position) - GetHeading(zAxis);
        while (turn < -kPi) {
            turn += kTwoPi;
        }
        while (turn >= kPi) {
            turn -= kTwoPi;
        }
        turn = turn >= -kMaxSlotTurn ? turn : -kMaxSlotTurn;
        turn = turn >= kMaxSlotTurn ? kMaxSlotTurn : turn;
        if (turn != 0.0f) {
            xAxis = RotateAboutAxis(xAxis, turn, yAxis);
            zAxis = RotateAboutAxis(zAxis, turn, yAxis);
        }

        // Not a part of the matrix: a number from 0 to 5, which the crowd's shader gets with it.
        xAxis.w = static_cast<float>(static_cast<int>(NextSmallRandom() * kSixthRandomScale));
        if (!g_crowdMergeOption.IsSet()) {
            xAxis.w *= 0.125f;
        }
        yAxis.w = 0.0f;
        zAxis.w = 0.0f;
        matrix.m_aRows[3].w = 1.0f;

        CrowdSlot* const pSlot = new CrowdSlot;
        pSlot->m_reservedAtStart = false;
        pSlot->m_matrix = matrix;
        pList->Append(pSlot);
    }
    SkipName(tokenizer);
}
