/**
 * pong_audio_effect_manager.hpp — pongAudioEffectManager
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/audio/aud_control.hpp"

/**
 * pongAudioEffectManager, 0x10C bytes. The name comes from debug messages.
 *
 * Sets the parameters of the mixer's effects. While a player has focus, low-pass filters muffle most sounds.
 */
class pongAudioEffectManager {
public:
    pongAudioEffectManager();                        // @ 0x821B7578
    void InitSounds();                               // @ 0x821B7710
    void SetAnnouncerEffect();                       // @ 0x821B7818
    void SetVoiceEffect();                           // @ 0x821B7920
    void Update();                                   // @ 0x821B7A28
    void StopDeepRally(int32_t player, int32_t reason);  // @ 0x821B7E58
    void BypassFocusFilters();                       // @ 0x821B7F38
    void SetMasteringEffect();                       // @ 0x821B8088

    static constexpr int32_t kNumFocusEffects = 6;

    bool             m_isFocusActive = false;        // +0x00
    bool             m_isBypassed = true;            // +0x01
    float            m_openingTarget = 0.0f;         // +0x04  1 without focus, 0 with full focus
    float            m_opening = 0.0f;               // +0x08  of the filters
    float            m_reservedAfterOpening = 1.0f;  // +0x0C  no reader found, purpose unknown
    float            m_reservedBeforeMasteringOption = 0.05f;  // +0x10  no reader found, purpose unknown
    int32_t          m_masteringOption = -1;         // +0x14  gdOptionsValues::m_speakers
    rage::audControl m_heartbeat;                    // +0x18
    rage::audControl m_deepRallyTones[2];            // +0x60  one per player
    int32_t          m_focusEffects[kNumFocusEffects];  // +0xF0
    bool             m_isHeartbeatOn = false;        // +0x108
    bool             m_reservedFlag = false;         // +0x109  purpose unknown
};

extern pongAudioEffectManager* g_pAudioEffectManager;  // @ 0x8271A7B4
