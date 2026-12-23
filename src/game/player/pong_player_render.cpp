/**
 * pong_player_render.cpp — drawing a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Every frame pongPlayer_Draw puts the player and what belongs to him into the
 * buckets; the render thread then calls the pongRenderable at +0x08 of the player.
 */

#include "pong_player_internal.hpp"

#include "game/ball/pong_paddle.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/pong_drawable.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_level_view.hpp"
#include "game/pong_shadow_map.hpp"
#include "graphics/fx_reticle.hpp"
#include "graphics/grc_draw.hpp"
#include "graphics/grc_state.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/sys_param.hpp"

using namespace pongGuest;

extern const char* g_optionNoPlayerDraw[];    // @ 0x825C9F28
extern void*    g_pDrawBucketManager;         // @ 0x826064F4
extern uint32_t g_phFrameIndex;               // @ 0x826065DC  the frame that is being filled
extern "C" void hudFlashBase_76F8_g(int group, int stage, void* texture);    // @ 0x820F76F8  selects a texture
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

pongDrawable* GetDrawable(const void* creature) {
    return ReadGuestPtr<pongDrawable>(ReadGuestPtr<void>(creature, 0xA0), 0x14);
}

/** For two buffered frames: set when the player was put somewhere else. */
uint8_t* JumpFlags(pongPlayer* player) {
    return &player->m_unk1E1;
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
        nop_8240E6D0("pongPlayer::Draw() - player is not active");
        return;
    }
    static_cast<pongShadowMap*>(g_pShadowMap)->m_bCastsShadow[player->m_inputSlotIdx][g_phFrameIndex] =
        FieldAt<uint8_t>(player->m_pOpponent, 0xD4) != 0;
    pongRenderable* const renderable = RenderableOf(player);
    renderable->m_lightGroup = 0;
    if (g_optionNoPlayerDraw[1] != nullptr) {
        return;
    }

    float distance = 0.0f;
    const void* const creature = player->m_pOpponent;
    if (creature != nullptr && FieldAt<uint8_t>(creature, 0xD4) != 0 && GetDrawable(creature) != nullptr) {
        uint8_t lod = 0;
        bool isVisible = true;
        if (!isFrontEnd) {
            const camBaseCS* const camera = static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pView->m_pCamera;
            const auto* const matrix =
                static_cast<const rage::cmMatrix34*>(MatchSlots()->m_pTransform[player->m_inputSlotIdx]);
            isVisible = GetDrawable(creature)->IsVisible(*matrix, *camera->m_pViewport, lod, &distance) != 0;
        }
        if (isVisible) {
            renderable->m_sortKey = distance;
            renderable->m_unk08   = lod;
            pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager), renderable,
                                    GetDrawable(player->m_pOpponent)->GetBucketMask(lod));
        } else {
            CallVirtual(renderable, 1);
        }
    }

    if (!PARAM_nopaddledraw.IsSet() && player->m_pLocoState2 != nullptr) {
        auto* const paddle = static_cast<pongPaddle*>(player->m_pLocoState2);
        paddle->m_hasJumped[g_phFrameIndex] = JumpFlags(player)[g_phFrameIndex];
        paddle->m_sortKey = distance;
        paddle->AddToBuckets(isFrontEnd);
    }
    for (void* const trail : player->m_pCreatureSlots) {
        if (trail != nullptr) {
            static_cast<pongRenderable*>(trail)->m_sortKey = 200.0f;
            CallVirtual(trail, 1);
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
    hudFlashBase_76F8_g(0, 0, g_pNoneTexture);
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
    static_cast<pongPaddle*>(player->m_pLocoState2)->m_lightGroup = side;
    const int32_t level = pongGetCurrentLevelIndex();
    return static_cast<const pongLevelView*>(xmlNodeStruct_GetChild(g_pLevelDataManager, level < 0 ? 0 : level))
        ->GetLights(side);
}

// Written out in pongPlayer_Render.
inline void pongPlayerShaderParams::Apply() const {
    if (m_player == nullptr) {
        return;
    }
    const void* const creature = m_player->m_pOpponent;
    if (creature == nullptr) {
        nop_8240E6D0("m_player->GetCreature()== NULL");
        return;
    }
    const pongDrawable* const drawable = GetDrawable(creature);
    if (drawable == nullptr) {
        nop_8240E6D0("m_player->GetCreature()->GetCreatureType()->GetModelRM() == NULL");
        return;
    }
    grmShaderGroup* const shaders = drawable->m_pShaders;
    if (shaders == nullptr) {
        return;
    }
    if (m_unk20 != 0) {
        shaders->SetVar(m_unk20, m_unk34 * m_unk28);
    }
    if (m_unk24 != 0) {
        shaders->SetVar(m_unk24, m_unk34);
    }
}

/** pongPlayer_Render @ 0x8218E6E8 | size: 0x178. Slot 0 of the pongRenderable at +0x08. */
void pongPlayer_Render(void* renderable, int bucket) {
    pongPlayer* const player = PlayerOf(renderable);
    if (!player->m_bActivated) {
        nop_8240E6D0("pongPlayer::Render() - player[%d] is not active", player->m_inputSlotIdx);
        return;
    }
    const grcLightGroup& lights = pongPlayer_GetLights(player);
    grcState_SetLightingGroup(lights);
    static_cast<pongGraphicsManager*>(g_phShadowState)->m_pShadowMap->SetShaderVars(player->m_inputSlotIdx + 1);
    const auto* const level = static_cast<const pongLevelView*>(
        xmlNodeStruct_GetChild(g_pLevelDataManager, pongGetCurrentLevelIndex()));
    if (level->m_unk0DD0[0]) {
        pongPlayer_DrawLights(player, lights);
    }
    player->m_pShaderParams->Apply();
    CallVirtual(static_cast<uint8_t*>(static_cast<void*>(player->m_pOpponent)) + 0x10, 0, bucket);
    JumpFlags(player)[g_phFrameCounter] = 0;
}

/**
 * pongPlayer_SaveDrawData @ 0x8218E860 | size: 0x30. Slot 1 of the pongRenderable at +0x08.
 *
 * Keeps the pose of the creature for the frame that is being filled.
 */
void pongPlayer_SaveDrawData(void* renderable) {
    pongPlayer* const player = PlayerOf(renderable);
    if (!player->m_bActivated) {
        nop_8240E6D0("pongPlayer::SaveDrawData() - player is not active");
        return;
    }
    CallVirtual(static_cast<uint8_t*>(static_cast<void*>(player->m_pOpponent)) + 0x10, 1);
}

/** 0x82199100, slot 0 of the vtable of the message sink at +0x04. */
void pongPlayer_ScalarDtorThunk(void* messageSink, int flags) {
    reinterpret_cast<pongPlayer*>(static_cast<uint8_t*>(messageSink) - 0x04)->ScalarDtor(flags);
}
