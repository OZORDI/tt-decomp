/**
 * fx_amb_anim_set.cpp — the animations of a bystander, played one after another
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "fx_amb_anim_set.hpp"

#include <cstdio>
#include <cstring>

#include "anim/clip_player.hpp"
#include "game/camera/replay_data.hpp"
#include "game/random_order.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/const_string.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/memory/alternate_allocator.hpp"

extern gdReplayMgr* g_pReplayMgr;                       // @ 0x8271A2EC
extern "C" float g_cm_frameTime;                        // @ 0x825CAEC0
extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, empty in the shipped game
extern bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume);    // @ 0x822E5908
extern void* crAnimation_Construct(const char* name, int openFlag, int unknown);             // @ 0x82248F98

namespace {

constexpr float kWorldUp[4] = {0.0f, 1.0f, 0.0f, 0.0f};    // @ 0x825CB7A0

/** From 0 to 1. */
float RandomPart() {
    constexpr float kRandomScale = 1.1920929e-07f;         // 2^-23
    return static_cast<float>(NextRandom() & 0x7FFFFF) * kRandomScale;
}

/** The word in front of a value, or a brace. */
void SkipWord(rage::fiAsciiTokenizer& tokenizer) {
    char word[64];
    word[0] = '\0';
    tokenizer.GetToken(word, sizeof(word));
}

}  // namespace

// ── fxAmbAnimData ────────────────────────────────────────────────────────────────────────────────

fxAmbAnimData::fxAmbAnimData(const rage::ResourceMap& map) :
    fxLvlAnimData(map), m_rotation(m_rotation), m_isMoving(m_isMoving), m_isFacingEnd(m_isFacingEnd),
    m_position(m_position), m_end(m_end), m_moveTime(m_moveTime), m_levelPiece(m_levelPiece) {}

/** fxAmbAnimData::Load @ 0x8237F0E0 | size: 0x1CC (was fxAmbAnimData_rtti_AA74_1) */
void fxAmbAnimData::Load(rage::fiAsciiTokenizer& tokenizer) {
    fxLvlAnimData::Load(tokenizer);
    SkipWord(tokenizer);
    tokenizer.GetVector3NoStage(&m_rotation.x);
    SkipWord(tokenizer);
    m_isMoving = tokenizer.GetInt() > 0;
    SkipWord(tokenizer);
    m_isFacingEnd = tokenizer.GetInt() > 0;
    SkipWord(tokenizer);
    tokenizer.GetVector3NoStage(&m_position.x);
    SkipWord(tokenizer);
    tokenizer.GetVector3NoStage(&m_end.x);
    SkipWord(tokenizer);
    m_moveTime = tokenizer.GetFloat();
    if (fiAsciiTokenizer_CheckToken(&tokenizer, "LevelPiece:", true)) {
        m_levelPiece = tokenizer.GetInt();
    }
}

// ── fxAmbAnim ────────────────────────────────────────────────────────────────────────────────────

/** fxAmbAnim::fxAmbAnim @ 0x8237F5D8 | size: 0x110 (was crAnimFrame_ctor_F5D8) */
fxAmbAnim::fxAmbAnim(AnimClip* pClip) : m_pClip(pClip) {
    m_pFrame = new AnimFrame;
    AnimFrame_InitFromClip(m_pFrame, m_pClip);
}

/** fxAmbAnim::fxAmbAnim @ 0x8237F6E8 | size: 0x110 (was game_F6E8) */
fxAmbAnim::fxAmbAnim(const rage::ResourceMap& map) :
    m_pClip(m_pClip), m_pFrame(m_pFrame), m_data(map), m_pNext(m_pNext) {
    rage::Relocate(m_pClip, map);
    rage::RelocateObject(m_pFrame, map);
    rage::RelocateObject(m_pNext, map);    // a function of its own, 0x823807F0 (was game_07F0_h), in the original
}

fxAmbAnim::~fxAmbAnim() {
    delete m_pFrame;
    delete m_pNext;
}

// ── fxAmbAnimSet ─────────────────────────────────────────────────────────────────────────────────

/** fxAmbAnimSet::fxAmbAnimSet @ 0x8237F878 | size: 0xC0 (was game_F878) */
fxAmbAnimSet::fxAmbAnimSet(const rage::ResourceMap& map) :
    m_playsLastRequest(m_playsLastRequest), m_playsRequestsInTurn(m_playsRequestsInTurn),
    m_state(m_state), m_time(m_time), m_timer(m_timer), m_speed(m_speed),
    m_runCount(m_runCount), m_loopCount(m_loopCount), m_maxLoopCount(m_maxLoopCount), m_pFirst(m_pFirst),
    m_pCurrent(m_pCurrent), m_queue(m_queue) {
    m_queue.Clear();
    rage::RelocateObject(m_pFirst, map);
    rage::Relocate(m_pCurrent, map);
}

/** fxAmbAnimSet::Load @ 0x8237F938 | size: 0x174 (was fxAmbAnimSet_F938_h) */
void fxAmbAnimSet::Load(rage::fiAsciiTokenizer& tokenizer, ClipMap* const& pClips) {
    m_maxLoopCount = tokenizer.MatchIntField("NumLoops:");
    char label[32];
    int number = 1;
    snprintf(label, sizeof(label), "Animation%d:", number);
    while (fiAsciiTokenizer_CheckToken(&tokenizer, label, true)) {
        char name[32];
        tokenizer.GetToken(name, sizeof(name));
        if (std::strstr(name, ".anim") != nullptr) {
            name[std::strlen(name) - 5] = '\0';
        }
        SkipWord(tokenizer);
        AddAnimation(name, tokenizer, pClips);
        SkipWord(tokenizer);
        ++number;
        snprintf(label, sizeof(label), "Animation%d:", number);
    }
}

/** fxAmbAnimSet::AddAnimation @ 0x8237FF90 | size: 0x2D8 (inserting into the map: 0x82380610, its table: 0x82380710) */
void fxAmbAnimSet::AddAnimation(const char* pName, rage::fiAsciiTokenizer& tokenizer, ClipMap* const& pClips) {
    AnimClip* pClip;
    AnimClip* const* const ppLoaded = pClips->Find(pName);
    if (ppLoaded != nullptr) {
        pClip = *ppLoaded;
    } else {
        fiAssetManager_PushFolder(&g_assetManager, "anim/");
        pClip = static_cast<AnimClip*>(crAnimation_Construct(pName, 0, 0));
        --g_assetManager.m_folderDepth;

        ConstString* pKey;
        {
            AlternateAllocatorScope alternate;
            pKey = new ConstString(pName);
        }
        pClips->Insert(*pKey, pClip);
        {
            AlternateAllocatorScope alternate;
            delete pKey;
        }
    }
    if (pClip == nullptr) {
        rage_DebugLog("fxAmbAnimSet::AddAnimation() - animation '%s' not found!", pName);
        return;
    }

    if (m_pCurrent != nullptr) {
        m_pCurrent->m_pNext = new fxAmbAnim(pClip);
        m_pCurrent = m_pCurrent->m_pNext;
    } else {
        m_pCurrent = m_pFirst = new fxAmbAnim(pClip);
    }
    m_pCurrent->m_data.Load(tokenizer);
}

/** fxAmbAnimSet::Play @ 0x8237FAB0 | size: 0x144 (was LocomotionStateAnim_FAB0_w) */
bool fxAmbAnimSet::Play(const char* pName, rage::cmMatrix34& matrix, bool isImmediate) {
    if (isImmediate || (m_playsLastRequest && !m_playsRequestsInTurn)) {
        m_queue.Clear();
    }
    if (m_queue.IsFull()) {
        rage_DebugLog("fxAmbAnimSet - anim queue is too full for %s", pName);
        return false;
    }
    fxAmbAnim* pAnim = m_pFirst;
    while (pAnim != nullptr && std::strcmp(pName, pAnim->m_pClip->m_name) != 0) {
        pAnim = pAnim->m_pNext;
    }
    if (pAnim == nullptr) {
        return false;
    }
    m_queue.Push(pAnim);
    if (isImmediate) {
        StartQueued(matrix);
    }
    return true;
}

/** fxAmbAnimSet::Update @ 0x8237FBF8 | size: 0x394 (was LocomotionStateAnim_FBF8_g) */
void fxAmbAnimSet::Update(AnimSkeleton* pSkeleton, rage::cmMatrix34& matrix, bool isTurnedAround) {
    if (m_pCurrent == nullptr) {
        return;
    }
    const fxAmbAnimData& data = m_pCurrent->m_data;    // stays that of the old one if another one is started
    const float timeScale = g_pReplayMgr->m_state == gdReplayMgr::kPlaying ? gdReplayMgr_GetPlaybackSpeed(g_pReplayMgr) : 1.0f;

    if (m_state == kPausing) {
        ApplyToSkeleton(pSkeleton);
        m_timer -= g_cm_frameTime * timeScale;
        if (m_timer <= 0.0f) {
            m_state = kPlaying;
            m_timer = 0.0f;
        }
    } else if (m_state == kPlaying) {
        ApplyToSkeleton(pSkeleton);
        m_time += m_speed * g_cm_frameTime * timeScale;
        bool isQueuedStarted = false;
        bool isFinished = false;
        if (m_time >= m_pCurrent->m_pClip->m_duration) {
            m_time = 0.0f;
            if (!data.m_isMoving) {
                m_timer = data.m_pause * (data.m_hasRandomPause ? RandomPart() : 1.0f);
                if (m_timer < 0.0f) {
                    m_state = kStopped;
                } else {
                    m_state = m_timer == 0.0f ? kPlaying : kPausing;
                }
                isFinished = data.m_playCount > 0 && ++m_runCount >= data.m_playCount;
            }
            if (m_playsLastRequest || m_playsRequestsInTurn) {
                m_state = kStopped;
            }
            if (!m_queue.IsEmpty()) {
                StartQueued(matrix);
                isQueuedStarted = true;
            }
        }
        if (!isQueuedStarted) {
            if (data.m_isMoving) {
                m_timer += g_cm_frameTime * timeScale;
                if (m_timer < data.m_moveTime) {
                    matrix.m_aRows[3] = data.m_position + (data.m_end - data.m_position) * (m_timer / data.m_moveTime);
                } else {
                    isFinished = true;
                }
            }
            if (isFinished && !m_playsRequestsInTurn) {
                m_pCurrent = m_pCurrent->m_pNext;
                Start(matrix);
            }
        }
    } else if (m_state == kStopped) {
        if (m_playsRequestsInTurn && !m_queue.IsEmpty()) {
            StartQueued(matrix);
        } else {
            m_time = 0.0f;
        }
    }

    if (!data.m_isMoving) {
        Matrix_FromEulersXYZ(&matrix, const_cast<rage::cmVec4*>(&data.m_rotation));
        matrix.m_aRows[3] = data.m_position;
    }
    if (isTurnedAround) {
        Matrix_RotateYHalfTurn(&matrix.m_aRows[0].x);
    }
}

/** fxAmbAnimSet::Start @ 0x82380268 | size: 0x258 (was LocomotionStateAnim_0268_g) */
void fxAmbAnimSet::Start(rage::cmMatrix34& matrix) {
    if (m_pCurrent == nullptr) {
        if (!m_playsLastRequest && !m_playsRequestsInTurn) {
            if (m_maxLoopCount != 0 && ++m_loopCount >= m_maxLoopCount) {
                m_state = kStopped;
                m_timer = 0.0f;
                m_runCount = 0;
                m_time = 0.0f;
                return;
            }
            m_pCurrent = m_pFirst;
            Start(matrix);
            return;
        }
        m_time = 0.0f;
        m_runCount = 0;
        return;
    }

    const fxAmbAnimData& data = m_pCurrent->m_data;
    if (data.m_hasRandomPause) {
        m_speed = (data.m_end.y - data.m_end.x) * RandomPart() + data.m_end.x;
        m_timer = RandomPart() * data.m_pause;
    } else {
        m_timer = data.m_pause;
    }
    if (m_timer < 0.0f) {
        m_state = kStopped;
    } else {
        m_state = m_timer == 0.0f ? kPlaying : kPausing;
    }

    if (data.m_isMoving && data.m_isFacingEnd) {
        matrix.m_aRows[3] = data.m_position;
        alignas(16) const rage::cmVec4 direction = data.m_end - matrix.m_aRows[3];
        Matrix_LookAlong(&matrix.m_aRows[0].x, &direction.x, kWorldUp);
    } else {
        Matrix_FromEulersXYZ(&matrix, const_cast<rage::cmVec4*>(&data.m_rotation));
    }
    matrix.m_aRows[3] = data.m_position;
    m_time = 0.0f;
    m_runCount = 0;
}

/** fxAmbAnimSet::StartQueued @ 0x823804C0 | size: 0x80 (was LocomotionStateAnim_04C0_fw) */
void fxAmbAnimSet::StartQueued(rage::cmMatrix34& matrix) {
    m_pCurrent = m_queue.Pop();
    Start(matrix);
    if (m_state == kStopped) {
        m_state = kPlaying;
    }
}

/** fxAmbAnimSet::ApplyToSkeleton @ 0x82380540 | size: 0xD0 (was LocomotionStateAnim_0540_g) */
void fxAmbAnimSet::ApplyToSkeleton(AnimSkeleton* pSkeleton) const {
    if (pSkeleton == nullptr) {
        return;
    }
    AnimClip_Sample(m_pCurrent->m_pClip, m_time, m_pCurrent->m_pFrame, false, true);
    AnimSkeleton_ApplyFrame(pSkeleton, m_pCurrent->m_pFrame);
    AnimSkeleton_CalcBoneMatrices(pSkeleton);
}
