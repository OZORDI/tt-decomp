/**
 * frag_type_load.cpp — functions for the entities of the section "fragments" in
 * the *.type file of a breakable object
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * TODO: fragType_Load @ 0x82119398 (size 0x2168), which registers them, reads the
 * file and builds the rest of the type, is not decompiled yet.
 */
#include "frag_type_child.hpp"

#include "frag_cache_internal.hpp"
#include "ph_tokenizer.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0  prints in debug builds
extern "C" int _stricmp(const char* a, const char* b);  // @ 0x82433A40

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

}  // namespace rage
