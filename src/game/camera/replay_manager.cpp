/**
 * replay_manager.cpp — sets up and clears the recording of a rally, and compresses its animations on a thread
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "replay_data.hpp"

#include "game/match/pong_message_ids.hpp"
#include "game/match/post_point_mgr.hpp"
#include "game/network/pong_net_events.hpp"
#include "gd_pattern_set.hpp"
#include "rage/sys_thread.h"
#include "replay_heap.hpp"
#include "xam/xapi.h"

extern "C" void rage_DebugLog(const char* format, ...);

namespace {

constexpr uint32_t kForever = 0xFFFFFFFF;
constexpr int32_t  kNoThread = -1;

float ToKilobytes(uint32_t size) { return static_cast<float>(size) * (1.0f / 1024.0f); }

void Wait(void* pEvent) { sysThread_WaitTimeout(pEvent, kForever); }

}  // namespace

/** gdReplayMgr::gdReplayMgr @ 0x821CB418 | size: 0x510 (was atSingleton_B418) */
gdReplayMgr::gdReplayMgr() = default;

/** gdReplayMgr::~gdReplayMgr @ 0x821CA720, deleting destructor @ 0x821CB928 | size: 0x118 */
gdReplayMgr::~gdReplayMgr() = default;

/**
 * gdReplayMgr::CreateThread @ 0x821CBA70 | size: 0xF8 (was ref_fi_BA70)
 */
void gdReplayMgr::CreateThread() {
    m_pQuitEvent = xam_CreateEvent(nullptr, 0, 0, nullptr);
    m_pHasQuitEvent = xam_CreateEvent(nullptr, 0, 0, nullptr);
    m_pCompressEvent = xam_CreateEvent(nullptr, 0, 0, nullptr);
    m_pDoneEvent = xam_CreateEvent(nullptr, 1, 1, nullptr);
    m_thread = static_cast<int32_t>(
        rage_RegisterThread(CompressionThreadFunc, this, 0x20000, 8, "CompressionThreadFunc", 1, 4));
}

void gdReplayMgr::StopThread() {
    if (m_thread == kNoThread) {
        return;
    }
    sysIpcSetEvent(m_pQuitEvent);
    sysIpcSetEvent(m_pCompressEvent);
    sysThread_WaitTimeout(m_pHasQuitEvent, kForever);
    sysIpcHandle_Close(m_pQuitEvent);
    sysIpcHandle_Close(m_pHasQuitEvent);
    sysIpcHandle_Close(m_pCompressEvent);
    sysIpcHandle_Close(m_pDoneEvent);
    m_thread = kNoThread;
    rage_DebugLog("[REPLAYMGR] Compression thread stopped");
}

/** gdReplayMgr::CompressionThreadFunc @ 0x821CADC0 | size: 0x110 (was pg_ADC0_g) */
void gdReplayMgr::CompressionThreadFunc(void* pParameter) {
    gdReplayMgr* const pReplay = static_cast<gdReplayMgr*>(pParameter);
    constexpr float kTolerance = 0.0005f;
    for (;;) {
        while (sysThread_WaitTimeout(pReplay->m_pCompressEvent, kForever) != 0) {
        }
        if (sysThread_WaitTimeout(pReplay->m_pQuitEvent, 0) == 0) {
            break;
        }
        {
            ReplayHeapScope useReplayHeap;
            for (int32_t side = 0; side < 2; side++) {
                pReplay->m_pClips[side][pReplay->m_clipToCompress]->SetEqualFrames(*pReplay->m_pFrameLists[side],
                                                                                   kTolerance);
            }
        }
        sysIpcSetEvent(pReplay->m_pDoneEvent);
    }
    sysIpcSetEvent(pReplay->m_pHasQuitEvent);
    ExitThread(0);
}

/** gdReplayMgr::Init @ 0x821CBB68 | size: 0x598 (was xe_BB68) */
void gdReplayMgr::Init(const AnimSkeletonData* pFirst, const AnimSkeletonData* pSecond) {
    ReplayHeapScope useReplayHeap;
    m_heapSize = useReplayHeap.GetMemoryAvailable();
    m_isInitialized = true;

    m_pFrameLists[0] = new atArray<AnimFrame*>(uint16_t{kFramesPerClip});
    m_pFrameLists[1] = new atArray<AnimFrame*>(uint16_t{kFramesPerClip});
    for (int32_t i = 0; i < 3; i++) {
        AnimFrame_InitFromSkeleton(&m_poses[0][i], pFirst);
        AnimFrame_InitFromSkeleton(&m_poses[1][i], pSecond);
    }
    for (int32_t i = 0; i < kFramesPerClip; i++) {
        AnimFrame_InitFromSkeleton(&m_frames[0][0][i], pFirst);
        AnimFrame_InitFromSkeleton(&m_frames[0][1][i], pSecond);
        AnimFrame_InitFromSkeleton(&m_frames[1][0][i], pFirst);
        AnimFrame_InitFromSkeleton(&m_frames[1][1][i], pSecond);
    }

    // The samples of the players once have some value, although they are not used before they are recorded.
    for (int32_t i = 0; i < replayBallRing::kCapacity; i++) {
        m_players[0].Push(m_players[0].m_sample);
        m_players[1].Push(m_players[1].m_sample);
    }
    m_players[0].m_ring.Clear();
    m_players[1].m_ring.Clear();

    m_pSegments = new atArray<replaySegment>(uint16_t{kMaxSegments});
    m_speed = 1.0f;
    m_time = -1.0f;
    m_previousTime = -1.0f;
    m_state = kStopped;
    m_requestedState = kStopped;
    m_pAttributes = new gdAttributeBuffer(300);
    m_pTimeline = new gdTimeline(100, m_pAttributes);
    m_pPatterns = new gdPatternBank;
    AddPointPatterns(m_pPatterns);
    AddShotPatterns(m_pPatterns);
    AddCounterPatterns(m_pPatterns);
    AddViewPatterns(m_pPatterns);

    const uint32_t available = useReplayHeap.GetMemoryAvailable();
    rage_DebugLog("[REPLAYMGR] Init() spent %d bytes = %.3fK", m_heapSize, ToKilobytes(m_heapSize - available));
    rage_DebugLog("[REPLAYMGR] Heap available = %d bytes = %.3fK", available, ToKilobytes(available));
    Reset();
}

/** gdReplayMgr::Shutdown @ 0x821CC100 | size: 0x350 (was atSingleton_C100_g) */
void gdReplayMgr::Shutdown() {
    Reset();

    ReplayHeapScope useReplayHeap;
    const uint32_t before = useReplayHeap.GetMemoryAvailable();
    for (atArray<AnimFrame*>*& pList : m_pFrameLists) {
        delete pList;
        pList = nullptr;
    }
    for (int32_t i = 0; i < 3; i++) {
        AnimFrame_Clear(&m_poses[0][i]);
        AnimFrame_Clear(&m_poses[1][i]);
    }
    for (int32_t i = 0; i < kFramesPerClip; i++) {
        AnimFrame_Clear(&m_frames[0][0][i]);
        AnimFrame_Clear(&m_frames[0][1][i]);
        AnimFrame_Clear(&m_frames[1][0][i]);
        AnimFrame_Clear(&m_frames[1][1][i]);
    }
    delete m_pSegments;
    m_pSegments = nullptr;
    delete m_pAttributes;
    delete m_pTimeline;
    delete m_pPatterns;
    m_pAttributes = nullptr;
    m_pTimeline = nullptr;
    m_pPatterns = nullptr;

    const uint32_t reclaimed = useReplayHeap.GetMemoryAvailable() - before;
    rage_DebugLog("[REPLAYMGR] Shutdown() reclaimed %d bytes = %.3fK", reclaimed, ToKilobytes(reclaimed));
    if (m_heapSize > 0) {
        const int32_t leaked = m_heapSize - static_cast<int32_t>(useReplayHeap.GetMemoryAvailable());
        if (leaked != 0) {
            rage_DebugLog("[REPLAYMGR] Leaked %d bytes = %.3fK", leaked, static_cast<float>(leaked) * (1.0f / 1024.0f));
        }
        m_heapSize = 0;
    }
    const uint32_t available = useReplayHeap.GetMemoryAvailable();
    rage_DebugLog("[REPLAYMGR] Heap size after shutdown = %d bytes = %.3fK", useReplayHeap.GetMemoryAvailable(),
                  ToKilobytes(available));
}

/** gdReplayMgr::Reset @ 0x821CC450 | size: 0x3E8 (was game_C450) */
void gdReplayMgr::Reset() {
    m_requestedState = kStopped;
    m_state = kStopped;
    if (m_thread != kNoThread) {
        Wait(m_pDoneEvent);
    }

    m_segment = -1;
    m_fudgeCount = 0;
    m_ball.m_ring.Clear();
    m_net.m_ring.Clear();
    m_players[0].m_ring.Clear();
    m_players[1].m_ring.Clear();
    m_judge.m_ring.Clear();
    m_envelope.m_level = -1.0f;
    m_envelope.m_time = 0.0f;

    ReplayHeapScope useReplayHeap;
    for (replayCrowdTrack& track : m_crowd) {
        track.m_ring.Clear();
    }
    m_isReplayDue = false;
    m_isReplayRequested = false;
    m_replayPlayer = -1;
    m_targetSpeed = 1.0f;
    m_speedFactor = -1.0f;
    m_currentSpeed = 1.0f;
    if (m_pSegments != nullptr) {
        m_pSegments->Clear();
    }
    UpdateReplayDecision();
    for (int32_t side = 0; side < 2; side++) {
        m_frame[side] = 0;
        m_clip[side] = 0;
        m_startTimes[side] = 0.0f;
        m_endTimes[side] = 0.0f;
    }
    m_writeBuffer = 0;

    static uint32_t leastAvailable = useReplayHeap.GetMemoryAvailable();    // @ 0x8271B234
    if (useReplayHeap.GetMemoryAvailable() < leastAvailable) {
        leastAvailable = useReplayHeap.GetMemoryAvailable();
        rage_DebugLog("[REPLAYMGR] Least memory available now %d bytes = %.3fK", leastAvailable,
                      ToKilobytes(leastAvailable));
    }

    for (int32_t i = 0; i < kClipCount; i++) {
        delete m_pClips[0][i];
        m_pClips[0][i] = nullptr;
        delete m_pClips[1][i];
        m_pClips[1][i] = nullptr;
    }
    const uint32_t available = useReplayHeap.GetMemoryAvailable();
    rage_DebugLog("[REPLAYMGR] Heap size after Reset() = %d bytes = %.3fK", useReplayHeap.GetMemoryAvailable(),
                  ToKilobytes(available));
}

/** gdReplayMgr::RequestReplay @ 0x821CCD78 | size: 0x88 */
void gdReplayMgr::RequestReplay(int32_t player) {
    constexpr uint32_t kTargets = 0xC0;
    if (m_isReplayDue || m_isReplayRequested) {
        return;
    }
    m_isReplayRequested = true;
    m_replayPlayer = player;
    UpdateReplayDecision();
    PostGameMessage(msgGame::kRequestReplay, kTargets, 0, nullptr);
}

/** gdReplayMgr::UpdateReplayDecision @ 0x821CCE00 | size: 0xE8 */
void gdReplayMgr::UpdateReplayDecision() const {
    const bool isWanted = m_isReplayDue || m_isReplayRequested || m_isWholeReplayRequested;
    g_pPostPointMgr->m_replay.Set(isWanted && HasSegments(), m_replayPlayer);
}
