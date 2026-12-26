/**
 * inline_camera.hpp — the camera of a short scene between two rallies
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "rage/misc/rage_cm_types.hpp"

/** Speed of time in up to six steps, each of which goes evenly from one speed to another. 0x48 bytes. Copied @ 0x82168D38 */
struct cameraTimewarp {
    static constexpr int kStepCount = 6;

    struct Step {
        float m_startSpeed;
        float m_endSpeed;
    };

    /** The speed at a time, or 0 before the first and after the last step. @ 0x82172AE8 */
    float GetSpeed(float time) const;
    /** How far the scene has got by then: the integral of the speed. @ 0x82172B60 */
    float GetDistance(float time) const;
    /** The time at which a step ends. @ 0x82172C08 */
    float GetEndTime(int step) const;

    Step  m_steps[kStepCount] = {};                       // +0x00
    float m_durations[kStepCount] = {};                   // +0x30  0: the step is left out
};

/** What a scene shows and when. */
struct inlineCinematicRequest {
    /** Back to no scene. Expanded inline in the original, which leaves the padding as it is. */
    void Reset();
    /** Member by member: the padding stays as it is. Expanded inline in the original. */
    inlineCinematicRequest& operator=(const inlineCinematicRequest& other);

    float   m_time = 0.0f;                                // +0x00  now
    float   m_eventTime = 0.0f;                           // +0x04
    int32_t m_type = -1;                                  // +0x08  see CMtoCSAdapter::kInlineTypeCount
    bool    m_isNear = false;                             // +0x0C  the player is at the end of the table with the camera
    bool    m_isBack = false;                             // +0x0D  backhand
    bool    m_isImmediate = false;                        // +0x0E  begins now, whenever the event is
    float   m_tolerance = 0.0f;                           // +0x10  how much too late the scene may begin, in seconds
    bool    m_isHeld = false;                             // +0x14  stays until it is told to end
    bool    m_isFlipped = false;                          // +0x15
    int32_t m_speed = 0;                                  // +0x18  see CMtoCSAdapter::SelectTuning
    // The scene is called off if one of these is not met when it is to begin.
    bool    m_needsNearPlayer = false;                    // +0x1C  at the table
    bool    m_needsFarPlayer = false;                     // +0x1D
    bool    m_needsClearView = false;                     // +0x1E  no player hides what it shows
    float   m_minBallSpeed = 0.0f;                        // +0x20  0: any
    float   m_maxBallSpeed = 0.0f;                        // +0x24
    bool    m_isCalledOff = false;                        // +0x28
};

inline void inlineCinematicRequest::Reset() {
    m_time = 0.0f;
    m_eventTime = 0.0f;
    m_type = -1;
    m_isNear = false;
    m_isBack = false;
    m_isImmediate = false;
    m_tolerance = 0.0f;
    m_isHeld = false;
    m_isFlipped = false;
    m_speed = 0;
    m_needsNearPlayer = false;
    m_needsFarPlayer = false;
    m_needsClearView = false;
    m_minBallSpeed = 0.0f;
    m_maxBallSpeed = 0.0f;
    m_isCalledOff = false;
}

inline inlineCinematicRequest& inlineCinematicRequest::operator=(const inlineCinematicRequest& other) {
    m_time = other.m_time;
    m_eventTime = other.m_eventTime;
    m_type = other.m_type;
    m_isNear = other.m_isNear;
    m_isBack = other.m_isBack;
    m_isImmediate = other.m_isImmediate;
    m_tolerance = other.m_tolerance;
    m_isHeld = other.m_isHeld;
    m_isFlipped = other.m_isFlipped;
    m_speed = other.m_speed;
    m_needsNearPlayer = other.m_needsNearPlayer;
    m_needsFarPlayer = other.m_needsFarPlayer;
    m_needsClearView = other.m_needsClearView;
    m_minBallSpeed = other.m_minBallSpeed;
    m_maxBallSpeed = other.m_maxBallSpeed;
    m_isCalledOff = other.m_isCalledOff;
    return *this;
}

/**
 * The time of a scene. It goes through six steps, whose tunables are named after the ends A to L of the steps: a
 * step before the scene, the transition into it, two within it, the transition out of it and a step after it.
 */
struct inlineCinematicClock {                             // constructor @ 0x82168DC0
    enum Step {
        kBefore = 0,
        kTransitionIn = 1,
        kTransitionOut = 4,
        kAfter = 5,
    };

    /** Member by member: the padding stays as it is. @ 0x82168E80 */
    inlineCinematicClock& operator=(const inlineCinematicClock& other);
    /** Takes the tunables of a scene. False if there is no such scene. @ 0x82172F00 */
    bool Load(const inlineCinematicRequest* pRequest);
    /**
     * Tells the game which steps begin and end. When it holds, the time stops where the transition out would begin.
     * False once the scene is over.
     * @ 0x82172C98
     */
    bool Advance(float timeStep, bool isHeld);
    /**
     * What to look at: something between two of the targets. Ends of steps with a negative number are passed over.
     * Without two targets around the time both are -1. Returns how far it is from the first to the second.
     * @ 0x821736C8
     */
    float GetLookAt(float time, int32_t* pFrom, int32_t* pTo) const;
    /** Leaves a step out. An event after it comes earlier by its duration. @ 0x82173430 */
    void RemoveStep(int step);

    float          m_time = 0.0f;                         // +0x00
    bool           m_isActive = false;                    // +0x04
    bool           m_isFinished = false;                  // +0x05
    float          m_eventShift = 0.0f;                   // +0x08  minus the time of the event, 0: there is none
    cameraTimewarp m_timewarp;                            // +0x0C
    cameraTimewarp m_lookAtTargets;                       // +0x54  see inlineCameraMgr::SendLookAtPosition
    bool           m_hasTransitionIn = false;             // +0x9C
    bool           m_hasTransitionOut = false;            // +0x9D
    rage::cmVec4   m_lookAtPosition = {};                 // +0xA0  from the place of the scene
    rage::cmVec4   m_lookAtOffset = {};                   // +0xB0  added to it
    bool           m_isTVShotOfNearPlayer = false;        // +0xC0
    bool           m_isTVShotOfFarPlayer = false;         // +0xC1
    bool           m_hasBegun = false;                    // +0xC2
};

/** The mean of the last 120 positions. */
struct positionAverager {
    static constexpr int kSampleCount = 120;

    void Add(const rage::cmVec4& position);               // @ 0x82174858
    rage::cmVec4 Get() const;                             // @ 0x82174918
    void Clear();                                         // expanded inline

    int32_t      m_count = 0;                             // +0x00
    int32_t      m_next = 0;                              // +0x04
    rage::cmVec4 m_sum = {};                              // +0x10
    rage::cmVec4 m_samples[kSampleCount] = {};            // +0x20
};

/** The camera of one scene, 0x1820 bytes. The name is from a message of the original. */
struct inlineCameraMgr {
    inlineCameraMgr() = default;                          // @ 0x82168F38
    inlineCameraMgr& operator=(const inlineCameraMgr& other) = default;    // @ 0x82169220

    /** Forgets the scene without telling anybody. @ 0x821690B0 */
    void Reset();
    /** Ends the scene that runs or waits. False if there was none. @ 0x821737D0 */
    bool Stop();
    /**
     * Takes a scene if it can still begin in time. Its tunables tell how long before the event that is.
     * @ 0x82174298
     */
    bool Request(inlineCinematicRequest* pRequest);
    /**
     * 0: the scene does not begin in this frame, -1: it never will. Otherwise it begins, and this is how much of the
     * frame is part of it.
     * @ 0x82173EF0
     */
    float CheckBegin(float pointEndTime);
    /** Begins the scene if the time is not 0. False if there is none that runs. @ 0x82173CF0 */
    bool Update(float beginTime);

    /** Where the scene takes place. @ 0x821738F8 */
    rage::cmVec4 GetPosition() const;
    /** Tells the match camera what to look at. @ 0x821739A8 */
    void SendLookAtPosition(const rage::cmVec4& position);
    void SendStartMessage();                              // @ 0x82174518
    void SendStopMessage();                               // @ 0x821746B8

    // Expanded inline in the original.
    void ShowPlayer(int player, float height) {
        m_isAtPlayer = true;
        m_isAtPosition = false;
        m_player = player;
        m_height = height;
    }
    void ShowPosition(const rage::cmVec4& position, int player) {
        m_isAtPlayer = false;
        m_isAtPosition = true;
        m_position = position;
        m_player = player;
        m_height = 0.0f;
    }
    bool HasScene() const { return m_request.m_type >= 0 && m_request.m_type < 14; }
    /** The same: there is one that has not begun. */
    bool IsWaiting() const { return HasScene() && !m_clock.m_isActive; }

    inlineCinematicClock   m_clock;                       // +0x0000
    inlineCinematicRequest m_request;                     // +0x00D0
    float                  m_beginTime = 0.0f;            // +0x00FC
    bool                   m_isDone = false;              // +0x0100
    bool                   m_isAtPlayer = false;          // +0x0101
    int32_t                m_player = 0;                  // +0x0104
    bool                   m_isAtPosition = false;        // +0x0108
    rage::cmVec4           m_position = {};               // +0x0110
    float                  m_height = 0.0f;               // +0x0120  above the player or position
    float                  m_lastTime = 0.0f;             // +0x0124  of the game in the last frame
    bool                   m_isAfterPoint = false;        // +0x0128  the scene waits until the ball is out of play
    bool                   m_isAnytime = false;           // +0x0129  but this one does not
    positionAverager       m_playerPositions;             // +0x0130
    positionAverager       m_paddlePositions;             // +0x08D0
    positionAverager       m_ballPositions;               // +0x1070
    bool                   m_isStartSent = false;         // +0x1810
};
static_assert(offsetof(inlineCameraMgr, m_request) == 0xD0 && offsetof(inlineCameraMgr, m_playerPositions) == 0x130 &&
                  sizeof(inlineCameraMgr) == 0x1820,
              "inlineCameraMgr layout");

/** Whether a player is not much farther from the middle of the table than its sides, and near its ends. @ 0x8216BA10 */
bool IsPlayerAtTable(int player);
/** Whether a place on the side of the table with the camera is hidden by the player there. @ 0x8216B908 */
bool IsHiddenByPlayer(const rage::cmVec4& position);
