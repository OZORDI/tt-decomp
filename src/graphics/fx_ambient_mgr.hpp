/**
 * fx_ambient_mgr.hpp — fxAmbientMgr, the bystanders and the audience of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/xml_data_node.hpp"
#include "game/match/pong_context.hpp"
#include "graphics/fx_ambient.hpp"
#include "graphics/fx_crowd.hpp"
#include "graphics/fx_lvl_anim.hpp"

struct gdLevelData;

// ── Bystanders of the characters ────────────────────────────────────────────

/** A bystander that belongs to one of the two characters. The class of the original is not known. */
class fxCharacterAmbient : public fxAmbientBase, public pongRenderable {
public:
    const char*         m_pName;            // +0x14
    uint8_t             m_unk18[0x58];      // +0x18
    bool                m_isShown;          // +0x70
    uint8_t             m_unk71[0x63];      // +0x71
    bool                m_isOnPosZSide;     // +0xD4  as his player
    fxCharacterAmbient* m_pNext;            // +0xD8
};

// ── Manager ─────────────────────────────────────────────────────────────────

/**
 * fxAmbientMgr — vtables @ 0x8206A8FC and, for the messages, 0x8206A980, 0x60 bytes
 *
 * A node of the scene that the game data names. It loads the bystanders and
 * the audience of a level and moves and draws them. They are parts of the
 * buffers and thus never freed on their own.
 */
class fxAmbientMgr : public xmlDataNode, public pongMessageSink {
public:
    /** Expanded inline in CreateObject. */
    fxAmbientMgr();
    static fxAmbientMgr* CreateObject();                    //      @ 0x8237DB58

    ~fxAmbientMgr() override;                               // [0]  @ 0x8237DC60; through pongMessageSink 0x8237EEF0
    bool IsType(uint32_t typeId) const override;            // [20] @ 0x8237DB10
    void RegisterFields() override;                         // [21] @ 0x8237E490
    const char* GetTypeName() const override { return "fxAmbientMgr"; }     // [22] @ 0x8237DB48
    virtual void Initialize();                              // [23] @ 0x8237DCE8
    virtual void Terminate();                               // [24] @ 0x8237DE60
    virtual void Reset();                                   // [25] @ 0x8237DF88
    virtual void Update();                                  // [27] @ 0x8237E128
    virtual void Draw();                                    // [29] @ 0x8237E3A0

    void OnMessage(const pongMessage* pMessage) override;   // [1] of the second vtable  @ 0x8237E518

    /** Loads what belongs to the level of the match, unless it is there. @ 0x8237E630 */
    void LoadLevel();
    /** Loads the bystanders of one level after another. @ 0x8237E788 */
    void LoadAllAmbients();
    /** Chooses the audience and connects the bystanders with their places. @ 0x8237EAF8 */
    void PrepareMatch();

    /** Lets a bystander of the level play an animation. False if there is none. @ 0x8237E8E8 */
    bool PlayAnimation(const char* pName, const char* pAnimation, bool isImmediate);
    /** Starts an animation of a part of the level again. False if there is none. @ 0x8237E810 */
    bool RestartLevelAnimation(const char* pAnimation);
    /** Shows or hides all bystanders. With the option -noambients that does nothing, unless isForced. @ 0x8237E958 */
    void ShowAll(bool isShown, bool isForced);

    fxAmbient*          m_pAmbients = nullptr;              // +0x14  list
    fxCrowdManager*     m_pCrowd = nullptr;                 // +0x18
    fxLvlAnimSet*       m_pLevelAnimations = nullptr;       // +0x1C  belongs to the level
    fxCharacterAmbient* m_pCharacterAmbients[2] = {};       // +0x20  lists, by player
    int32_t             m_level = -1;                       // +0x28  the loaded one
    float               m_ambientBufferSize = 0.0f;         // +0x2C  "LvlAmbBufferSize", in MB
    void*               m_pAmbientBuffer = nullptr;         // +0x30
    int32_t             m_ambientVersion;                   // +0x34  of the resource file
    float               m_crowdBufferSize = 0.0f;           // +0x38  "CrowdAmbBufferSize"
    void*               m_pCrowdBuffer = nullptr;           // +0x3C
    int32_t             m_crowdVersion;                     // +0x40
    float               m_characterBufferSize = 0.0f;       // +0x44  "AmbientBufferSize"
    void*               m_pCharacterBuffer = nullptr;       // +0x48  only if the size is not 0
    uint32_t            m_unk4C[4] = {};                    // +0x4C
    uint32_t            m_visiblePieces = ~0u;               // +0x5C  of the level, a bit for each

    void LoadCrowd(const gdLevelData& level);               // @ 0x8237ED28

private:
    /** Lets the judge point to the side of the player who gets a point. @ 0x8237EBC8 */
    void ShowPoint(const pongMessage* pMessage);
    void LoadAmbients(const gdLevelData& level);            // @ 0x8237E9F0
};

extern void* g_pAmbientMgr;     // @ 0x8260668C  fxAmbientMgr

inline fxAmbientMgr* GetAmbientManager() {
    return static_cast<fxAmbientMgr*>(g_pAmbientMgr);
}
