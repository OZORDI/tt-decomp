/**
 * pong_sound_tracker.hpp — pongSoundTracker
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/audio/aud_control.hpp"

/** The part of a player that a sound follows. */
enum pongSoundPoint : int32_t {
    kPongSoundPaddle = 0,
    kPongSoundUpperBody = 1,
    kPongSoundCreature = 2,
    kPongSoundFeet = 3,       // between two parts of the player, for footsteps
};

/** pongSoundTracker, 0x184 bytes. The name comes from debug messages. Moves sounds along with the players. */
class pongSoundTracker {
public:
    bool Play(const char* pName, rage::audControlGroup* pGroup, int32_t player, pongSoundPoint point,
              float volume);                                                                      // @ 0x821BC840
    void Update();                                                                                // @ 0x821BCA00

    struct Sound {
        int32_t             m_player;    // +0x00
        pongSoundPoint      m_point;     // +0x04
        rage::audControl3d* m_pControl;  // +0x08  from the pool of the audio manager
    };

    Sound   m_sounds[32];     // +0x00
    int32_t m_numSounds = 0;  // +0x180
};
