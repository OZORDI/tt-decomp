/**
 * player_anim_state.cpp - animation queries made by the player state
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/data/gd_game_data.hpp"
#include "game/player/pong_player.hpp"
#include "pcr_anim_blenders.hpp"
#include "platform/host_address.h"
#include "rage/animation/anim_math.hpp"
#include "rage/sys_param.hpp"

#include <cstring>

extern "C" void nop_8240E6D0(const char* format, ...);          // @ 0x8240E6D0

extern sysParam g_optionNoFace;  // @ 0x825C9EB0
extern uint8_t g_faceAnimDirty;  // @ 0x82606324

/**
 * pcrFaceAnimBlender_StartPostPoint @ 0x820CC490 | size: 0x114
 *
 * The name comes from the debug text; the argument is the player state that
 * owns both blenders. The face clip is looked up by the name of the body clip.
 */
bool pcrFaceAnimBlender_StartPostPoint(void* playerStatePtr) {
    pongPlayer* playerState = static_cast<pongPlayer*>(playerStatePtr);
    // pong_player.hpp declares this member with a different, partial type.
    pcrPostPointBlender* bodyBlender = reinterpret_cast<pcrPostPointBlender*>(playerState->m_pCreatureState2);

    float motion[4];
    const bool started = bodyBlender->Start(nullptr, motion, 0.0f);
    if (!started) {
        return false;
    }

    pcrFaceAnimBlender* faceBlender =
        static_cast<pcrFaceAnimBlender*>(HostPointer(playerState->m_unk084));
    if (faceBlender == nullptr) {
        return started;
    }
    const char* bodyClipName = nullptr;
    if (bodyBlender->m_activeEmote >= 0) {
        bodyClipName = bodyBlender->m_emotes.m_data[bodyBlender->m_activeEmote]->m_clip->m_name;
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
        nop_8240E6D0("pcrFaceAnimBlender::StartPostPoint - body=(%s) face=(%s)", bodyClipName,
                     faceBlender->m_active->m_name);
    }
    return started;
}

// TODO: these go, with pongAnimState and pongCreatureState, when pong_player.hpp declares the classes of the blenders.
void pcrAnimState_ComputePosition(vec3* outMotion, pongAnimState* state) {
    *outMotion = reinterpret_cast<pcrJunkSwingBlender*>(state)->GetMotion();
}
bool pongAnimState_StartClip(void* state, float startTime) {
    return static_cast<pcrJunkSwingBlender*>(state)->Start(startTime);
}
void pongAnimState_Update(pongAnimState* state) {
    reinterpret_cast<pcrJunkSwingBlender*>(state)->Update();
}
float pongAnimState_GetEndPhase(const pongAnimState* state) {
    return reinterpret_cast<const pcrJunkSwingBlender*>(state)->GetBlendOutPhase();
}
void crAnimBlenderState_Init(void* player) {
    static_cast<rage::crAnimPlayer*>(player)->Init();
}
