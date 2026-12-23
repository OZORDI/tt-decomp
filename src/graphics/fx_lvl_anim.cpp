/**
 * fx_lvl_anim.cpp — the animations that the parts of a level play by themselves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "fx_lvl_anim.hpp"

#include <cstring>

#include "anim/clip_player.hpp"
#include "game/camera/replay_data.hpp"
#include "game/random_order.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/fiAsciiTokenizer.hpp"

extern gdReplayMgr* g_pReplayMgr;                       // @ 0x8271A2EC
extern "C" float g_cm_frameTime;                        // @ 0x825CAEC0
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, empty in the shipped game

// ── fxLvlAnimData ───────────────────────────────────────────────────────────

fxLvlAnimData::fxLvlAnimData(const rage::ResourceMap& map) :
    m_pName(m_pName), m_playCount(m_playCount), m_hasRandomPause(m_hasRandomPause), m_pause(m_pause) {
    rage::Relocate(m_pName, map);
}

/** fxLvlAnimData::~fxLvlAnimData @ 0x8237EEF8 | size: 0x5C */
fxLvlAnimData::~fxLvlAnimData() {
    delete[] m_pName;
}

/** fxLvlAnimData::Load @ 0x8237EF58 | size: 0x188 */
void fxLvlAnimData::Load(rage::fiAsciiTokenizer& tokenizer) {
    char word[64] = {};
    char name[32];
    tokenizer.GetToken(word, sizeof(word));
    tokenizer.GetToken(name, sizeof(name));
    m_pName = new char[std::strlen(name) + 1];
    std::strcpy(m_pName, name);

    word[0] = '\0';
    tokenizer.GetToken(word, sizeof(word));
    m_playCount = tokenizer.GetInt();

    word[0] = '\0';
    tokenizer.GetToken(word, sizeof(word));
    m_hasRandomPause = tokenizer.GetInt() > 0;

    word[0] = '\0';
    tokenizer.GetToken(word, sizeof(word));
    m_pause = tokenizer.GetFloat();
}

// ── fxLvlAnim ───────────────────────────────────────────────────────────────

/** fxLvlAnim::fxLvlAnim @ 0x8237F2B0 | size: 0xCC (was game_F2B0) */
fxLvlAnim::fxLvlAnim(const rage::ResourceMap& map) :
    m_pAnimation(m_pAnimation), m_data(map), m_state(kStopped), m_timeToWait(0.0f), m_runCount(0), m_pNext(m_pNext) {
    rage::Relocate(m_pAnimation, map);
    rage::RelocateObject(m_pNext, map);     // a function of its own, 0x823807A0 (was game_07A0_h), in the original
}

fxLvlAnim::~fxLvlAnim() {
    delete m_pNext;
}

/** fxLvlAnim::Update @ 0x8237F3E0 | size: 0x150 (was atSingleton_F3E0_h) */
void fxLvlAnim::Update() {
    const float speed = g_pReplayMgr->m_state == gdReplayMgr::kPlaying ? util_CBD0(g_pReplayMgr) : 1.0f;

    if (m_state == kPausing) {
        m_timeToWait -= g_cm_frameTime * speed;
        if (m_timeToWait <= 0.0f) {
            m_timeToWait = 0.0f;
            m_state = kPlaying;
        }
        return;
    }
    if (m_state != kPlaying) {
        return;
    }
    if (m_pAnimation == nullptr) {
        rage_debugLog("Attempting to play nonexistent animation: %s", m_data.m_pName);
        m_state = kStopped;
        return;
    }
    m_pAnimation->m_time += g_cm_frameTime * speed;
    if (m_pAnimation->m_time >= m_pAnimation->m_pClip->m_duration) {
        m_pAnimation->m_time = 0.0f;
        Restart();
        if (m_data.m_playCount > 0 && ++m_runCount >= m_data.m_playCount) {
            m_state = kStopped;
        }
    }
}

/** fxLvlAnim::Restart @ 0x8237F530 | size: 0xA8 (was util_F530) */
void fxLvlAnim::Restart() {
    constexpr float kRandomScale = 1.1920929e-07f;      // 2^-23
    const float part = m_data.m_hasRandomPause ? static_cast<float>(NextRandom() & 0x7FFFFF) * kRandomScale : 1.0f;
    m_timeToWait = m_data.m_pause * part;
    if (m_timeToWait < 0.0f) {
        m_state = kStopped;
    } else {
        m_state = m_timeToWait == 0.0f ? kPlaying : kPausing;
    }
}

// ── fxLvlAnimSet ────────────────────────────────────────────────────────────

fxLvlAnimSet::fxLvlAnimSet(const rage::ResourceMap& map) : m_pFirst(m_pFirst) {
    rage::RelocateObject(m_pFirst, map);
}

/** fxLvlAnimSet::~fxLvlAnimSet @ 0x82387418 | size: 0x64 */
fxLvlAnimSet::~fxLvlAnimSet() {
    Clear();
}

/** fxLvlAnimSet::Clear @ 0x82387480 | size: 0x60 (was rage_7480_1) */
void fxLvlAnimSet::Clear() {
    delete m_pFirst;
    m_pFirst = nullptr;
}
