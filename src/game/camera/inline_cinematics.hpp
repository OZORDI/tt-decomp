/**
 * inline_cinematics.hpp — short scenes between two rallies, shown without a change of the game's state
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "../data/xml_data_node.hpp"
#include "../match/pong_context.hpp"
#include "inline_camera.hpp"

/** A short emotion of a player right after the point. The name is from its messages. */
struct inlineMiniEmote {
    void Reset();                                         // expanded inline
    /** Begins the scene once the player has begun to move, unless it is too late. @ 0x82174988 */
    void Update();
    void RecordPointEnd();                                // @ 0x82174F70
    /** Chooses whether there is such a scene, and for which player. @ 0x82174AA0 */
    void Decide();

    float   m_beginTimes[2] = {};                         // +0x00  of the animation, by player; 0: not yet
    float   m_pointEndTime = 0.0f;                        // +0x08  0: not yet
    int32_t m_player = -1;                                // +0x0C  who is shown
    float   m_minDelay = 0.2f;                            // +0x10  after the end of the point
    float   m_maxDelay = 0.9f;                            // +0x14
};

/**
 * pongInlineCinematics — vtables @ 0x82036214 and, for the messages, 0x82036298; at *0x82606424
 *
 * It asks for a scene when something happens that has one. The scene waits in the second camera until its time has
 * come, then it moves into the first.
 */
class pongInlineCinematics : public xmlDataNode, public pongMessageSink {
public:
    pongInlineCinematics();                               // @ 0x82169560
    ~pongInlineCinematics() override;                     // [0]  @ 0x82169658; through pongMessageSink 0x8216BBE8
    bool IsType(uint32_t typeId) const override;          // [20] @ 0x82169528
    void RegisterFields() override {}                     // [21]
    const char* GetTypeName() const override;             // [22] @ 0x821694B0
    /** Creates the object for the reader of game data. @ 0x821694C0 */
    static xmlNode* CreateObject();

    virtual void Create();                                // [23] @ 0x821696D8
    virtual void Reset();                                 // [25] @ 0x821699A0
    virtual void Update();                                // [27] @ 0x82169818

    void OnMessage(const pongMessage* pMessage) override;    // [1] of the second vtable  @ 0x82169A98

    /** Whether the time is after the first and not after the fifth step. @ 0x8216EA00 */
    bool IsRunning() const;
    /** Whether a scene has been asked for that has not begun. @ 0x82169408 */
    bool IsWaiting() const;
    /** False if it would come too late. @ 0x82174D48 */
    bool RequestMiniEmote(int player);

    inlineCameraMgr m_camera;                             // +0x0020  the scene that is shown
    inlineCameraMgr m_nextCamera;                         // +0x1840  the one that waits
    bool            m_isPlayerNear[2] = {};               // +0x3060  by player, when something happened to it last
    int32_t         m_lastPlayer = 0;                     // +0x3064  who hit the ball last
    bool            m_isRallyThresholdReached = false;    // +0x3068
    float           m_pointEndTime = 0.0f;                // +0x306C  or when a scene was cut to
    float           m_outDistance = 0.09f;                // +0x3070  a ball that passes the table closer is not shown
    float           m_missHeight = 0.3f;                  // +0x3074  added for a player who has to reach up
    float           m_reachHeight = 0.0f;                 // +0x3078  what is higher than this above the player
    inlineMiniEmote m_miniEmote;                          // +0x307C
    float           m_time;                               // +0x3094  of the game, set by Reset
    int32_t         m_resetCountdown = 0;                 // +0x3098  frames
    float           m_lastTimes[14] = {};                 // +0x309C  by type of scene, used for lunges only

private:
    void UpdateCameras();                                 // @ 0x821698D0
    // They return true if the message has been dealt with.
    bool HandleServe(const pongMessage* pMessage);        // @ 0x82169E00
    bool HandleBallPath(const pongMessage* pMessage);     // @ 0x8216A308  the net and balls that go out
    bool HandleSwing(const pongMessage* pMessage);        // @ 0x8216AB30  swings, misses and the edge of the table
    /** Takes a scene of the edge back when the ball is hit after all. @ 0x8216B7F0 */
    bool CancelTableEdge(const pongMessage* pMessage);

    // Expanded inline in the original.
    bool RequestTableEdge(float time);
    bool RequestMiss(float time, int player, bool isNear, bool isBack);
};
static_assert(sizeof(void*) != 4 || (offsetof(pongInlineCinematics, m_time) == 0x3094 &&
                                     sizeof(pongInlineCinematics) == 0x30E0),
              "pongInlineCinematics layout");
