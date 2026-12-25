/**
 * pong_speech_player.hpp — pongSpeechPlayer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/random_order.hpp"
#include "rage/audio/aud_control.hpp"

/** pongSpeechPlayer, 0xB0 bytes. The name comes from debug messages. Speech of the players and of the fans. */
class pongSpeechPlayer {
public:
    /** Kinds of callouts of a fan for one of the players. The names of the cues contain ADM and ENC. */
    enum FanCallout : int32_t {
        kFanCalloutForScore = 0,  // admiration or encouragement, depending on the score
        kFanAdmiration = 1,
        kFanEncouragement = 2,
    };

    pongSpeechPlayer();                                                      // @ 0x821C34D8
    ~pongSpeechPlayer();                                                     // @ 0x821C37E8
    pongSpeechPlayer(const pongSpeechPlayer&) = delete;
    pongSpeechPlayer& operator=(const pongSpeechPlayer&) = delete;

    void Stop();                                                             // @ 0x821C38E8
    void StopEmotes();                                                       // @ 0x821C39B8
    void SayShutUp();                                                        // @ 0x821C3A48
    bool CalloutForPlayer(int32_t player, FanCallout kind, int32_t reason);  // @ 0x821C3B30
    void CalloutBoredom(int32_t position, int32_t cue);                      // @ 0x821C3E20
    bool RequestHeckle(int32_t player);                                      // @ 0x821C3EE0
    bool CanHeckle(int32_t player) const;                                    // @ 0x821C3FA8
    void Heckle(int32_t position, int32_t cue);                              // @ 0x821C41B8
    bool Callout(int32_t position, const char* pSound);                      // @ 0x821C4260
    void DoSwingSpeech(int32_t player, const char* pCue);                    // @ 0x821C4438
    void DoEmoteSpeech(int32_t player, const char* pCue, uint32_t flags);    // @ 0x821C45B8
    void Update();                                                           // @ 0x821C46E8
    void PlaceFans();                                                        // @ 0x821C4978

    static constexpr int32_t kNumFans = 7;

    struct Fan {
        float x, y, z;
        float m_volume;
    };

    rage::audControl3d* m_apSwingControls[2];     // +0x00  one per player
    rage::audControl3d* m_pCalloutControl;        // +0x08  from the pool of the audio manager
    rage::audControl*   m_apEmoteControls[2];     // +0x0C  one per player
    // Positions are numbers of fans from 1. The numbers of the cues also start at 1.
    aRandomizer         m_calloutPositions;       // +0x14
    aRandomizer         m_boredomPositions;       // +0x28
    aRandomizer         m_boredomCues;            // +0x3C
    aRandomizer         m_hecklePositions;        // +0x50
    aRandomizer         m_heckleCues;             // +0x64
    aRandomizer         m_fanDirections;          // +0x78  numbers from 0
    bool                m_isBoredomCallout;       // +0x8C  the last callout was one out of boredom
    int32_t             m_lastBoredomPosition;    // +0x90
    Fan*                m_pFans;                  // +0x94
    float               m_calloutMessageDelay;    // +0x98  seconds
    rage::audVector     m_calloutPosition;        // +0xA0
};
