/**
 * fx_lvl_anim.hpp — the animations that the parts of a level play by themselves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/pong_drawable.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/data/resource_map.hpp"

namespace rage {
class fiBaseTokenizer;
}

/** fxLvlAnimData — how an animation is played. Vtable 0x8206AA64, 0x14 bytes. */
struct fxLvlAnimData {
    fxLvlAnimData() = default;
    /** For an object in a resource file. Expanded inline in the original. */
    explicit fxLvlAnimData(const rage::ResourceMap& map) :
        m_pName(m_pName), m_playCount(m_playCount), m_hasRandomPause(m_hasRandomPause), m_pause(m_pause) {
        rage::Relocate(m_pName, map);
    }
    fxLvlAnimData(const fxLvlAnimData&) = delete;
    fxLvlAnimData& operator=(const fxLvlAnimData&) = delete;

    virtual ~fxLvlAnimData();                                   // [0] @ 0x8237EEF8
    /** Reads the name, and three numbers that each come after a word. */
    virtual void Load(rage::fiBaseTokenizer& tokenizer);       // [1] @ 0x8237EF58

    char*   m_pName = nullptr;          // +0x04  owned
    int32_t m_playCount = 0;            // +0x08  0 or less = for ever
    bool    m_hasRandomPause = false;   // +0x0C  the pause is a random part of m_pause
    float   m_pause = 0.0f;             // +0x10  seconds between two runs; negative = only one run
};

/** One playing animation. The name of the class is not known. 0x28 bytes. */
struct fxLvlAnim {
    enum State : uint32_t {
        kPausing = 0,
        kPlaying = 1,
        kStopped = 2,
    };

    /** For an object in a resource file; the animation does not play yet. @ 0x8237F2B0 */
    explicit fxLvlAnim(const rage::ResourceMap& map);
    fxLvlAnim(const fxLvlAnim&) = delete;
    fxLvlAnim& operator=(const fxLvlAnim&) = delete;
    /** Also deletes the rest of the list. @ 0x8237F380 (with the release of the memory) */
    ~fxLvlAnim();

    void Update();                      // @ 0x8237F3E0
    /** Goes on after the pause, at once if there is none, or never. @ 0x8237F530 */
    void Restart();

    pongDrawable::Animation* m_pAnimation;    // +0x00  belongs to the drawable
    fxLvlAnimData            m_data;          // +0x04
    uint32_t                 m_state;         // +0x18  State
    float                    m_timeToWait;    // +0x1C
    int32_t                  m_runCount;      // +0x20
    fxLvlAnim*               m_pNext;         // +0x24
};

/** fxLvlAnimSet — vtable 0x8206B088, 8 bytes. */
struct fxLvlAnimSet : rage::datBase {
    /** For an object in a resource file. Expanded inline in the original. */
    explicit fxLvlAnimSet(const rage::ResourceMap& map);
    fxLvlAnimSet(const fxLvlAnimSet&) = delete;
    fxLvlAnimSet& operator=(const fxLvlAnimSet&) = delete;
    ~fxLvlAnimSet() override;           // [0] @ 0x82387418

    void Clear();                       // @ 0x82387480

    fxLvlAnim* m_pFirst;                // +0x04
};
