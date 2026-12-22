/**
 * frag_type.hpp - rage::fragType, as far as its text loader is decompiled
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A fragType (vtable @ 0x82032CA4) describes how a breakable or articulated
 * object is put together. Its constructor registers one handler per keyword
 * at 0x82119398; the field names below are those keywords.
 */
#pragma once

#include <cstdint>

/** A bone or part of the object; only the name is used here. */
struct fragTypeChild {
    uint8_t m_pad00[0x1D];  // +0x00
    char    m_name[1];      // +0x1D  zero terminated, length not known
};

/** What a keyword handler is given. */
struct fragParseNode {
    void* m_unk00;   // +0x00
    void* m_reader;  // +0x04  rage::fiAsciiTokenizer
};

struct fragType {
    enum Flags : uint8_t {
        kUnkBit2 = 1 << 2,                 // tested by HasFlagBit2
        kCloneBoundPartsInCache = 1 << 3,
    };

    void*           m_vtable;              // +0x000
    uint8_t         m_pad004[0x1C];        // +0x004
    float           m_rootCGOffset[4];     // +0x020
    uint8_t         m_pad030[0x10];        // +0x030
    float           m_dampingLinearC[4];   // +0x040
    float           m_dampingLinearV[4];   // +0x050
    float           m_dampingLinearV2[4];  // +0x060
    float           m_dampingAngularC[4];  // +0x070
    float           m_dampingAngularV[4];  // +0x080
    float           m_dampingAngularV2[4];  // +0x090
    uint8_t         m_pad0A0[0x10];        // +0x0A0
    fragTypeChild** m_children;            // +0x0B0
    uint8_t         m_pad0B4[0x1C];        // +0x0B4
    uint8_t*        m_selfCollisionA;      // +0x0D0  child index of each pair
    uint8_t*        m_selfCollisionB;      // +0x0D4
    uint8_t         m_pad0D8[0xD0];        // +0x0D8
    uint8_t         m_selfCollisionCount;  // +0x1A8
    uint8_t         m_unk1A9;              // +0x1A9
    uint8_t         m_childCount;          // +0x1AA
    uint8_t         m_unk1AB;              // +0x1AB  number of bits checked by pongCreatureInst_7BD8_h
    uint8_t         m_unk1AC;              // +0x1AC
    uint8_t         m_damageRegions;       // +0x1AD
    uint8_t         m_unk1AE;              // +0x1AE
    uint8_t         m_flags;               // +0x1AF
    uint8_t         m_pad1B0[0x0D];        // +0x1B0
    uint8_t         m_becomeRope;          // +0x1BD
    uint8_t         m_artAssetID;          // +0x1BE
    uint8_t         m_attachBottomEnd;     // +0x1BF

    // Keyword handlers
    void ParseDamageRegions(fragParseNode* node);          // @ 0x82118E70
    void ParseBecomeRope(fragParseNode* node);             // @ 0x82118EB0
    void ParseCloneBoundPartsInCache(fragParseNode* node);  // @ 0x82118F00
    void ParseAttachBottomEnd(fragParseNode* node);        // @ 0x82118F70
    void ParseRootCGOffset(fragParseNode* node);           // @ 0x82118FC0
    void ParseDampingLinearC(fragParseNode* node);         // @ 0x82118FE0
    void ParseDampingLinearV(fragParseNode* node);         // @ 0x82119000
    void ParseDampingLinearV2(fragParseNode* node);        // @ 0x82119020
    void ParseDampingAngularC(fragParseNode* node);        // @ 0x82119040
    void ParseDampingAngularV(fragParseNode* node);        // @ 0x82119060
    void ParseDampingAngularV2(fragParseNode* node);       // @ 0x82119080
    void ParseSelfCollision(fragParseNode* node);          // @ 0x821190F8
    void ParseArtAssetID(fragParseNode* node);             // @ 0x82119180

    void SetSelfCollisionPair(int index, const char* nameA, const char* nameB);  // @ 0x82118C58
    bool HasFlagBit2() const;                              // @ 0x820C5378
};

/** One bit per child, held behind two pointers at +0x1D0 of its owner. */
struct fragChildBits {
    uint8_t          m_pad000[0x1D0];  // +0x000
    const uint32_t** m_words;          // +0x1D0
};

/** True if more than one of the first type->m_unk1AB bits is clear. @ 0x82127BD8 */
bool pongCreatureInst_7BD8_h(const fragChildBits* owner, const fragType* type);
