/**
 * replay_data.hpp — records the rally and shows it again
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/pong_lerp_queue.hpp"
#include "gd_timeline.hpp"
#include "rage/at_array.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/misc/rage_cm_types.hpp"

class gdPatternBank;

/** Attack, decay, hold, release curve. clip_player.cpp has the function that evaluates it (0x821CCBD0). */
struct replaySpeedEnvelope {
    float m_level = -1.0f;          // +0x00  negative: not running
    float m_time = 0.0f;            // +0x04
    float m_attackRate = 2.0f;      // +0x08
    float m_decayRate = 2.0f;       // +0x0C
    float m_holdTime = 1.0f;        // +0x10
    float m_releaseRate = 2.0f;     // +0x14
    float m_overshoot = 1.5f;       // +0x18  the peak as a multiple of m_level

    /** The value now, or 0 when it is off or over. Expanded inline in the original. */
    float Evaluate() const;
};

/** Where a player was at one time, and in which frame of which animation. */
struct replayPlayerSample {
    float        m_time = 0.0f;     // +0x00
    int32_t      m_side = -1;       // +0x04
    uint16_t     m_frame = 0;       // +0x08
    uint16_t     m_clip = 0;        // +0x0A
    rage::cmVec4 m_position;        // +0x10
    float        m_heading = 0.0f;  // +0x20

    replayPlayerSample() { m_position.x = m_position.y = m_position.z = 0.0f; }
};
static_assert(sizeof(replayPlayerSample) == 0x30, "replayPlayerSample size");

/** The recorded samples of a player and the one that is shown. The constructor is at 0x821CB978 in the original. */
struct replayPlayerTrack {
    /** False if there is no room. @ 0x821CEE38 */
    bool Push(const replayPlayerSample& sample);
    /** Computes m_sample for a time and returns it. It stays as it is without any samples. @ 0x821CED20 */
    replayPlayerSample* Sample(float time);

    pongRing<replayPlayerSample, 900> m_ring;   // +0x0000
    replayPlayerSample                m_sample; // +0xA8D0
};
static_assert(sizeof(replayPlayerTrack) == 0xA900, "replayPlayerTrack size");

/** The recorded path of the ball. */
struct replayBallTrack {
    /** Blends the points around a time. @ 0x821CE478 */
    replayBallSample* Sample(float time);
    /** As Sample, but the ball bounces between two points instead of cutting the corner. @ 0x821CE590 */
    replayBallSample* SampleWithBounces(float time);

    replayBallRing m_ring;          // +0x0000
    uint8_t           m_paddingAfterRing[4];
    replayBallSample     m_sample;  // +0xA8D0
};
static_assert(sizeof(replayBallTrack) == 0xA900, "replayBallTrack size");

/** The recorded motion of the net. */
struct replayNetTrack {
    replayNetSample* Sample(float time);        // @ 0x821CEA30

    replayNetRing m_ring;           // +0x0000
    replayNetSample    m_sample;    // +0x2A3C
};
static_assert(sizeof(replayNetTrack) == 0x2A48, "replayNetTrack size");

/** The recorded animation of one of the spectators. The constructor is at 0x821CBA10 in the original. */
struct replayCrowdTrack {
    replayCrowdSample* Sample(float time);      // @ 0x821CEEE0  the nearest one

    replayCrowdRing   m_ring;       // +0x0000
    replayCrowdSample m_sample;     // +0x546C
};

/** The recorded animation of the judge. */
struct replayJudgeSample {
    float       m_time = 0.0f;      // +0x00
    const void* m_pClip = nullptr;  // +0x04
    float       m_clipTime = 0.0f;  // +0x08
};
using replayJudgeRing = pongRing<replayJudgeSample, 900>;
#if !TT_PLATFORM_XBOX360
/** As replayNetRing_FindNeighborIndices, which the original uses for both. */
bool replayJudgeRing_FindNeighborIndices(replayJudgeRing* ring, float time, int32_t* outFirst, int32_t* outSecond,
                                         float* outT);
#endif
struct replayJudgeTrack {
    replayJudgeSample* Sample(float time);      // @ 0x821CF008

    replayJudgeRing   m_ring;    // +0x0000
    replayJudgeSample                m_sample;  // +0x2A3C
};

/** A part of the recording that is shown. */
struct replaySegment {
    float   m_start = 0.0f;         // +0x00
    float   m_end = 0.0f;           // +0x04
    float   m_reservedFactor = 0.0f;  // +0x08  1, purpose unknown
    int32_t m_reservedAfterFactor = 0;  // +0x0C  purpose unknown
};

/** gdReplayMgr — vtable @ 0x8203D238, the object at *0x8271A2EC. */
class gdReplayMgr : public rage::datBase {
public:
    enum State : int32_t {
        kRecording = 0,
        kPlaying = 1,
        kStopped = 2,
    };

    static constexpr int kFudgeCount = 128;
    static constexpr int kCrowdSize = 12;
    static constexpr int kClipCount = 46;       // of each player
    static constexpr int kFramesPerClip = 20;
    static constexpr int kMaxSegments = 32;

    gdReplayMgr();
    ~gdReplayMgr() override;                    // [0] @ 0x821CB928, body 0x821CA720; of atSingleton @ 0x821CA6C0
    gdReplayMgr(const gdReplayMgr&) = delete;

    // ── Set-up, replay_manager.cpp ──
    /** Allocates everything for two creatures. @ 0x821CBB68 */
    void Init(const crSkeletonData* pFirst, const crSkeletonData* pSecond);
    /** Undoes Init. @ 0x821CC100 */
    void Shutdown();
    /** Deletes the recording. @ 0x821CC450 */
    void Reset();
    /** Starts the thread that compresses the animations. @ 0x821CBA70 */
    void CreateThread();
    /** Expanded inline in gdGameData::DeleteManagers. */
    void StopThread();
    /** Tells postPointMgr whether there is a replay to show after the point. @ 0x821CCE00 */
    void UpdateReplayDecision() const;
    /** A player wants to see the replay. Also tells the game, unless a replay is due already. @ 0x821CCD78 */
    void RequestReplay(int32_t player);

    // ── The recording, replay_recording.cpp ──
    /** Whether it is time for another sample of the ball. @ 0x821CCEE8 */
    bool IsBallDue() const;
    /** The same for a player. @ 0x821CCFE0 */
    bool IsPlayerDue(int32_t side) const;
    /** Adds the pose and place of a player at this moment. @ 0x821CD460 */
    void RecordPlayer(int32_t side, const rage::cmVec4* pPosition, const crAnimFrame* pPose, float heading);
    /** Adds the animation of a spectator. @ 0x821CD2B0 */
    void RecordCrowdSample(int32_t index, const replayCrowdSample* pSample);
    /** Adds the animation of the judge at this moment. @ 0x821CD380 */
    void RecordJudgeSample(const void* pClip, float clipTime);
    /** Adds a point of the path of the ball; the oldest is dropped if there is no room. @ 0x821CD0F8 */
    void RecordBallPoint(const replayBallSample* pPoint);
    /** Adds a motion of the net; the oldest is dropped if there is no room. @ 0x821CD248 */
    void RecordNetSample(const replayNetSample* pSample);
    /** Drops the samples of the ball after a time. @ 0x821CD168 */
    void PurgeReplaySampleBallAfterTime(float time);
    /** Finishes the last clip of a player. @ 0x821CD5F8 */
    void StopRecording(int32_t side);
    /** Asks for the recording and forgets the old events and their attributes. @ 0x821CE0F0 */
    void StartRecording();

    // ── The replay, replay_data.cpp ──
    /** Shows the next frame and changes the state on request. @ 0x821CC838 */
    void Update();
    /** The latest of the times at which the tracks begin. @ 0x821CDCE8 */
    float GetStartTime() const;
    /** The first of the times at which they end. @ 0x821CDED8 */
    float GetEndTime() const;
    /** Computes what is shown at a time. @ 0x821CDB88 */
    void Sample(float time);
    /** Whether nothing is left to show after some more seconds. @ 0x821CE310 */
    bool IsFinished(float ahead) const;
    /** The sample of the ball before the moment that is shown, or -1. @ 0x821CD8F0 */
    int32_t FindBallSample();
    /** Where the player of a side is some time after the moment that is shown. @ 0x821CDAA8 */
    void GetPlayerPosition(rage::cmVec4* pPosition, int32_t side, float timeOffset);
    /** Whether there are samples of the ball and of both players. @ 0x821CDC88 */
    bool HasSamples() const;
    /** Whether a replay is running and can be asked for positions. Expanded inline in the original. */
    bool IsReady() const {
        return m_endTimes[0] != 0.0f && m_endTimes[1] != 0.0f && m_state != kRecording && HasSamples();
    }
    /** The number of segments if only they are shown, or 0. Expanded inline in the original. */
    int GetSegmentCount() const { return !m_isSpeedCurveSkipped && m_pSegments != nullptr ? m_pSegments->GetCount() : 0; }
    bool HasSegments() const { return GetSegmentCount() != 0; }

    const replaySegment& GetLastSegment() const { return (*m_pSegments)[m_pSegments->GetCount() - 1]; }

    // ── Fields ──
    alignas(16) pongReplayFudge m_fudges[kFudgeCount];  // +0x00010
    int32_t             m_fudgeCount = 0;   // +0x04010
    alignas(16) replayBallTrack m_ball;     // +0x04020
    replayNetTrack      m_net;              // +0x0E920
    alignas(16) replayPlayerTrack m_players[2];     // +0x11370
    replayCrowdTrack    m_crowd[kCrowdSize];    // +0x26570
    replayJudgeTrack    m_judge;            // +0x65BA0
    crAnimFrame           m_frames[2][2][kFramesPerClip];     // +0x685E8  by write buffer and side
    int32_t             m_writeBuffer = 0;  // +0x68AE8  the other one is being compressed
    int32_t             m_frame[2] = {};    // +0x68AEC  the next one of the clip that is recorded
    int32_t             m_clip[2] = {};     // +0x68AF4
    crAnimation*           m_pClips[2][kClipCount] = {};  // +0x68AFC  by side of the table
    /** The pose that is shown and the two it is mixed from. */
    crAnimFrame           m_poses[2][3];      // +0x68C6C
    float               m_startTimes[2] = {};   // +0x68CCC  of the recording
    float               m_endTimes[2] = {};     // +0x68CD4
    atArray<crAnimFrame*>* m_pFrameLists[2] = {};  // +0x68CDC  frames that are being compressed
    float               m_time = -1.0f;     // +0x68CE4  the moment that is shown
    float               m_previousTime = -1.0f;     // +0x68CE8
    float               m_speed = 1.0f;     // +0x68CEC
    int32_t             m_state = kStopped; // +0x68CF0  State
    int32_t             m_requestedState = kStopped;    // +0x68CF4
    bool                m_isTrimRequested = false;  // +0x68CF8  the rest is not worth showing
    bool                m_isInitialized = false;    // +0x68CF9
    bool                m_showsReplayBar = false; // +0x68CFA
    bool                m_isWholeReplayRequested = false; // +0x68CFB  StartReplay then keeps the start; named by its use, nothing sets it
    bool                m_isReplayDue = false; // +0x68CFC
    bool                m_isReplayRequested = false; // +0x68CFD
    bool                m_isSpeedCurveSkipped = false;  // +0x68CFE  the segments are not used
    int32_t             m_replayPlayer = -1;  // +0x68D00  postPointDecision::m_player of the replay
    float               m_speedFactor = -1.0f;  // +0x68D04  not used if negative
    float               m_targetSpeed = 1.0f;   // +0x68D08  where m_currentSpeed goes to
    float               m_currentSpeed = 1.0f;  // +0x68D0C  another factor
    atArray<replaySegment>* m_pSegments = nullptr;  // +0x68D10
    int32_t             m_segment = 0;      // +0x68D14  the one that is shown, or -1
    gdTimeline*         m_pTimeline = nullptr;  // +0x68D18
    gdAttributeBuffer*  m_pAttributes = nullptr;    // +0x68D1C
    gdPatternBank*      m_pPatterns = nullptr;  // +0x68D20
    replaySpeedEnvelope m_envelope;         // +0x68D24
    float               m_replayEndDelay = 1.5f;  // +0x68D40  a length in seconds, see pongCSReplayDirector
    int32_t             m_heapSize = 0;     // +0x68D44  free memory before Init
    // The events of the thread.
    void*               m_pQuitEvent;       // +0x68D48
    void*               m_pHasQuitEvent;    // +0x68D4C
    void*               m_pCompressEvent;   // +0x68D50
    void*               m_pDoneEvent;       // +0x68D54  stays set while there is nothing to compress
    int32_t             m_thread = -1;      // +0x68D58  its id
    int32_t             m_clipToCompress;   // +0x68D5C

private:
    static void CompressionThreadFunc(void* pParameter);    // @ 0x821CADC0
    /** Makes a clip of the last frames. The thread fills it, for both players. @ 0x821CD678 */
    void CompressClip(int32_t side, int32_t frameCount, int32_t clip, bool isWaiting);
    void UpdateTime();                      // @ 0x821CC908
    void EnterState(State state);           // @ 0x821CE1B0
    float Clamp(float time) const;          // to the times of the recording
};

extern gdReplayMgr* g_pReplayMgr;  // @ 0x8271A2EC  the gdReplayMgr

extern uint8_t g_isReplayInterpolationDisabled;  // @ 0x8260648C  samples are not blended
