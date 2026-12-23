/**
 * fx_crowd_gfx.cpp — the model of a spectator, which is drawn at many places
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "fx_crowd_gfx.hpp"

#include <cmath>
#include <cstring>

#include "d3d_device.hpp"
#include "fxl_effect.hpp"
#include "fx_level_pieces.hpp"
#include "game/camera/camera_viewport.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "grc_state.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/sys_param.hpp"

extern void* g_pHudOverlay;                     // @ 0x825EBAA0  the current cameraViewport
extern void* g_pDrawBucketManager;              // @ 0x826064F4
extern void* g_pCameraMgr;                      // @ 0x8260641C  pongCameraMgr
extern uint32_t g_phFrameIndex;                 // @ 0x826065DC  the frame that is being filled
extern uint32_t g_phFrameCounter;               // @ 0x825C4898  the frame that is being drawn
extern rage::cmMatrix34 g_identityMatrixRef;    // @ 0x825CB800

sysParam g_crowdMergeOption("crowdmerge");      // @ 0x825D0F2C  the first part of the model contains the second one

namespace {

constexpr int kLightGroup = gdLevelData::LIGHTS_CROWD;

/** First registers of the vertex shaders. */
enum ShaderRegister : uint32_t {
    kWorldRegister = 32,
    kViewProjectionRegister = 36,
    kLightPositionRegister = 136,
    kLightColorRegister = 139,
    kLightTypeRegister = 142,
    kAmbientRegister = 145,
};

const gdLevelData& GetLevel() {
    return *g_pLevelDataManager->GetLevel(g_pGameData->m_level);
}

void SetVertexConstants(ShaderRegister first, const FXLConstant* pVectors, uint32_t count) {
    D3DDevice_SetVertexShaderConstantF(g_pD3DDevice, first, pVectors->f, count);
}

/** Whether the pixels are mixed between the slices of the volume texture and between the sizes. */
void SetVolumeFilter(bool isLinear) {
    const uint32_t filter = isLinear ? 1 : 0;
    g_pD3DDevice->SetSamplerState(0, D3DSAMP_MIPFILTER, filter);
    g_pD3DDevice->SetSamplerState(0, D3DSAMP_MINFILTERZ, filter);
    g_pD3DDevice->SetSamplerState(0, D3DSAMP_MAGFILTERZ, filter);
    g_pD3DDevice->SetSamplerState(0, D3DSAMP_SEPARATEZFILTERENABLE, isLinear ? 0 : 1);
}

/** The direction to a light that is infinitely far away. */
FXLConstant GetDirectionTo(const grcLight& light) {
    const float* const d = light.m_direction.f;
    const float lengthSquared = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    const float scale = lengthSquared == 0.0f ? 0.0f : -1.0f / std::sqrt(lengthSquared);
    return {{d[0] * scale, d[1] * scale, d[2] * scale, 0.0f}};
}

}  // namespace

/** fxCrowdGfx::fxCrowdGfx @ 0x82385730 | size: 0x1D8 (was game_5730) */
fxCrowdGfx::fxCrowdGfx(const rage::ResourceMap& map)
    : m_slotList(m_slotList), m_boneCount(m_boneCount), m_pFrameMatrices{m_pFrameMatrices[0], m_pFrameMatrices[1]},
      m_pDrawable(m_pDrawable), m_pSkeleton(m_pSkeleton), m_visibleCount(0) {
    rage::RelocateObject(m_pSkeleton, map);
    rage::Relocate(m_pFrameMatrices[0], map);
    rage::Relocate(m_pFrameMatrices[1], map);
    rage::RelocateObject(m_pDrawable, map);
    m_pDrawable->CreateBoneBuffers();

    m_pShaders[0] = static_cast<grmShaderFx*>(m_pDrawable->m_pShaders->GetShader(0));
    m_pShaders[1] = static_cast<grmShaderFx*>(m_pDrawable->m_pShaders->GetShader(1));
    const grmGeometry* const pGeometries = (*m_pDrawable->m_lodGroup.m_pLods[0])[0]->m_pGeometries;
    m_pGeometries[0] = &pGeometries[0];
    m_pGeometries[1] = g_crowdMergeOption.IsSet() ? nullptr : &pGeometries[1];
    m_visibleCount = 0;
    DisableShaderParameters();
}

/** fxCrowdGfx::~fxCrowdGfx @ 0x82385908 | size: 0x90 (was rage_5908) */
fxCrowdGfx::~fxCrowdGfx() {
    delete m_pDrawable;
    m_pDrawable = nullptr;
    if (m_pSkeleton != nullptr) {
        AnimSkeleton_Delete(m_pSkeleton);
    }
    m_pSkeleton = nullptr;
    rage_free(m_pFrameMatrices[0]);
    rage_free(m_pFrameMatrices[1]);
    m_visibleCount = 0;
}

/** fxCrowdGfx::Reset @ 0x82385998 | size: 0x38 */
void fxCrowdGfx::Reset() {
    AnimSkeleton_ResetLocalMatrices(m_pSkeleton);
    m_visibleCount = 0;
}

/** fxCrowdGfx::AddToBuckets @ 0x823859D0 | size: 0x6C */
void fxCrowdGfx::AddToBuckets() {
    m_sortKey = 0.0f;
    m_unk08 = 0;
    m_lightGroup = kLightGroup;
    pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager),
                            static_cast<pongRenderable*>(this), m_pDrawable->GetBucketMask(0));
}

/** fxCrowdGfx::OnAdded @ 0x82385A40 | size: 0x70 */
void fxCrowdGfx::OnAdded() {
    rage::cmMatrix34* const pMatrices = m_pFrameMatrices[g_phFrameIndex];
    if ((*m_pDrawable->m_lodGroup.m_pLods[0])[0]->m_flags & grmModel::kMeshIsSkinned) {
        AnimSkeleton_GetSkinMatrices(m_pSkeleton, reinterpret_cast<float (*)[16]>(pMatrices));
    } else {
        std::memcpy(pMatrices, m_pSkeleton->m_boneMatrices, m_pSkeleton->m_data->m_boneCount * sizeof(*pMatrices));
    }
}

/** fxCrowdGfx::Draw @ 0x82385AB0 | size: 0x1D8 */
void fxCrowdGfx::Draw(int /*bucket*/) {
    cameraViewport& viewport = *static_cast<cameraViewport*>(g_pHudOverlay);
    viewport.SetWorldMatrix(g_identityMatrixRef, g_identityMatrixRef);
    grcState_FlushIfNeeded();
    SetVolumeFilter(false);

    FindVisibleSlots();
    if (m_visibleCount > 0) {
        const rage::cmMatrix34* const pMatrices = m_pFrameMatrices[g_phFrameCounter];
        FXLConstant viewProjection[4];
        std::memcpy(viewProjection, &viewport.m_worldViewProjection, sizeof(viewProjection));
        SetVertexConstants(kViewProjectionRegister, viewProjection, 4);
        m_pDrawable->SetBoneMatrices(pMatrices, m_boneCount);
        SetLights();
        DrawPart(m_pShaders[0], m_pGeometries[0]);
        if (m_pGeometries[1] != nullptr) {
            DrawPart(m_pShaders[1], m_pGeometries[1]);
        }
    }
    SetVolumeFilter(true);
}

/** fxCrowdGfx::DrawPart @ 0x82385C88 | size: 0x1AC (was game_5C88_1) */
void fxCrowdGfx::DrawPart(grmShaderFx* pShader, const grmGeometry* pGeometry) {
    enum { CHEAT_BIG_CROWDS = 3, CHEAT_SMALL_CROWDS = 4 };

    pShader->BeginDraw(0, true, 0);
    pShader->Bind(0);

    const gdLevelData& level = GetLevel();
    float scale = level.m_crowdScaleFactor;
    if (lbl_825C5EC8[CHEAT_BIG_CROWDS].m_bEntered) {
        scale = 1.2f;    // @ 0x825C5834
    } else if (lbl_825C5EC8[CHEAT_SMALL_CROWDS].m_bEntered) {
        scale = 0.75f;
    }

    for (int i = 0; i < m_visibleCount; ++i) {
        FXLConstant world[4];
        std::memcpy(world, &m_pVisibleSlots[i]->m_matrix, sizeof(world));
        const float firstW = world[0].f[3];
        for (int row = 0; row < 3; ++row) {
            for (float& value : world[row].f) {
                value *= scale;
            }
        }
        world[0].f[3] = firstW;
        SetVertexConstants(kWorldRegister, world, 4);
        pGeometry->Draw();
    }

    pShader->UnBind();
    pShader->EndDraw();
}

/** fxCrowdGfx::SetLights @ 0x82385E38 | size: 0x2F8 (was game_5E38) */
void fxCrowdGfx::SetLights() {
    constexpr int kLightCount = 3;
    const gdLevelData& level = GetLevel();
    const grcLightGroup& group =
        level.m_onFireAmounts[kLightGroup] > 0.0f ? level.m_onFireLights[kLightGroup] : level.m_lights[kLightGroup];
    const int count = group.m_count < kLightCount ? group.m_count : kLightCount;

    FXLConstant positions[kLightCount];    // or directions; w = 1 / falloff
    FXLConstant colors[kLightCount];       // w = intensity
    FXLConstant types[kLightCount];        // 0 = position, 1 = direction
    for (int i = 0; i < count; ++i) {
        const grcLight& light = group.m_lights[i];
        const bool isPoint = light.m_type == grcLight::kPoint;
        positions[i] = isPoint ? light.m_position : GetDirectionTo(light);
        positions[i].f[3] = 1.0f / light.m_falloff;

        const float brightness = g_pLevelDataManager->GetLevelBrightness() * (light.m_bIsNegative ? -1.0f : 1.0f);
        for (int channel = 0; channel < 3; ++channel) {
            colors[i].f[channel] = light.m_color.f[channel] * brightness;
        }
        colors[i].f[3] = light.m_unk39 ? -light.m_intensity : light.m_intensity;
        for (float& type : types[i].f) {
            type = isPoint ? 0.0f : 1.0f;
        }
    }
    // The other vectors keep what was in the memory.
    for (int i = count > 0 ? count : 0; i < kLightCount; ++i) {
        colors[i] = {};
    }

    SetVertexConstants(kLightPositionRegister, positions, kLightCount);
    SetVertexConstants(kLightColorRegister, colors, kLightCount);
    SetVertexConstants(kLightTypeRegister, types, kLightCount);
    std::memcpy(g_pD3DDevice->m_vertexConstants[kAmbientRegister], group.m_ambient.f, sizeof(group.m_ambient));
    g_pD3DDevice->m_dirtyVertexConstants |= 1ull << (63 - kAmbientRegister / 4);
}

/** fxCrowdGfx::FindVisibleSlots @ 0x82386130 | size: 0x178 (was LocomotionState_6130_fw) */
void fxCrowdGfx::FindVisibleSlots() {
    constexpr float kRadius = 1.0f;
    const cameraViewport& viewport =
        static_cast<const pongCameraMgr*>(g_pCameraMgr)->m_pFrameViewports[g_phFrameCounter];
    m_visibleCount = 0;
    ForEachVisiblePiece([&](pongDrawable& drawable) {
        const pongDrawable::CrowdSlotList* const pList = drawable.m_pCrowdSlots[m_slotList];
        if (pList == nullptr) {
            return;
        }
        for (pongDrawable::CrowdSlot* pSlot = pList->m_pFirst; pSlot != nullptr; pSlot = pSlot->m_pNext) {
            const rage::cmVec4& position = pSlot->m_matrix.m_aRows[3];
            pSlot->m_isVisible = pSlot->m_isTaken &&
                                 viewport.IsSphereVisible(position.x, position.y, position.z, kRadius, nullptr) != 0;
            if (pSlot->m_isVisible) {
                m_pVisibleSlots[m_visibleCount++] = pSlot;
            }
        }
    });
}

/** fxCrowdGfx::DisableShaderParameters @ 0x823862A8 | size: 0xD8 (was rage_62A8) */
void fxCrowdGfx::DisableShaderParameters() {
    const char* const names[] = {"gCrowdWorld", "gCrowdViewProj", "gCrowdBones", "gLightPosDir",
                                 "gLightColor", "gLightType",     "gAmbient"};
    for (const grmShaderFx* const pShader : m_pShaders) {
        for (const char* const pName : names) {
            FXLEffect* const pEffect = pShader->m_effect.m_pEffect;
            if (const FXLHANDLE handle = FXLEffect_GetParameterHandle(pEffect, pName)) {
                FXLEffect_SetParameterUsed(pEffect, handle, false);
            }
        }
    }
}

/** fxCrowdGfx::SetPose @ 0x82386380 | size: 0xA4 (was LocomotionStateAnim_6380_g) */
void fxCrowdGfx::SetPose(const AnimFrame* pFrame) {
    AnimSkeleton_ApplyFrame(m_pSkeleton, pFrame);
    AnimSkeleton_CalcBoneMatrices(m_pSkeleton);
}
