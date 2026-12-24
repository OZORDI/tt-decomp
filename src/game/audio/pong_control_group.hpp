/**
 * pong_control_group.hpp — groups of sounds whose volume follows the options and the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/audio/aud_control.hpp"

/** The groups of pongAudioManager. */
enum pongControlGroupId : int32_t {
    kPongGroupMusic = 0,
    kPongGroupAmbience = 1,
    kPongGroupRoomTone = 2,
    kPongGroupSpeech = 3,
    kPongGroupEmote = 4,
    kPongGroupAnnouncer = 5,
    kPongGroupNarrator = 6,
    kPongGroupCrowd = 7,
    kPongGroupCallout = 8,
    kPongGroupBall = 9,
    kPongGroupFootwork = 10,
    kPongGroupUi = 11,
    kPongGroupHud = 12,
    kPongGroupFoley = 13,
    kPongGroupRallyEffects = 14,
    kPongGroupCrowdEffects = 15,
};

/** Volumes that the player can set, in the order of the options. */
enum pongVolumeOption : int32_t {
    kPongVolumeMusic = 0,
    kPongVolumeEffects = 1,
    kPongVolumeSpeech = 2,
    kPongVolumeAnnouncer = 3,
    kPongVolumeCrowd = 4,
};

/** Moves a factor towards a level and, when nothing asks for that level any more, back to the normal one. */
struct pongVolumeFade {
    // All inlined in the original.
    void Request(float target, float rate, float returnRate);
    void Return();
    bool Update();
    void Set(float value);

    float m_rate = 1.0f;         // +0x00  per second
    float m_target = 1.0f;       // +0x04
    float m_value = 1.0f;        // +0x08
    float m_returnRate = 1.0f;   // +0x0C
    float m_normal = 1.0f;       // +0x10
    bool  m_isRequested = false;  // +0x14  in this frame
    bool  m_isLogged;            // +0x15  only that of the last fade is used, for all fades of a group
};

/** pongControlGroup  [vtable @ 0x8203BC28] */
class pongControlGroup : public rage::audControlGroup {
public:
    /** @ 0x821B3CC8 */
    static pongControlGroup* Create(bool muteOnPause, const char* pName, pongControlGroupId id,
                                    pongVolumeOption option);

    void PostLoad() override;                          // [4] @ 0x821B6748
    float GetMasterVolume() const override;            // [8] @ 0x821B6800
    float GetDirectVolume() const override;            // [9] @ 0x821B69C8
    float GetReverbVolume() const override;            // [10] @ 0x821B6A60
    float GetEffectVolume() const override;            // [11] @ 0x821B6AF8
    void RegisterParameters(void* pRecord) override;   // [12] @ 0x821B67F8

    static void UpdateAll(bool onlyContinue);          // @ 0x821B7480

    pongControlGroupId m_id;                 // +0x40
    pongVolumeOption   m_option;             // +0x44
    pongVolumeFade     m_masterFade;         // +0x48
    pongVolumeFade     m_directFade;         // +0x60
    pongVolumeFade     m_reverbFade;         // +0x78
    pongVolumeFade     m_effectFade;         // +0x90  never requested

private:
    pongControlGroup(bool muteOnPause, const char* pName, pongControlGroupId id, pongVolumeOption option)
        : audControlGroup(muteOnPause, pName), m_id(id), m_option(option) {
        m_effectFade.m_isLogged = false;
    }

    void RequestSlowMotionFades();                     // @ 0x821B6B90
    void RequestFocusFades();                      // @ 0x821B6E58
    void UpdateFades(bool onlyContinue);               // @ 0x821B7038
};
static_assert(sizeof(pongVolumeFade) == 0x18, "layout");

// What has happened in this frame. pongAudioManager and others set these flags;
// pongControlGroup::UpdateAll clears them.
extern bool g_audIsEmoteActive;      // @ 0x82606471  with the next but two: the music and the crowd fade
extern bool g_audIsSlowMotion;     // @ 0x82606472
extern bool g_audIsReplayMix;      // @ 0x82606473  the rally effects fade
extern bool g_audIsPostPointMix;   // @ 0x82606484
extern bool g_audIsGameMix;        // @ 0x82606486  the ambience fades, unless the level is unlockable
extern bool g_audIsLevelUnlockable;  // @ 0x82606487
