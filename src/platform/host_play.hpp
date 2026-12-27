/**
 * host_play.hpp — whether a person can play now
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A host that draws controls on the screen shows them only then.
 */
#pragma once

struct hostPlay_State {
    bool  m_isRunning = false;    // the person can walk, serve or hit
    bool  m_isCut = true;         // the match itself is not seen, or it stands still: a menu, a replay, a transition
    bool  m_isDrill = false;      // of the training, where a transition leads from one ball to the next one: no cut
    float m_focusMeter = 0.0f;    // his own, 0 to 1
    bool  m_isOnFire = false;     // the full meter is used now
};

/** Of the person at this controller. The game's thread, between two of its updates. */
hostPlay_State hostPlay_Get(int controller);
