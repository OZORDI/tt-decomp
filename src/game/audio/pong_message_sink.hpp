/**
 * pong_message_sink.hpp — the sounds for the messages of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>

#include "../match/pong_context.hpp"

/**
 * audMsgSink, 0x4C bytes  [vtable @ 0x8203C750]
 *
 * Plays the sounds for most messages at once. The end of a point causes several messages, which are only recorded;
 * Update then picks the reactions of the announcer and of the crowd.
 */
class audMsgSink : public pongMessageSink {
public:
    audMsgSink();                                          // @ 0x821BE828
    void Process(const pongMessage* pMessage) override;  // [1] @ 0x821BEA98
    void Update();                                         // @ 0x821C25E0

private:
    /** What has been announced since the last Update. */
    struct Results {
        bool m_hasScored[2];         // +0x08  one per player
        bool m_hasWonGame[2];        // +0x0A  one per player
        bool m_isTie;                // +0x0C
        bool m_isMatchOver;          // +0x0D
        bool m_isServeLet;           // +0x0E
        bool m_isDeuce;              // +0x0F
        bool m_isServiceAce;         // +0x10
        bool m_isServeFault;         // +0x11
    };
    /** What has happened since the last hit. */
    struct RallyEvents {
        bool m_hasMissedExtremeAngle;  // +0x12
        bool m_hasMissedTableEdge;     // +0x13
        bool m_hasMissedLunge;         // +0x14
        bool m_hasMissedFarLunge;      // +0x15
        bool m_hasMissedFocusShot;     // +0x16
        bool m_hasMissedSoftShot;      // +0x17
        bool m_isDoubleBounce;         // +0x18
        bool m_hasBallHitPlayer;       // +0x19
        bool m_hasHitNet;              // +0x1A
        bool m_isServeFault;           // +0x1B
        bool m_hasHitTableEdge;        // +0x1C
        bool m_wasCloseToTable;        // +0x1D  when the ball fell below the table
        bool m_reservedAfterCloseToTable;  // +0x1E  never set
        bool m_hasWhiffed;             // +0x1F
        bool m_isSoftShotLanded;       // +0x20
        bool m_isSlamShotLanded;       // +0x21
    };

    // Parts of OnMessage, one for each group of messages.
    void OnBallMessage(const pongMessage& message);
    void OnGameMessage(const pongMessage& message);
    void OnPlayerMessage(const pongMessage& message);
    void OnAudioMessage(const pongMessage& message);
    void OnUiMessage(const pongMessage& message);
    void OnSceneMessage(const pongMessage& message);
    void OnIntensityMessage(const pongMessage& message);
    void OnInlineMessage(const pongMessage& message);
    void OnTrainingMessage(const pongMessage& message);
    void OnFaceMessage(const pongMessage& message);

    // Parts of Update.
    void ReactToPoint();
    void UpdateTimers();
    void UpdateSceneCallouts();

    bool        m_canStartRallyMusic = true;  // +0x04  not yet done in this rally
    bool        m_hasPostPointCallout = false;  // +0x05  a fan has commented on the scene after the point
    bool        m_hasAnticipationCallout = false;  // +0x06  the same for the scene before a serve
    bool        m_isPostPointScene = false;   // +0x07
    Results     m_results = {};               // +0x08
    RallyEvents m_rally = {};                 // +0x12
    int32_t     m_pauseCount = 0;             // +0x24
    int32_t     m_server = 0;                 // +0x28  a player
    float       m_reservedTime = 0.0f;        // +0x2C  written like m_quietTime, but never read
    float       m_quietTime = 0.0f;           // +0x30  seconds since the last hit; the fans get bored
    float       m_postPointCalloutDelay = 0.0f;  // +0x34  seconds, as are the next ones
    float       m_anticipationCalloutDelay = 0.0f;  // +0x38
    float       m_calloutDelay;               // +0x3C
    float       m_noiseDelay = 3.0f;          // +0x40
    float       m_specialNoiseDelay;          // +0x44
    float       m_superSpecialNoiseDelay;     // +0x48
};
static_assert(sizeof(audMsgSink) == 0x4C || sizeof(void*) != 4, "audMsgSink size");
