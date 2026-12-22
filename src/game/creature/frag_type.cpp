/**
 * frag_type.cpp - text loader of rage::fragType
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The handlers for "group" (0x82118E00), "child" (0x82118DB8) and
 * "selfCollisionCount" (0x821190A0) are not decompiled.
 */

#include "frag_type.hpp"
#include "creature_internal.hpp"

extern "C" int _stricmp(const char* a, const char* b);  // @ 0x82433A40

namespace {

/** Slot 1 of the tokenizer: reads the next word, up to size - 1 characters. */
void ReadWord(const fragParseNode* node, char* word, int size) {
    void** vtable = *(void***)node->m_reader;
    ((int (*)(void*, char*, int))vtable[1])(node->m_reader, word, size);
}

/** Slot 4 of the tokenizer. */
int ReadInt(const fragParseNode* node) {
    void** vtable = *(void***)node->m_reader;
    return ((int (*)(void*))vtable[4])(node->m_reader);
}

/** Slot 9 of the tokenizer: reads three numbers. */
void ReadVector3(const fragParseNode* node, float* vector) {
    void** vtable = *(void***)node->m_reader;
    ((void (*)(void*, float*))vtable[9])(node->m_reader, vector);
}

constexpr int kNameBufferSize = 39;

}  // namespace

/** fragType::ParseDamageRegions @ 0x82118E70 | size: 0x40 */
void fragType::ParseDamageRegions(fragParseNode* node) {
    m_damageRegions = (uint8_t)ReadInt(node);
}

/** fragType::ParseBecomeRope @ 0x82118EB0 | size: 0x50 */
void fragType::ParseBecomeRope(fragParseNode* node) {
    m_becomeRope = ReadInt(node) != 0;
}

/** fragType::ParseCloneBoundPartsInCache @ 0x82118F00 | size: 0x70 */
void fragType::ParseCloneBoundPartsInCache(fragParseNode* node) {
    if (ReadInt(node)) {
        m_flags |= kCloneBoundPartsInCache;
    } else {
        m_flags &= (uint8_t)~kCloneBoundPartsInCache;
    }
}

/** fragType::ParseAttachBottomEnd @ 0x82118F70 | size: 0x50 */
void fragType::ParseAttachBottomEnd(fragParseNode* node) {
    m_attachBottomEnd = ReadInt(node) != 0;
}

/** fragType::ParseRootCGOffset @ 0x82118FC0 | size: 0x1C */
void fragType::ParseRootCGOffset(fragParseNode* node) {
    ReadVector3(node, m_rootCGOffset);
}

/** fragType::ParseDampingLinearC @ 0x82118FE0 | size: 0x1C */
void fragType::ParseDampingLinearC(fragParseNode* node) {
    ReadVector3(node, m_dampingLinearC);
}

/** fragType::ParseDampingLinearV @ 0x82119000 | size: 0x1C */
void fragType::ParseDampingLinearV(fragParseNode* node) {
    ReadVector3(node, m_dampingLinearV);
}

/** fragType::ParseDampingLinearV2 @ 0x82119020 | size: 0x1C */
void fragType::ParseDampingLinearV2(fragParseNode* node) {
    ReadVector3(node, m_dampingLinearV2);
}

/** fragType::ParseDampingAngularC @ 0x82119040 | size: 0x1C */
void fragType::ParseDampingAngularC(fragParseNode* node) {
    ReadVector3(node, m_dampingAngularC);
}

/** fragType::ParseDampingAngularV @ 0x82119060 | size: 0x1C */
void fragType::ParseDampingAngularV(fragParseNode* node) {
    ReadVector3(node, m_dampingAngularV);
}

/** fragType::ParseDampingAngularV2 @ 0x82119080 | size: 0x1C */
void fragType::ParseDampingAngularV2(fragParseNode* node) {
    ReadVector3(node, m_dampingAngularV2);
}

/** fragType::ParseArtAssetID @ 0x82119180 | size: 0x40 */
void fragType::ParseArtAssetID(fragParseNode* node) {
    m_artAssetID = (uint8_t)ReadInt(node);
}

/** fragType::ParseSelfCollision @ 0x821190F8 | size: 0x88 */
void fragType::ParseSelfCollision(fragParseNode* node) {
    char nameA[48];
    char nameB[48];
    ReadWord(node, nameA, kNameBufferSize);
    ReadWord(node, nameB, kNameBufferSize);

    const int index = m_selfCollisionCount;
    m_selfCollisionCount++;
    SetSelfCollisionPair(index, nameA, nameB);
}

/**
 * fragType::SetSelfCollisionPair @ 0x82118C58 | size: 0xD4
 *
 * Looks up both children by name, ignoring case; the last match counts. A
 * child that matches the first name is not compared with the second.
 */
void fragType::SetSelfCollisionPair(int index, const char* nameA, const char* nameB) {
    int childA = -1;
    int childB = -1;
    for (int i = 0; i < m_childCount; i++) {
        if (_stricmp(m_children[i]->m_name, nameA) == 0) {
            childA = i;
        } else if (_stricmp(m_children[i]->m_name, nameB) == 0) {
            childB = i;
        }
    }

    if (childA == -1 || childB == -1) {
        nop_8240E6D0("Can't find self collision pair %s, %s", nameA, nameB);
        return;
    }
    m_selfCollisionA[index] = (uint8_t)childA;
    m_selfCollisionB[index] = (uint8_t)childB;
}

/** fragType::HasFlagBit2 @ 0x820C5378 | size: 0x20 */
bool fragType::HasFlagBit2() const {
    return (m_flags & kUnkBit2) != 0;
}

/** pongCreatureInst_7BD8_h @ 0x82127BD8 | size: 0x6C */
bool pongCreatureInst_7BD8_h(const fragChildBits* owner, const fragType* type) {
    int found = 0;
    for (int i = 0; i < type->m_unk1AB; i++) {
        if (!((*owner->m_words)[i / 32] & (1u << (i % 32)))) {
            if (found > 0) {
                return true;
            }
            found++;
        }
    }
    return false;
}
