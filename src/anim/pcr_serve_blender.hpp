/**
 * pcr_serve_blender.hpp - the serve animations of a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout.
 */
#pragma once

#include "anim/pcr_swing.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "game/data/xml_enum_types.hpp"
#include "platform/layout.h"
#include "rage/at_array.hpp"
#include "rage/const_string.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/net_callback.hpp"

#include <cstddef>
#include <cstdint>

/** One serve animation, read from XML (vtable @ 0x82028B9C). Frames count at 30 per second. */
struct pcrServeData : rage::xmlNodeStruct {
    class xmlNodeStructServeType;

    int32_t   m_serveType;               // +0x10  XML ServeType: 0 = Forehand, 1 = Backhand
    int32_t   m_releaseFrame;            // +0x14  XML ReleaseFrame: the ball leaves the hand
    int32_t   m_anticipationFrame;       // +0x18  XML AnticipationFrame
    int32_t   m_contactFrame;            // +0x1C  XML ContactFrame
    int32_t   m_blendOutFrame;           // +0x20  XML BlendOutFrame
    crAnimation* m_lowClip;                 // +0x24  XML LowAnimName or AnimName
    crAnimation* m_highClip;                // +0x28  XML HighAnimName
    atArray<pcrSwingBlend*> m_blends;  // +0x2C  mixtures of the two clips

    explicit pcrServeData(const rage::ResourceMap& map);  // @ 0x820DDB78
    ~pcrServeData() override;                     // [0]  @ 0x820DD900
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820DDA00
    void AddValues() override;               // [21] @ 0x820DDA68
    const char* GetTypeName() const override;     // [22] @ 0x820DD9F0

    /** A frame as a fraction of the clip, 0 for a clip without length. */
    float GetPhase(int32_t frame) const {
        const float length = m_lowClip->m_duration;
        return length > 0.0f ? static_cast<float>(frame) * (1.0f / 30.0f) / length : 0.0f;
    }
    /** Centre of the ball when the racket hits it, relative to the creature. @ 0x820DD978 */
    vec3 GetBallContactPosition(int32_t blend) const;
};
XML_ENUM_FIELD_TYPE(pcrServeData::xmlNodeStructServeType, g_serveTypeFieldType, 2);  // @ 0x825C9FF0, vtable @ 0x82028C00

/** Plays the serve animations (vtable @ 0x82028B0C). The functions that play them are in game/player/pong_player_recovery.cpp. */
struct pcrServeBlender : rage::datBase {
    int32_t                  m_playerIndex;      // +0x04  bit number in the mask of the messages
    pongCreature*            m_creature;         // +0x08
    atArray<pcrServeData*>   m_serves;           // +0x0C  the last one is used
    atArray<pcrServeData*>   m_alternateServes;  // +0x14  the last one is used
    atArray<pcrServeData*>   m_allServes;        // +0x1C  the entries of both lists
    pcrServeData*            m_serve;            // +0x24  the running one, null when none
    int32_t                  m_blend;            // +0x28  index in the serve's m_blends, -1 when reset
    uint8_t                  m_isWaiting;        // +0x2C  the serve may not start yet
    float                    m_startTime;        // +0x30  match time when the clip started, -1 when reset
    uint8_t                  m_paddingAfterStartTime[0x0C];  // +0x34
    vec3                     m_position;         // +0x40  of the creature
    netCallback              m_onRelease;        // +0x50  the ball leaves the hand
    netCallback              m_isLockedCallback;  // +0x60  asks whether the serve is locked, see IsLocked
    vec3                     m_motion;           // +0x70  how far the clip moved the creature
    FilteredAnimFrame        m_frame;            // +0x80
    FilteredAnimFrame        m_blendFrame;       // +0x94
    float                    m_previousPhase;    // +0xA8  before the last update
    float                    m_phase;            // +0xAC  0 to 1, 1 when the serve is over
    ConstString              m_reservedText;     // +0xB0  purpose unknown
    XmlTree                  m_tree;             // +0xB4
    xmlNode*                 m_root;             // +0xC4  parent of all serves
    int32_t                  m_fixedClip;        // +0xC8  -1 when reset
    uint32_t                 m_reservedAfterFixedClip;  // +0xCC  purpose unknown
    uint32_t                 m_fixedFrame;       // +0xD0

    explicit pcrServeBlender(const rage::ResourceMap& map);  // @ 0x820DD568
    ~pcrServeBlender() override;                             // [0] @ 0x820DCC60

    void Reset();                                            // @ 0x820DCD20
    /** Starts a serve, or lets it wait if startClip is false or the serve is locked. @ 0x820DD060 */
    void Start(const vec3* position, bool startClip, bool useAlternate);
    /** One step of the clip. The arguments are for Start, when a serve is waiting. @ 0x820DCDB8 */
    void Update(bool startClip, bool useAlternate);
    /** BlendOutFrame of the running serve as a fraction of its clip. @ 0x820DD238 */
    float GetBlendOutPhase() const;
    bool IsAnticipating() const;                             // @ 0x820DD298
    bool IsLocked() const;                                   // @ 0x820DD388
    /** Writes the running serve into the playback table. @ 0x820DD3E8 */
    void FillPlayback() const;

    /** Centre of the ball when the racket hits it, in the world. @ 0x820DD1C0 */
    vec3 GetBallContactPosition() const;
};

TT_ASSERT_OFFSET(pcrServeBlender, m_position, 0x40);
TT_ASSERT_OFFSET(pcrServeBlender, m_motion, 0x70);
TT_ASSERT_OFFSET(pcrServeBlender, m_phase, 0xAC);
TT_ASSERT_OFFSET(pcrServeBlender, m_fixedFrame, 0xD0);
