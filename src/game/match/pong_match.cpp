/**
 * pong_match.cpp — the ball prediction of a match is cleared
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/pong_lerp_queue.hpp"
#include "physics/ph_bound_layout.hpp"

/**
 * gdBallPredictManager_ResetPrediction @ 0x821D3860 | size: 0x84 (was game_3860)
 *
 * Clears the corrected path of the ball. Its callback for samples that are due becomes the empty function, with this
 * object as the argument.
 */
void gdBallPredictManager_ResetPrediction(void* gameState, int, const char* caller) {
    void (*const doNothing)(void*, void*) = [](void*, void*) {};  // @ 0x8240E6D0

    gdBallPredictData* const path = static_cast<gdBallPredictManager*>(gameState)->GetCorrectedPath();
    path->Reset(caller);

    netCallback onSampleExpired;
    onSampleExpired.m_object = gameState;
    onSampleExpired.m_function = reinterpret_cast<void*>(doNothing);
    onSampleExpired.m_kind = netCallback::kWithEvent;
    path->m_onSampleExpired = onSampleExpired;
}
