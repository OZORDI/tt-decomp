/**
 * pong_light_glow.hpp — The glow around the lamps of a level, from "tune/level/<level>_light_glows.xml"
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/xml_data_node.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/misc/rage_cm_types.hpp"

namespace rage { class xmlTree; }
using XmlTree = rage::xmlTree;

/** The glow of a round lamp, a picture that faces the camera. 0x40 bytes. [vtable @ 0x8206A704] */
class pongLightGlowSquare : public xmlDataNode {
public:
    ~pongLightGlowSquare() override = default;                              // [0] @ 0x82379650
    bool IsType(uint32_t typeId) const override;                            // [20] @ 0x8237C8A0
    void RegisterFields() override;                                         // [21] @ 0x8237C9A8
    const char* GetTypeName() const override { return "pongLightGlowSquare"; }      // [22] @ 0x8237C8E8

    rage::cmVec4 m_color = {1.0f, 1.0f, 1.0f, 1.0f};    // +0x10  "m_color", red, green, blue, alpha
    rage::cmVec4 m_pos = {};                            // +0x20  "m_pos"
    float        m_size = 1.0f;                         // +0x30  "m_size", half of the width
    /** Number of the piece of the level that has the lamp, from 1 on; 0 is taken for 1. */
    int32_t      m_levelPieceAttachment = 0;            // +0x34  "m_levelPieceAttachment"
};

/** The glow of a tube, between its two ends. 0x50 bytes. [vtable @ 0x8206A69C] */
class pongLightGlowCapsule : public xmlDataNode {
public:
    ~pongLightGlowCapsule() override = default;                             // [0] @ 0x823795F0
    bool IsType(uint32_t typeId) const override;                            // [20] @ 0x8237CA50
    void RegisterFields() override;                                         // [21] @ 0x8237CB68
    const char* GetTypeName() const override { return "pongLightGlowCapsule"; }     // [22] @ 0x8237CA98

    /** Turned around its axis to the camera. @ 0x8237CC38 */
    void Draw() const;

    rage::cmVec4 m_color = {1.0f, 1.0f, 1.0f, 1.0f};    // +0x10  "m_color"
    rage::cmVec4 m_posA = {};                           // +0x20  "m_posA"
    rage::cmVec4 m_posB = {1.0f, 0.0f, 0.0f, 0.0f};     // +0x30  "m_posB"
    float        m_size = 1.0f;                         // +0x40  "m_size", half of the width
    int32_t      m_levelPieceAttachment = 0;            // +0x44  "m_levelPieceAttachment"
};

/** First base of pongLightGlowMgr. [vtable @ 0x820276C4] */
class pongLightGlowMgrBase {
public:
    virtual ~pongLightGlowMgrBase() {}
};

/** 0x120 bytes. The names of the classes are from the type information. [vtable @ 0x8206A768] */
class pongLightGlowMgr : public pongLightGlowMgrBase {
public:
    static constexpr int kMaxGlowCount = 32;    // of each kind in a level; not checked

    pongLightGlowMgr();
    ~pongLightGlowMgr() override;               // [0] @ 0x8237D060

    static void Create();                       // @ 0x8237D0D8
    /** Reads the files of all levels. @ 0x8237D1C8 */
    void LoadGlows();
    /** Selects the glows of a level. @ 0x8237D450 */
    void SetLevel(int level);
    /** Draws the glows above the floor, or those below it. @ 0x8237D528 */
    void Draw(bool isBelowFloor);

    grcTexture* m_pSquareTexture;               // +0x04
    grcTexture* m_pCapsuleTexture;              // +0x08
    bool        m_bEnabled = true;              // +0x0C  set by the game states, Draw does not look at it
    /** Bit n: piece n of the level is seen. Written by lvlLevel::UpdateVisiblePieces. */
    uint32_t    m_visiblePieces = 0xFFFFFFFF;   // +0x10
    XmlTree**   m_ppFiles = nullptr;            // +0x14  one for each level
    int32_t     m_squareCount = 0;              // +0x18
    const pongLightGlowSquare*  m_pSquares[kMaxGlowCount];      // +0x1C
    int32_t     m_capsuleCount = 0;             // +0x9C
    const pongLightGlowCapsule* m_pCapsules[kMaxGlowCount];     // +0xA0

private:
    void LoadLevel(XmlTree* pTree, const char* pLevelName);     // @ 0x8237D3C0
};

extern pongLightGlowMgr* g_pLightGlowMgr;       // @ 0x82606688
