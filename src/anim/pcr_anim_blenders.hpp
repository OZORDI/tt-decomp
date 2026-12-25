/**
 * pcr_anim_blenders.hpp - full-body and face animations played on a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout.
 */
#pragma once

#include "anim/pcr_face_anim_blender.hpp"
#include "game/data/xml_data_node.hpp"
#include "game/data/xml_tree.hpp"
#include "rage/animation/anim_player.hpp"
#include "rage/at_array.hpp"
#include "rage/const_string.hpp"
#include "rage/data/dat_base.hpp"

#include <cstdint>

struct pcrJunkSwingData;
struct pongCreature;
struct gdMotionRange;
struct vec3;

/** Plays one clip on a creature (vtable @ 0x82028220). */
struct pcrEmoteBlender : rage::datBase {
    pongCreature*      m_creature;     // +0x04
    rage::crAnimPlayer m_player;       // +0x10
    int32_t            m_playerIndex;  // +0x180
    uint8_t            m_paddingAfterPlayerIndex[0x0C];  // +0x184  alignment; members of subclasses start after it

    explicit pcrEmoteBlender(const rage::ResourceMap& map);   // @ 0x820DB7E0
    ~pcrEmoteBlender() override;                              // [0]  @ 0x820CB878
    virtual void Attach(pongCreature* creature, const void* source);  // [1]  @ 0x820DB508
    virtual void SetPlayerIndex(int32_t playerIndex);         // [2]  @ 0x820CB8D0
    virtual void Reset();                                     // [3]  @ 0x820DB518
    virtual void Update();                                    // [4]  @ 0x820DB520
    virtual bool Start(const AnimClip* clip, float* outMotion, float startTime);  // [5]  @ 0x820DB620
    virtual bool IsStopped() const;                           // [6]  @ 0x820CB8D8
    virtual bool HasClip() const;                             // [7]  @ 0x820DB5F8
    virtual bool SamplePose(const AnimFrame* frame);          // [8]  @ 0x820CB908
    virtual bool GetTime(float* outTime, float* outDuration) const;  // [9]  @ 0x820DB6E8
    virtual void ApplyMotion(float* outMotion);               // [10] @ 0x820DB728
};

/** One clip that can be played after a point (vtable @ 0x8202EB64), read from XML. */
struct pcrEmoteData : xmlDataNode {
    AnimClip* m_clip = nullptr;  // +0x10  XML "AnimName"
    float     m_emotion = 0.0f;  // +0x14  XML "Emotion": above zero happy, below zero not

    pcrEmoteData() = default;
    explicit pcrEmoteData(const rage::ResourceMap& map);  // always inlined
    ~pcrEmoteData() override;                     // [0]  @ 0x820EB8E8
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820EB9E8
    void RegisterFields() override;               // [21] @ 0x820EBA30
    const char* GetTypeName() const override;     // [22] @ 0x820EB948 (was GetKey)
};

/** Creates the object for a "pcrEmoteData" element. @ 0x820EB958 */
xmlNode* pcrEmoteData_Create(xmlNode* parent, XmlTree* tree, const char* name);

/** Points on the ground that a clip passes, relative to where it starts. */
struct EmotePath {
    int32_t m_pointCount;  // +0x00
    float*  m_x;           // +0x04
    float*  m_z;           // +0x08

    explicit EmotePath(const rage::ResourceMap& map);  // @ 0x820EBB50

    /** True when every point stays in the region, starting from a creature matrix. @ 0x820EBA98 */
    bool IsInside(const float* creatureMatrix, const gdMotionRange* region) const;
};

/** Picks and plays a reaction after a point (vtable @ 0x82028C64). */
struct pcrPostPointBlender : pcrEmoteBlender {
    atArray<pcrEmoteData*>   m_emotes;       // +0x190
    atArray<EmotePath*>      m_paths;        // +0x198  one per emote
    atArray<int32_t>         m_playCounts;   // +0x1A0  one per emote
    bool                     m_startFailed;  // +0x1A8  the last Start did not start a clip
    int32_t                  m_activeEmote;  // +0x1AC
    ConstString              m_reservedText;  // +0x1B0  purpose unknown
    XmlTree                  m_tree;         // +0x1B4
    xmlNode*                 m_root;         // +0x1C4  parent of the emotes

    explicit pcrPostPointBlender(const rage::ResourceMap& map);  // @ 0x820DE1E0
    ~pcrPostPointBlender() override;                          // [0]  @ 0x820DDCB8
    void Attach(pongCreature* creature, const void* source) override;  // [1]  @ 0x820DDD78
    void Reset() override;                                    // [3]  @ 0x820DDE28
    void Update() override;                                   // [4]  @ 0x820DDE48
    bool Start(const AnimClip* clip, float* outMotion, float startTime) override;  // [5]  @ 0x820DDE60
    bool IsStopped() const override;                          // [6]  @ 0x820DDFF8
    bool HasClip() const override;                            // [7]  @ 0x820DDFB0

    /** Least played emote that suits the player's emotion and fits; -1 if none. @ 0x820DE040 */
    int32_t SelectEmote() const;
};

/**
 * Plays the swings that a player makes while he waits. A debug text of the
 * original calls it "Junk Swing Blender"; its class name is not known.
 */
struct pcrJunkSwingBlender {
    pongCreature*      m_creature;    // +0x000
    pcrJunkSwingData** m_swings;      // +0x004
    int32_t            m_swingCount;  // +0x008
    rage::crAnimPlayer m_player;      // +0x010
    FilteredAnimFrame  m_frame;       // +0x180
    int32_t            m_swingIndex;  // +0x194  the next one
    int32_t            m_playerIndex; // +0x198
    float              m_waitTime;    // +0x19C  seconds until the next clip, zero or less while one runs
    void*              m_reservedAfterWaitTime;  // +0x1A0  restored after loading, purpose unknown
    XmlTree            m_tree;        // +0x1A4
    xmlNode*           m_root;        // +0x1B4  parent of the swings

    explicit pcrJunkSwingBlender(const rage::ResourceMap& map);  // @ 0x820DCA40

    /** Runs the wait time down, then plays the clip and sends its messages. @ 0x820DC540 */
    void Update();
    /** Starts the next clip, some seconds in. False while one waits or runs. @ 0x820DC7A0 */
    bool Start(float startTime);
    /** Phase at which the movement takes over again. @ 0x820DC8E0 */
    float GetBlendOutPhase() const;
    /** How far the clip moved the creature in the last update. @ 0x820DC938 */
    vec3 GetMotion() const;

    /** Stops the clip or the waiting for it. */
    void Reset() {
        m_player.Init();
        m_waitTime = 0.0f;
    }
    bool HasWaited() const { return m_waitTime <= 0.0f; }
    bool IsStopped() const { return HasWaited() && !m_player.IsPlaying(); }
    float GetPhase() const { return HasWaited() ? m_player.m_phase : 0.0f; }
    float GetPreviousPhase() const { return HasWaited() ? m_player.m_previousPhase : 0.0f; }
};

/** Starts the face that goes with the post-point animation of a blender. @ 0x820CC490 */
bool pcrFaceAnimBlender_StartPostPoint(void* playerState);
