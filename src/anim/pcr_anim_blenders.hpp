/**
 * pcr_anim_blenders.hpp - full-body and face animations played on a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout.
 */
#pragma once

#include "game/data/xml_data_node.hpp"
#include "game/data/xml_tree.hpp"
#include "rage/animation/anim_player.hpp"

#include <cstdint>

struct pongCreature;
struct CourtRegion;

/** Plays one clip on a creature (vtable @ 0x82028220). */
struct pcrEmoteBlender {
    pongCreature* m_creature = nullptr;  // +0x04
    AnimPlayer    m_player = {};         // +0x10
    int32_t       m_playerIndex = 0;     // +0x180

    virtual ~pcrEmoteBlender();                               // [0]  @ 0x820CB878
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

    ~pcrEmoteData() override;                     // [0]  @ 0x820EB8E8
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820EB9E8
    void RegisterFields() override;               // [21] @ 0x820EBA30
    const char* GetTypeName() const override;     // [22] @ 0x820EB948 (was GetKey)
};

/** Creates the object for a "pcrEmoteData" element. @ 0x820EB958 */
xmlDataNode* pcrEmoteData_Create();

/** Points on the ground that a clip passes, relative to where it starts. */
struct EmotePath {
    int32_t m_pointCount;  // +0x00
    float*  m_x;           // +0x04
    float*  m_z;           // +0x08

    /** True when every point stays in the region, starting from a creature matrix. @ 0x820EBA98 */
    bool IsInside(const float* creatureMatrix, const CourtRegion* region) const;
};

/** Array with 16-bit sizes, as rage::atArray stores it. */
template <class T> struct AnimArray {
    T*       m_data = nullptr;
    uint16_t m_count = 0;
    uint16_t m_capacity = 0;

    /** Sets the number of entries; an array that has none yet is allocated. @ 0x8240A250 */
    void SetCount(uint32_t count) {
        if (m_capacity == 0) {
            m_capacity = static_cast<uint16_t>(count);
            m_data = count != 0 ? new T[count] : nullptr;
        }
        m_count = static_cast<uint16_t>(count);
    }
};

/** Picks and plays a reaction after a point (vtable @ 0x82028C64). */
struct pcrPostPointBlender : pcrEmoteBlender {
    AnimArray<pcrEmoteData*> m_emotes;       // +0x190
    AnimArray<EmotePath*>    m_paths;        // +0x198  one per emote
    AnimArray<int32_t>       m_playCounts;   // +0x1A0  one per emote
    bool                     m_startFailed = false;  // +0x1A8  the last Start did not start a clip
    int32_t                  m_activeEmote = -1;     // +0x1AC
    void*                    m_unk1B0 = nullptr;     // +0x1B0
    XmlTree                  m_tree = {};    // +0x1B4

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
 * Plays face animations (vtable @ 0x820276D0). Only the members used by
 * pcrFaceAnimBlender_StartPostPoint are known. The destructor, 0x820C0C50
 * with body 0x820C1188, is not decompiled.
 */
struct pcrFaceAnimBlender {
    struct FaceClipState {
        uint8_t     m_pad00[0x14];  // +0x00
        float       m_unk14;        // +0x14
        const char* m_name;         // +0x18
    };

    void**         m_vtable;        // +0x00
    uint8_t        m_unk04;         // +0x04  0: no face animation is started
    uint8_t        m_pad05[0x3F];   // +0x05
    FaceClipState* m_active;        // +0x44
    uint8_t        m_pad48[0x68];   // +0x48
    struct {
        void**   m_buckets;
        uint16_t m_bucketCount;
        uint16_t m_entryCount;
    }              m_postPointClips;  // +0xB0  body clip name to FaceClipState*
};

/** Starts the post-point animation of a player state and the matching face. @ 0x820CC490 */
bool pcrFaceAnimBlender_StartPostPoint(void* playerState);
