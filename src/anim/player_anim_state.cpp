/**
 * player_anim_state.cpp - animation queries made by the player state
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/creature/creature_slots.hpp"
#include "game/player/pong_player.hpp"
#include "pcr_anim_blenders.hpp"
#include "rage/animation/anim_math.hpp"

#include <cstring>

extern "C" void nop_8240E6D0(const char* format, ...);          // @ 0x8240E6D0
extern "C" void* atHashMap_Find(void* table, const void* key);  // @ 0x8234C208

extern const char* g_optionNoFace[];  // @ 0x825C9EB0  command line option "noface": name, value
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
        reinterpret_cast<pcrFaceAnimBlender*>(static_cast<uintptr_t>(playerState->m_unk084));
    if (faceBlender == nullptr) {
        return started;
    }
    const char* bodyClipName = nullptr;
    if (bodyBlender->m_activeEmote >= 0) {
        bodyClipName = bodyBlender->m_emotes.m_data[bodyBlender->m_activeEmote]->m_clip->m_name;
    }
    if (!faceBlender->m_isEnabled || g_optionNoFace[1]) {
        return started;
    }

    void* entry = atHashMap_Find(&faceBlender->m_postPointClips, bodyClipName);
    if (entry != nullptr) {
        if (faceBlender->m_active != nullptr) {
            faceBlender->m_active->m_phase = 0.0f;
            g_faceAnimDirty = 0;
        }
        faceBlender->m_active = *static_cast<ClipPlayer**>(entry);
        nop_8240E6D0("pcrFaceAnimBlender::StartPostPoint - body=(%s) face=(%s)", bodyClipName,
                     faceBlender->m_active->m_name);
    }
    return started;
}

/**
 * pcrAnimState_ComputePosition @ 0x820DC938 | size: 0x104
 *
 * How far the running clip of an animation state moved the creature in the
 * last update, zero once m_swingPhase is above zero. The result is mirrored
 * for a player on side 0.
 */
void pcrAnimState_ComputePosition(vec3* outMotion, pongAnimState* animState) {
    outMotion->x = outMotion->y = outMotion->z = 0.0f;  // the fourth lane is left alone
    if (!(animState->m_swingPhase <= 0.0f)) {
        return;
    }

    // pong_player.hpp declares the player at +0x10 only by its first word.
    const AnimPlayer& player = *reinterpret_cast<const AnimPlayer*>(&animState->m_pAnimSubState);
    QuatPose motion = {};
    if (player.HasClip()) {
        const AnimClip* clip = player.GetClip();
        AnimClip_GetMoverMotion(clip, clip->m_duration * player.m_phase,
                                (player.m_phase - player.m_previousPhase) * clip->m_duration, &motion);
    }

    int32_t playerIndex;
    std::memcpy(&playerIndex, animState->_pad198, sizeof(playerIndex));
    float* out = reinterpret_cast<float*>(outMotion);
    const float* flip = reinterpret_cast<const float*>(&g_hitVectorFlip);
    const bool mirror = reinterpret_cast<const CreatureSlots*>(g_pGameData)->m_courtSide[playerIndex] == 0;
    for (int i = 0; i < 4; ++i) {
        out[i] = mirror ? flip[i] - motion.m_translation[i] : motion.m_translation[i];
    }
}
