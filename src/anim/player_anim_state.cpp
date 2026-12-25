/**
 * player_anim_state.cpp - animation queries made by pongBlender
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/data/gd_game_data.hpp"
#include "game/player/pong_blender.hpp"
#include "pcr_anim_blenders.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/sys_param.hpp"

#include <cstring>

extern "C" void rage_DebugLog(const char* format, ...);          // @ 0x8240E6D0

extern sysParam g_optionNoFace;  // @ 0x825C9EB0
extern uint8_t g_faceAnimDirty;  // @ 0x82606324

/**
 * pongBlender::StartPostPoint @ 0x820CC490 | size: 0x114
 *
 * The name comes from the debug text. The face clip is looked up by the name of
 * the body clip.
 */
bool pongBlender::StartPostPoint() {
    pcrPostPointBlender* const bodyBlender = m_postPointBlender;

    float motion[4];
    const bool started = bodyBlender->Start(nullptr, motion, 0.0f);
    if (!started) {
        return false;
    }

    pcrFaceAnimBlender* const faceBlender = m_faceBlender;
    if (faceBlender == nullptr) {
        return started;
    }
    const char* bodyClipName = nullptr;
    if (bodyBlender->m_activeEmote >= 0) {
        bodyClipName = bodyBlender->m_emotes[bodyBlender->m_activeEmote]->m_clip->m_name;
    }
    if (!faceBlender->m_isEnabled || g_optionNoFace.IsSet()) {
        return started;
    }

    ClipPlayer* const* const entry = faceBlender->m_postPointClips.Find(bodyClipName);
    if (entry != nullptr) {
        if (faceBlender->m_active != nullptr) {
            faceBlender->m_active->m_phase = 0.0f;
            g_faceAnimDirty = 0;
        }
        faceBlender->m_active = *entry;
        rage_DebugLog("pcrFaceAnimBlender::StartPostPoint - body=(%s) face=(%s)", bodyClipName,
                      faceBlender->m_active->m_name);
    }
    return started;
}
