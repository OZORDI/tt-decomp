/**
 * pong_sound_tracker.cpp — pongSoundTracker
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "pong_sound_tracker.hpp"

#include "pong_audio_data.hpp"
#include "pong_audio_manager.hpp"
#include "game/ball/pong_paddle.hpp"
#include "rage/audio/aud_control_pool.hpp"
#include "rage/debug_log.h"
#include "rage/audio/aud_control_mgr.hpp"

/** @ 0x821BCB20 | size: 0x18 — a jump table with the cases 0x821BCB48, 0x821BCB7C, 0x821BCBAC and 0x821BCBD0. */
static void GetSoundPosition(int32_t player, rage::audVector* pPosition, pongSoundPoint point) {
    switch (point) {
        case kPongSoundPaddle:
            *pPosition = reinterpret_cast<const rage::audVector&>(plrPlayerMgr::GetPlayer(player)->m_pPaddle->m_matrix.m_aRows[3]);
            break;
        case kPongSoundUpperBody:
            *pPosition = GetAttachmentPosition(plrPlayerMgr::GetPlayer(player), gdCrData::ATTACHMENT_NECK);
            break;
        case kPongSoundCreature:
            *pPosition = GetCreaturePosition(player);
            break;
        case kPongSoundFeet: {
            const pongPlayer* const pPlayer = plrPlayerMgr::GetPlayer(player);
            const rage::audVector& first = GetAttachmentPosition(pPlayer, gdCrData::ATTACHMENT_ANKLE_L);
            const rage::audVector& second = GetAttachmentPosition(pPlayer, gdCrData::ATTACHMENT_ANKLE_R);
            *pPosition = {(first.x + second.x) * 0.5f, (first.y + second.y) * 0.5f, (first.z + second.z) * 0.5f,
                          (first.w + second.w) * 0.5f};
            break;
        }
    }
}

/** pongSoundTracker::Play @ 0x821BC840 | size: 0x1BC */
bool pongSoundTracker::Play(const char* pName, rage::audControlGroup* pGroup, int32_t player, pongSoundPoint point,
                            float volume) {
    const pongAudioManager* const pManager = static_cast<const pongAudioManager*>(g_pAudioManager);
    rage::audControl3d* const pControl =
        pManager->m_pControlPool ? static_cast<rage::audControl3d*>(pManager->m_pControlPool->Get(true, false))
                                 : nullptr;
    if (!pControl) {
        rage_DebugLog("[pongSoundTracker] Unable to allocate a 3d control for %s", pName);
        return false;
    }
    if (!pControl->SetSound(pName)) {
        rage_DebugLog("[pongSoundTracker] Unable to find sound %s", pName);
        pManager->m_pControlPool->Release(pControl);
        return false;
    }

    pControl->SetVolume(IsFarFromCamera(player) ? volume * 0.5f : volume);
    audControl_SetGroup(pControl, pGroup);
    pControl->SetDistances(150.0f, 151.0f);
    rage::audVector position;
    GetSoundPosition(player, &position, point);
    pControl->SetPosition(position);
    pControl->Play();
    m_sounds[m_numSounds++] = {player, point, pControl};
    return true;
}

/** pongSoundTracker::Update @ 0x821BCA00 | size: 0x11C */
void pongSoundTracker::Update() {
    for (int32_t i = 0; i < m_numSounds; ++i) {
        const Sound& sound = m_sounds[i];
        if (sound.m_pControl->IsActive() && plrPlayerMgr::GetPlayer(sound.m_player)) {
            rage::audVector position;
            GetSoundPosition(sound.m_player, &position, sound.m_point);
            sound.m_pControl->SetPosition(position);
        } else {
            static_cast<pongAudioManager*>(g_pAudioManager)->m_pControlPool->Release(sound.m_pControl);
            // The original also copies the entry behind the last one.
            for (int32_t j = i; j < m_numSounds; ++j) {
                m_sounds[j] = m_sounds[j + 1];
            }
            --m_numSounds;
            --i;
        }
    }
}
