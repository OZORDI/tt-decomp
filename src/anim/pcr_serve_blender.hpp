/**
 * pcr_serve_blender.hpp - the serve animations of a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout.
 */
#pragma once

#include "anim/pcr_swing.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "rage/data/resource_map.hpp"

#include <cstdint>

/** One serve animation, read from XML (vtable @ 0x82028B9C). Frames count at 30 per second. */
struct pcrServeData : xmlDataNode {
    int32_t   m_serveType;               // +0x10  XML ServeType: 0 = Forehand, 1 = Backhand
    int32_t   m_releaseFrame;            // +0x14  XML ReleaseFrame: the ball leaves the hand
    int32_t   m_anticipationFrame;       // +0x18  XML AnticipationFrame
    int32_t   m_contactFrame;            // +0x1C  XML ContactFrame
    int32_t   m_blendOutFrame;           // +0x20  XML BlendOutFrame
    AnimClip* m_lowClip;                 // +0x24  XML LowAnimName or AnimName
    AnimClip* m_highClip;                // +0x28  XML HighAnimName
    AnimArray<pcrSwingBlend*> m_blends;  // +0x2C  mixtures of the two clips

    explicit pcrServeData(const rage::ResourceMap& map);  // @ 0x820DDB78
    ~pcrServeData() override;                     // [0]  @ 0x820DD900
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820DDA00
    void RegisterFields() override;               // [21] @ 0x820DDA68
    const char* GetTypeName() const override;     // [22] @ 0x820DD9F0

    /** Centre of the ball when the racket hits it, relative to the creature. @ 0x820DD978 */
    vec3 GetBallContactPosition(int32_t blend) const;
};

/** A list that frees its entries' memory, but not the objects they point at. */
template <class T> struct ServeList : AnimArray<T> {
    using AnimArray<T>::AnimArray;
    ~ServeList();
};

/** Memory that is freed with its owner. */
struct ServeMemory {
    void* m_data;
    ~ServeMemory();
};

/**
 * Plays the serve animations (vtable @ 0x82028B0C). The code that runs a serve
 * sees the same object as a pongRecoveryState.
 */
struct pcrServeBlender : pcrBlenderBase {
    int32_t                  m_playerIndex;      // +0x04
    pongCreature*            m_creature;         // +0x08
    ServeList<pcrServeData*> m_serves;           // +0x0C  the last one is used
    ServeList<pcrServeData*> m_alternateServes;  // +0x14  the last one is used
    ServeList<pcrServeData*> m_allServes;        // +0x1C  the entries of both lists
    pcrServeData*            m_serve;            // +0x24  the running one
    int32_t                  m_blend;            // +0x28  index in the serve's m_blends
    uint8_t                  m_unk2C[0x14];      // +0x2C
    vec3                     m_position;         // +0x40  of the creature
    vec3                     m_unk50;            // +0x50
    vec3                     m_unk60;            // +0x60
    uint8_t                  m_unk70[0x10];      // +0x70
    FilteredAnimFrame        m_frame;            // +0x80
    FilteredAnimFrame        m_blendFrame;       // +0x94
    uint8_t                  m_unkA8[8];         // +0xA8
    ServeMemory              m_unkB0;            // +0xB0
    XmlTree                  m_tree;             // +0xB4
    xmlNode*                 m_root;             // +0xC4  parent of all serves
    int32_t                  m_unkC8;            // +0xC8
    uint32_t                 m_unkCC;            // +0xCC
    uint32_t                 m_unkD0;            // +0xD0

    explicit pcrServeBlender(const rage::ResourceMap& map);  // @ 0x820DD568
    ~pcrServeBlender() override;                             // [0] @ 0x820DCC60

    /** Centre of the ball when the racket hits it, in the world. @ 0x820DD1C0 */
    vec3 GetBallContactPosition() const;
};
