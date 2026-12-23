/**
 * pong_paddle.cpp — the paddle in the hand of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_paddle.hpp"

#include <new>

#include "game/camera/pong_camera.hpp"
#include "game/data/player_slots.hpp"
#include "game/player/pong_player_internal.hpp"
#include "game/pong_drawable.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_level_view.hpp"
#include "game/pong_motion_blur.hpp"
#include "game/pong_reflections.hpp"
#include "game/pong_shadow_map.hpp"
#include "graphics/grc_state.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/resource_memory.hpp"

using namespace pongGuest;

extern void*    g_pPlayerMgr;            // @ 0x82606430
extern void*    g_pDrawBucketManager;    // @ 0x826064F4
extern uint32_t g_phFrameIndex;          // @ 0x826065DC  the frame that is being filled
extern void     Matrix_PostMultiply(void* matrix, void* transform);    // @ 0x820C3AD8

namespace {

constexpr int kOpaqueBucket = 4;    // the only one with motion blur and with the shadow of the player

/** Without lights: grey in the game and white in the menus. @ 0x825C9F80 */
const FXLConstant kSilhouetteAmbients[2] = {{{1.0f, 1.0f, 1.0f, 1.0f}}, {{0.1f, 0.1f, 0.1f, 1.0f}}};

/** The player whose shadow falls on a paddle; the first one if nobody holds it. */
int FindHolder(const pongPaddle* paddle) {
    const auto* const players = static_cast<const plrPlayerMgr*>(g_pPlayerMgr);
    const void* const second  = players->m_pPlayers[players->m_slotPlayers[1]];
    return second != nullptr && static_cast<const pongPlayer*>(second)->m_pLocoState2 == paddle ? 1 : 0;
}

}  // namespace

/** pongPaddle::~pongPaddle @ 0x823D4190 | size: 0x78 (was pongPaddle_4190_h). The deleting form is 0x823D4140. */
pongPaddle::~pongPaddle() {
    delete m_pDrawable;
    m_pDrawable = nullptr;
}

inline pongPaddle::pongPaddle(const rage::ResourceMap& map) :
    m_pDrawable(m_pDrawable), m_matrix(m_matrix), m_previousMatrix(m_previousMatrix), m_frameMatrices(m_frameMatrices) {
    m_sortKey    = 0.0f;
    m_unk08      = 0;
    m_lightGroup = -1;
    rage::Relocate(m_pDrawable, map);
    if (m_pDrawable != nullptr) {
        new (m_pDrawable) pongDrawable(map);
    }
}

/** pongPaddle::Load @ 0x823D4A88 | size: 0xE0 (was ke_4A88) */
pongPaddle* pongPaddle::Load(void* buffer, int32_t bufferSize, const char* name, int32_t version) {
    uint32_t base;
    uint32_t size;
    void* const memory = rage_ReloadResource(buffer, bufferSize, name, version, &base, &size);
    if (memory == nullptr) {
        return nullptr;
    }
    const rage::ResourceMap map(memory, base, size);
    return new (memory) pongPaddle(map);
}

/** pongPaddle::OnAdded @ 0x823D4488 | size: 0x54 */
void pongPaddle::OnAdded() {
    m_frameMatrices[g_phFrameIndex] = m_matrix;
}

/** pongPaddle::AddToBuckets @ 0x823D44E0 | size: 0xDC (was pongDrawBucket_44E0) */
void pongPaddle::AddToBuckets(bool isFrontEnd) {
    float distance = 0.0f;
    uint8_t lod = 0;
    if (!isFrontEnd && !m_isVisible) {
        OnAdded();
        return;
    }
    const camBaseCS* const camera = static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pView->m_pCamera;
    m_pDrawable->IsVisible(m_matrix, *camera->m_pViewport, lod, &distance);
    m_unk08   = 0;
    m_sortKey = distance;
    pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager), this,
                            m_pDrawable->GetBucketMask(0));
}

/** pongPaddle::Draw @ 0x823D4208 | size: 0x27C (was pongPaddle_vfn_0) */
void pongPaddle::Draw(int bucket) {
    alignas(16) rage::cmMatrix34 matrix = m_frameMatrices[g_phFrameCounter];
    auto* const reflections = static_cast<pongReflections*>(g_animState);
    if (bucket == kOpaqueBucket && !reflections->m_bIsDrawing) {
        uint8_t& hasJumped = m_hasJumped[g_phFrameCounter];
        g_pMotionBlur->AddObject(m_pDrawable, matrix, hasJumped ? matrix : m_previousMatrix);
        if (hasJumped) {
            hasJumped = 0;
        }
    }
    const uint32_t lod = m_unk08;
    if (reflections->m_bIsDrawing) {
        Matrix_PostMultiply(&matrix, &reflections->m_mirror);
    }

    const int32_t variant = g_grmForcedVariant;
    if (m_isSilhouette) {
        alignas(16) grcLightGroup lights;
        lights.m_ambient = kSilhouetteAmbients[FieldAt<uint8_t>(g_pShell, 0x240) ? 1 : 0];
        grcState_SetLightingGroup(lights);
        g_grmForcedVariant = g_silhouetteVariant;
    } else if (bucket == kOpaqueBucket && !reflections->m_bIsDrawing) {
        const int holder = FindHolder(this);
        static_cast<pongGraphicsManager*>(g_phShadowState)->m_pShadowMap->SetShaderVars(holder + 1);
        pongLevel_SetAmbientCube(m_lightGroup);
    }
    m_pDrawable->Draw(matrix, bucket, lod, nullptr);
    if (m_isSilhouette) {
        g_grmForcedVariant = variant;
    }

    if (bucket == kOpaqueBucket && !static_cast<pongReflections*>(g_animState)->m_bIsDrawing) {
        m_previousMatrix = matrix;
    }
}
