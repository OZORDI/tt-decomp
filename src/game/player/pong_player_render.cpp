/**
 * pong_player_render.cpp — drawing a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Every frame pongPlayer_Draw puts the player and what belongs to him into the
 * buckets; the render thread then calls the pongRenderable at +0x08 of the player.
 */

#include "pong_player_internal.hpp"
#include "game/creature/pong_creature.hpp"

#include "game/ball/pong_paddle.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/pong_drawable.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_level_view.hpp"
#include "game/pong_shadow_map.hpp"
#include "graphics/fx_ball_trail.hpp"
#include "graphics/fx_reticle.hpp"
#include "graphics/grc_draw.hpp"
#include "graphics/grc_state.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/sys_param.hpp"

using namespace pongGuest;

extern sysParam g_optionNoPlayerDraw;  // @ 0x825C9F28
extern void*    g_pDrawBucketManager;         // @ 0x826064F4
extern uint32_t g_phFrameIndex;               // @ 0x826065DC  the frame that is being filled
extern "C" void grcState_SetTexture(int group, int stage, void* texture);    // @ 0x820F76F8 (was hudFlashBase_76F8_g)  selects a texture
extern grcTexture* g_pNoneTexture;            // @ 0x825EBA20

extern sysParam PARAM_nopaddledraw;
sysParam PARAM_nopaddledraw("nopaddledraw");    // @ 0x825CAF40

namespace {

/** The pongRenderable of a player. */
pongRenderable* RenderableOf(pongPlayer* player) {
    return reinterpret_cast<pongRenderable*>(reinterpret_cast<uint8_t*>(player) + 0x08);
}

pongPlayer* PlayerOf(void* renderable) {
    return reinterpret_cast<pongPlayer*>(static_cast<uint8_t*>(renderable) - 0x08);
}

pongDrawable* GetDrawable(const pongCreature* creature) {
    return creature->m_type->m_drawable;
}

uint8_t ToByte(float value) {
    const float limited = value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
    return static_cast<uint8_t>(static_cast<int32_t>(limited * 255.0f));    // @ 0x82079BE0
}

uint32_t PackColor(const FXLConstant& color) {
    // The original calls 0x8223F758, which is in ui/hud_front_end_lists.cpp.
    return 0xFF000000u | ToByte(color.f[0]) << 16 | ToByte(color.f[1]) << 8 | ToByte(color.f[2]);
}

}  // namespace

/** pongPlayer_Draw @ 0x8218E1E0 | size: 0x258. In the menus he is drawn even if the camera does not see him. */
void pongPlayer_Draw(pongPlayer* player, bool isFrontEnd) {
    if (!player->m_bActivated) {
        rage_DebugLog("pongPlayer::Draw() - player is not active");
        return;
    }
    static_cast<pongShadowMap*>(g_pShadowMap)->m_bCastsShadow[player->m_inputSlotIdx][g_phFrameIndex] =
        player->m_creature->m_isVisible != 0;
    pongRenderable* const renderable = RenderableOf(player);
    renderable->m_lightGroup = 0;
    if (g_optionNoPlayerDraw.IsSet()) {
        return;
    }

    float distance = 0.0f;
    const pongCreature* const creature = player->m_creature;
    if (creature != nullptr && creature->m_isVisible != 0 && GetDrawable(creature) != nullptr) {
        uint8_t lod = 0;
        bool isVisible = true;
        if (!isFrontEnd) {
            const camBaseCS* const camera = static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pView->m_pCamera;
            const auto* const matrix =
                MatchSlots()->m_pPlayerMatrices[player->m_inputSlotIdx];
            isVisible = GetDrawable(creature)->IsVisible(*matrix, *camera->m_pViewport, lod, &distance) != 0;
        }
        if (isVisible) {
            renderable->m_sortKey = distance;
            renderable->m_lod     = lod;
            pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager), renderable,
                                    GetDrawable(player->m_creature)->GetBucketMask(lod));
        } else {
            CallVirtual(renderable, 1);
        }
    }

    if (!PARAM_nopaddledraw.IsSet() && player->m_pPaddle != nullptr) {
        auto* const paddle = static_cast<pongPaddle*>(player->m_pPaddle);
        paddle->m_hasJumped[g_phFrameIndex] = player->m_isPoseNew[g_phFrameIndex];
        paddle->m_sortKey = distance;
        paddle->AddToBuckets(isFrontEnd);
    }
    for (fxTrail* const trail : player->m_pTrails) {
        if (trail != nullptr) {
            trail->m_sortKey = 200.0f;
            trail->SaveDrawData();
        }
    }
    if (player->m_pReticle != nullptr) {
        CallVirtual(player->m_pReticle, 3);
    }
}

/** pongPlayer_DrawLights @ 0x8218E438 | size: 0x18C (was hudFlashBase_E438_g). A box where each of the lights is. */
static void pongPlayer_DrawLights(const pongPlayer*, const grcLightGroup& lights) {
    constexpr int kLightCount = 3;
    grcSetLighting(0);
    grcState_SetTexture(0, 0, g_pNoneTexture);
    grcState_FlushIfNeeded();
    for (int i = 0; i < kLightCount; ++i) {
        alignas(16) rage::cmMatrix34 matrix = {};
        matrix.m_aRows[0].x = 1.0f;
        matrix.m_aRows[1].y = 1.0f;
        matrix.m_aRows[2].z = 1.0f;
        const FXLConstant& position = lights.m_lights[i].m_position;
        matrix.m_aRows[3] = {position.f[0], position.f[1], position.f[2], position.f[3]};
        const rage::cmVec4 size = {0.25f, 0.25f, 0.25f, 0.0f};
        grcDrawBox(size, matrix, PackColor(lights.m_lights[i].m_color));
    }
    grcSetLighting(2);
}

/** pongPlayer_GetLights @ 0x8218E640 | size: 0xA8 (was game_E640). The two sides of the table have their own lights. */
const grcLightGroup& pongPlayer_GetLights(pongPlayer* player) {
    const int side = pongPlayer_IsOnFarSide(player) ? 1 : 0;
    static_cast<pongPaddle*>(player->m_pPaddle)->m_lightGroup = side;
    const int32_t level = pongGetCurrentLevelIndex();
    return g_pLevelDataManager->GetLevel(level < 0 ? 0 : level)->GetLights(side);
}

// Written out in pongPlayer_Render.
inline void pongPlayerShaderParams::Apply() const {
    if (m_player == nullptr) {
        return;
    }
    const pongCreature* const creature = m_player->m_creature;
    if (creature == nullptr) {
        rage_DebugLog("m_player->GetCreature()== NULL");
        return;
    }
    const pongDrawable* const drawable = GetDrawable(creature);
    if (drawable == nullptr) {
        rage_DebugLog("m_player->GetCreature()->GetCreatureType()->GetModelRM() == NULL");
        return;
    }
    grmShaderGroup* const shaders = drawable->m_pShaders;
    if (shaders == nullptr) {
        return;
    }
    if (m_scaledSweatVar != 0) {
        shaders->SetVar(m_scaledSweatVar, m_sweat * m_sweatScale);
    }
    if (m_sweatVar != 0) {
        shaders->SetVar(m_sweatVar, m_sweat);
    }
}

/** pongPlayer_Render @ 0x8218E6E8 | size: 0x178. Slot 0 of the pongRenderable at +0x08. */
void pongPlayer_Render(void* renderable, int bucket) {
    pongPlayer* const player = PlayerOf(renderable);
    if (!player->m_bActivated) {
        rage_DebugLog("pongPlayer::Render() - player[%d] is not active", player->m_inputSlotIdx);
        return;
    }
    const grcLightGroup& lights = pongPlayer_GetLights(player);
    grcState_SetLightingGroup(lights);
    static_cast<pongGraphicsManager*>(g_phShadowState)->m_pShadowMap->SetShaderVars(player->m_inputSlotIdx + 1);
    if (g_pLevelDataManager->GetLevel(pongGetCurrentLevelIndex())->m_drawsLights) {
        pongPlayer_DrawLights(player, lights);
    }
    player->m_pShaderParams->Apply();
    phUpdateObject& creature = *player->m_creature;
    creature.Render(bucket);
    player->m_isPoseNew[g_phFrameCounter] = 0;
}

/**
 * pongPlayer_SaveDrawData @ 0x8218E860 | size: 0x30. Slot 1 of the pongRenderable at +0x08.
 *
 * Keeps the pose of the creature for the frame that is being filled.
 */
void pongPlayer_SaveDrawData(void* renderable) {
    pongPlayer* const player = PlayerOf(renderable);
    if (!player->m_bActivated) {
        rage_DebugLog("pongPlayer::SaveDrawData() - player is not active");
        return;
    }
    phUpdateObject& creature = *player->m_creature;
    creature.SaveDrawData();
}

/** 0x82199100, slot 0 of the vtable of the message sink at +0x04. */
void pongPlayer_ScalarDtorThunk(void* messageSink, int flags) {
    reinterpret_cast<pongPlayer*>(static_cast<uint8_t*>(messageSink) - 0x04)->ScalarDtor(flags);
}
