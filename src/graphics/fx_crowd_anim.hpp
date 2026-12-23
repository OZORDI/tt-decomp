/**
 * fx_crowd_anim.hpp — the animations of the audience
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/xml_data_node.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/at_queue.hpp"

/** What the audience does. Number 10 is not used, and what those behind it are is not known. */
enum fxCrowdMood : int32_t {
    kCrowdNone = -1,
    kCrowdIdle = 0,
    kCrowdClapSmall = 1,
    kCrowdClapMedium = 2,
    kCrowdClapLarge = 3,
    kCrowdCheerSmall = 4,
    kCrowdCheerMedium = 5,
    kCrowdCheerLarge = 6,
    kCrowdNegativeSmall = 7,
    kCrowdNegativeMedium = 8,
    kCrowdNegativeLarge = 9,
    kCrowdUnused = 10,
    kCrowdMoodCount = 18,
};

/** fxCrowdAnim — an animation in up to three clips [vtable @ 0x8206AFBC], 0x40 bytes */
struct fxCrowdAnim : xmlDataNode {
    /** What is played one after another. An idle animation begins with the loop. */
    enum Part : int32_t { kIn = 0, kLoop = 1, kOut = 2, kPartCount = 3 };

    fxCrowdAnim() = default;
    /** For an object in a resource file. @ 0x823870E8 */
    explicit fxCrowdAnim(const rage::ResourceMap& map);
    ~fxCrowdAnim() override;                        // [0]  @ 0x82387098, body @ 0x82387248

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82387040
    void RegisterFields() override;                 // [21] @ 0x823872F0
    const char* GetTypeName() const override;       // [22] @ 0x82387088

    bool IsIdle() const { return m_type == kCrowdIdle + 1; }
    Part GetFirstPart() const { return IsIdle() || m_type == kCrowdUnused + 1 ? kLoop : kIn; }
    bool IsOneShot() const { return m_oneShot == 1; }

    char*     m_pName = nullptr;            // +0x10  "AnimName"
    int32_t   m_type = 0;                   // +0x14  "Type"  an fxCrowdMood + 1
    int32_t   m_series = 0;                 // +0x18  "Series"  from 1; of the spectators that use it
    int32_t   m_oneShot = 0;                // +0x1C  "OneShot"  1 = followed by an idle animation, and never dropped
    float     m_delayTime = 0.0f;           // +0x20  "DelayTime"  seconds, multiplied by a random number of the range
    float     m_blendIn = 0.0f;             // +0x24  "BlendIn"  part of the clip
    float     m_blendOut = 0.0f;            // +0x28  "BlendOut"
    float     m_randomRange[2] = {};        // +0x2C  "RandomRange"  also of the speed
    AnimClip* m_pClips[kPartCount] = {};    // +0x34  owned
};
static_assert(sizeof(void*) != 4 || sizeof(fxCrowdAnim) == 0x40, "fxCrowdAnim");

/** Plays the animations of a spectator one after another. The class of the original is not known. 0x40 bytes. */
struct fxCrowdPlayer {
    /** For an object in a resource file. Begins without an animation. @ 0x82386918 */
    explicit fxCrowdPlayer(const rage::ResourceMap& map);
    fxCrowdPlayer(const fxCrowdPlayer&) = delete;
    fxCrowdPlayer& operator=(const fxCrowdPlayer&) = delete;
    /** Expanded inline in the original. */
    ~fxCrowdPlayer() {
        delete m_pFrame;
        m_pFrame = nullptr;
        delete m_pNextFrame;
        m_pNextFrame = nullptr;
    }

    /** Computes the pose, and starts what is queued. @ 0x82386A20 */
    void Update();
    /** Adds an animation, instead of the first one that waits. One that is played once is not replaced. @ 0x82386F38 */
    void Queue(const fxCrowdAnim* pAnim);

    const fxCrowdAnim* m_pCurrent = nullptr;    // +0x00
    const fxCrowdAnim* m_pNext = nullptr;       // +0x04  while the current one fades into it
    bool        m_isEnding = false;             // +0x08  the current one goes on to its last part
    float       m_phase = 0.0f;                 // +0x0C  0 to 1
    float       m_nextPhase = 0.0f;             // +0x10
    float       m_speed = 1.0f;                 // +0x14
    float       m_weight;                       // +0x18  of the next one
    float       m_delay = 0.0f;                 // +0x1C  until the next one begins
    int32_t     m_part = fxCrowdAnim::kIn;      // +0x20  fxCrowdAnim::Part
    atQueue<const fxCrowdAnim*, 2> m_queue;     // +0x24
    AnimFrame*  m_pFrame;                       // +0x38  the pose; owned
    AnimFrame*  m_pNextFrame;                   // +0x3C  owned

private:
    /** @ 0x82386E50 */
    void AdvancePhase(float& phase, const fxCrowdAnim* pAnim, bool isCurrent);
};
static_assert(sizeof(void*) != 4 || sizeof(fxCrowdPlayer) == 0x40, "fxCrowdPlayer");
