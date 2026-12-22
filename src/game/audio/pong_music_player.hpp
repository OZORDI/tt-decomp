/**
 * pong_music_player.hpp — pongMusicPlayer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/audio/aud_control.hpp"

/** Music for a part of the game. Many types only play in levels of the right kind; UN is an unlockable level. */
enum pongMusicType : int32_t {
    kPongMusicAny = -1,             // for IsPlaying
    kPongMusicFrontend = 0,
    kPongMusicUnlockableLow = 1,
    kPongMusicUnlockableMedium = 2,
    kPongMusicUnlockableHigh = 3,
    kPongMusicUnlockable = 4,
    kPongMusicGameEnd = 5,
    kPongMusicMatchEnd = 6,
    kPongMusicIntro = 7,            // the IntroMusic of the level
    kPongMusicReplay = 8,
    kPongMusicReplayEnd = 9,
    kPongMusicCharacterView = 10,
    kPongMusicTraining = 11,
    kPongMusicRally = 12,
};

/** pongMusicPlayer, 0xC bytes. The name comes from debug messages. */
class pongMusicPlayer {
public:
    void Play(pongMusicType type, int32_t character);  // @ 0x821B8230
    void Stop();                                       // @ 0x821B8598
    bool IsPlaying(pongMusicType type) const;          // @ 0x821B8600
    void Update();                                     // @ 0x821B8680

    rage::audControl* m_pControl = nullptr;            // +0x00  from the pool of the audio manager
    pongMusicType     m_type = kPongMusicFrontend;     // +0x04
    int32_t           m_lastUnlockableType = 1;        // +0x08  last of the types 1 to 4 that was requested
};
