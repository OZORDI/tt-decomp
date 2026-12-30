/**
 * pong_motion_blur.cpp — Motion blur of the players, their paddles and the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/data/gd_game_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/pong_motion_blur.hpp"

#include <cstddef>
#include <initializer_list>

#include "game/ball/ball_spin.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/camera/camera_viewport.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/level/lvl_table.hpp"
#include "game/player/pong_player.hpp"
#include "game/pong_draw_bucket.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_level_view.hpp"
#include "game/pong_post_effects.hpp"
#include "graphics/d3d_device.hpp"
#include "graphics/draw_frames.h"
#include "graphics/fx_ball_trail.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_effect.hpp"
#include "graphics/grc_matrix.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "graphics/grc_tiling.hpp"
#include "platform/host_frame_time.hpp"
#include "platform/host_scene.hpp"
#include "platform/layout.h"
#include "rage/animation/anim_frame.hpp"
#include "rage/grmodel/grm_geometry.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/rmcore/rmc_drawable.hpp"
#include "rage/sys_param.hpp"
#include "rage/misc/rage_cm_types.hpp"

using rage::Matrix34;

TT_ASSERT_OFFSET(pongMotionBlur, m_objectCount, 0x98);
TT_ASSERT_OFFSET(pongMotionBlur, m_previousBones, 0x990);
TT_ASSERT_OFFSET(pongMotionBlur, m_prevModelViewVar, 0x189C4);
TT_ASSERT_SIZE(pongMotionBlur, 0x189E0);

extern "C" {
struct gmBallNode;
}
void pongLevel_SetAmbientCube(int group);          // @ 0x820FFF78  ambient light of a light group

sysParam PARAM_nomotionblur("nomotionblur");    // @ 0x825CA0F0

pongMotionBlur* g_pMotionBlur = nullptr;    // @ 0x8260637C
static int32_t s_isCut = 1;                 // @ 0x825C9A48  nothing moves in this frame or in its successor
static float s_blurScale = 0.4f;            // @ 0x825C9A40
static bool s_usesHiStencil = false;        // @ 0x82606378  nothing sets it
static bool s_usesAlphaToMask = false;      // @ 0x82606379
static grcRenderTarget* s_pCourt;           // @ 0x825EB27C  surface that End continues
static bool s_usesPixelRegisters = false;   // @ 0x82606357  nothing sets it

/** Values of the blended samples for D3DRS_ALPHATOMASKOFFSETS. */
static constexpr uint32_t kDitheredOffsets = 0x87;
static constexpr float kDefaultScale = 4.0f / 255.0f;
static constexpr float kMaxBoneIndex = 255.0f;

// Buckets of the shaders, one bit for each
static constexpr uint32_t kBodyBuckets = 0x803F;
static constexpr uint32_t kHairBuckets = 0x07C0;

static cameraViewport& Viewport() {
    return *g_pHudOverlay;
}

static void SetIdentity() {
    Viewport().SetWorldMatrix(g_identityMatrix, g_identityMatrix);
}

static void EnableAlphaToMask() {
    g_pD3DDevice->SetRenderState(D3DRS_ALPHATOMASKENABLE, 1);
    g_pD3DDevice->SetRenderState(D3DRS_ALPHATOMASKOFFSETS, kDitheredOffsets);
}

// ── Creation ─────────────────────────────────────────────────────────────────────────────────────

/** Inlined in Create. The matrices, the lists and the variables are not set. */
pongMotionBlur::pongMotionBlur()
    : m_pFrameCopy(nullptr), m_pDepthCopy(nullptr), m_pReservedTarget(nullptr),
      m_bEnabled(!PARAM_nomotionblur.IsSet()), m_isCut{true, true}, m_isCutNext{true, true},
      m_objectCount(0), m_pObjects(), m_bActive(false), m_bDrawsBall(false) {
}

pongMotionBlur::~pongMotionBlur() {
    delete m_pShader;
    for (grcRenderTarget* const pTarget : {m_pReservedTarget, m_pFrameCopy, m_pDepthCopy}) {
        if (pTarget != nullptr) {
            pTarget->Release();
        }
    }
}

/** pongMotionBlur::Create @ 0x820FD6F8 | size: 0xFC */
void pongMotionBlur::Create() {
    g_pMotionBlur = new pongMotionBlur;
}

/** pongMotionBlur::Init @ 0x820FD1A8 | size: 0x20C */
void pongMotionBlur::Init() {
    m_pShader = g_pGrmShaderFactory->Create("pong_motionblur", 0, nullptr);
    m_pShader->Load("pong_motionblur", 0, nullptr, 0);
    m_prevModelViewVar = grcEffect::LookupGlobalVar("prevModelView", true);
    m_prevModelViewProjVar = grcEffect::LookupGlobalVar("prevModelViewProj", true);
    m_mbVariablesVar = grcEffect::LookupGlobalVar("mbVariables", true);
    m_screenSizeVar = grcEffect::LookupGlobalVar("screenSize", true);
    m_frameBufferTexVar = m_pShader->m_effect.LookupVar("FrameBufferTex", true);
    m_prevFrameSkelMatricesVar = grcEffect::LookupGlobalVar("prevFrameSkelMatrices", false);
    m_blurScaleVar = m_pShader->m_effect.LookupVar("blurScale", true);

    const pongPostEffects& effects = *g_renderContext;
    const int width = effects.m_width;
    const int height = effects.m_height;
    grcRenderTargetParams params = {};
    params.m_bHasTexture = params.m_bHasSurface = params.m_bHierarchicalZ = params.m_bPlaceAfter = true;
    m_pDepthCopy = g_pGrcTextureFactory->CreateRenderTarget("depth_copy_object", grcRenderTarget::kDepthBuffer, width, height,
                                                            32, &params);
    m_pFrameCopy = g_pGrcTextureFactory->CreateRenderTarget("FB_copy_object", grcRenderTarget::kFrontBuffer, width, height,
                                                            32, &params);
    s_usesAlphaToMask = false;
}

// ── What moves ───────────────────────────────────────────────────────────────────────────────────

bool pongMotionBlur::IsCut() const {
    return m_isCut[g_phFrameCounter] || s_isCut != 0;
}

/** pongMotionBlur::AddObject @ 0x820FD7F8 | size: 0x13C */
void pongMotionBlur::AddObject(rmcDrawable* pDrawable, const Matrix34& matrix, const Matrix34& previousMatrix) {
    m_objectMatrices[m_objectCount] = matrix;
    m_previousObjectMatrices[m_objectCount] = IsCut() ? matrix : previousMatrix;
    m_pObjects[m_objectCount] = pDrawable;
    m_objectScales[m_objectCount] = kDefaultScale;
    m_reservedObjectFlags[m_objectCount] = false;
    m_objectStrengths[m_objectCount] = 1.0f;
    ++m_objectCount;
}

/** pongMotionBlur::AddCharacter @ 0x820FD938 | size: 0x114 */
void pongMotionBlur::AddCharacter(rmcDrawable* pDrawable, const Matrix34* pMatrices,
                                  const Matrix34* pPreviousMatrices, int count) {
    const Matrix34* const pSource = IsCut() ? pMatrices : pPreviousMatrices;
    m_pCharacters[m_characterCount] = pDrawable;
    m_pBones[m_characterCount] = pMatrices;
    for (int i = 0; i < count; ++i) {
        m_previousBones[m_characterCount][i] = pSource[i];
    }
    m_characterScales[m_characterCount] = kDefaultScale;
    ++m_characterCount;
}

// ── Parameters of the shaders ────────────────────────────────────────────────────────────────────

/** pongMotionBlur::SetPreviousWorldMatrix @ 0x820FD3B8 | size: 0x1BC */
void pongMotionBlur::SetPreviousWorldMatrix(const Matrix34& matrix, bool isPrevious) {
    cameraMatrix44 modelView;
    cameraMatrix44 modelViewProjection;
    if (isPrevious) {
        cameraMatrix44 world;
        for (int row = 0; row < 4; ++row) {
            world.m[row][0] = matrix.m_aRows[row].x;
            world.m[row][1] = matrix.m_aRows[row].y;
            world.m[row][2] = matrix.m_aRows[row].z;
            world.m[row][3] = row == 3 ? 1.0f : 0.0f;
        }
        grcMultiply(modelView, m_previousView, world);
        grcMultiply(modelViewProjection, m_previousViewProjection, world);
    } else {
        cameraViewport& viewport = Viewport();
        const Matrix34 currentWorld = viewport.m_world34;
        viewport.SetWorldMatrix(matrix, matrix);
        modelView = viewport.m_worldView;
        modelViewProjection = viewport.m_worldViewProjection;
        viewport.SetWorldMatrix(currentWorld, currentWorld);
    }
    if (m_prevModelViewVar >= 0) {
        grcEffect::SetGlobalVar(m_prevModelViewVar, reinterpret_cast<const FXLConstant (&)[4]>(modelView));
    }
    if (m_prevModelViewProjVar >= 0) {
        grcEffect::SetGlobalVar(m_prevModelViewProjVar,
                                reinterpret_cast<const FXLConstant (&)[4]>(modelViewProjection));
    }
}

/** pongMotionBlur::SetVariables @ 0x820FD578 | size: 0x94 */
void pongMotionBlur::SetVariables(float scale, float strength) const {
    if (m_mbVariablesVar >= 0) {
        grcEffect::SetGlobalVar(m_mbVariablesVar, FXLConstant{{scale, strength, 0.0f, 1.0f}});
    }
}

/** pongMotionBlur::SetScreenSize @ 0x820FD610 | size: 0xE4 */
void pongMotionBlur::SetScreenSize() const {
    if (m_screenSizeVar >= 0) {
        const pongPostEffects& effects = *g_renderContext;
        const float texelWidth = 1.0f / static_cast<float>(effects.m_width);
        const float texelHeight = 1.0f / static_cast<float>(effects.m_height);
        grcEffect::SetGlobalVar(m_screenSizeVar, FXLConstant{{texelWidth, texelHeight, (texelWidth + 1.0f) * 0.5f,
                                                              (texelHeight + 1.0f) * 0.5f}});
    }
}

/** Keeps the matrices of the camera for the next frame. The world matrix must be the identity. */
void pongMotionBlur::KeepCamera() {
    m_previousViewProjection = Viewport().m_worldViewProjection;
    m_previousView = Viewport().m_worldView;
}

// ── Drawing ──────────────────────────────────────────────────────────────────────────────────────

/** pongMotionBlur::Begin @ 0x820FDA50 | size: 0x254 */
void pongMotionBlur::Begin() {
    if (!m_bEnabled) {
        return;
    }
    // Only Restore reads the depth. In a match nobody but the shader of the blur reads the frame.
    if (!m_bActive) {
        grcDevice_CopySurfaces(m_pFrameCopy, hostScene_ReplacesMotionBlur() ? nullptr : m_pDepthCopy);
        return;
    }
    grcState_Reset();
    grcSetState(grcsDepthTest, 1);
    if (!hostScene_ReplacesMotionBlur()) {
        grcDevice_CopySurfaces(nullptr, m_pDepthCopy);
    }
#if TT_PLATFORM_XBOX360
    m_pShader->m_effect.SetVar(m_blurScaleVar, s_blurScale);
#else
    // The shader takes this share of the way since the last picture. With fewer pictures the ways are longer, not the blur.
    constexpr float kConsoleTime = 1.0f / 60.0f;
    m_pShader->m_effect.SetVar(m_blurScaleVar, s_blurScale * kConsoleTime / hostFrameTime_GetDrawnTime(kConsoleTime));
#endif
    if (hostScene_ReplacesMotionBlur()) {
        return;
    }
    if (s_usesHiStencil) {
        // From here on each pixel that is drawn gets the stencil value 0.
        g_pD3DDevice->SetRenderState(D3DRS_HISTENCILENABLE, 0);
        g_pD3DDevice->SetRenderState(D3DRS_HISTENCILWRITEENABLE, 1);
        g_pD3DDevice->SetRenderState(D3DRS_HISTENCILFUNC, 0);
        g_pD3DDevice->SetRenderState(D3DRS_HISTENCILREF, 1);
        g_pD3DDevice->SetRenderState(D3DRS_STENCILENABLE, 1);
        g_pD3DDevice->SetRenderState(D3DRS_STENCILFUNC, 7);
        g_pD3DDevice->SetRenderState(D3DRS_STENCILPASS, 2);
        g_pD3DDevice->SetRenderState(D3DRS_STENCILREF, 0);
    }
    pongDrawBucket_SetDefaultStates(0);
    grcSetState(grcsColorWrite, 0);
    for (int i = 0; i < 2; ++i) {
        const pongPlayer* const pPlayer = plrPlayerMgr::GetPlayer(i);
        if (pPlayer != nullptr && pPlayer->m_creature->m_isVisible) {
            pPlayer->m_creature->DrawDepth();
        }
    }
    grcSetState(grcsColorWrite, 15);
}

/** pongMotionBlur::End @ 0x820FDCA8 | size: 0x314 */
void pongMotionBlur::End() {
    if (m_bEnabled && m_bActive) {
        if (!hostScene_ReplacesMotionBlur()) {
            grcDevice_CopySurfaces(m_pFrameCopy, nullptr);
        }
        grcSetState(grcsColorWrite, 0);
        EnableAlphaToMask();
        DrawNet(false);
        g_pD3DDevice->SetRenderState(D3DRS_ALPHATOMASKENABLE, 0);
        grcSetState(grcsColorWrite, 7);
        if (m_bDrawsBall) {
            DrawBall(false);
        }
        if (m_bDrawsBall) {
            DrawBallEffects();
        }
        if (hostScene_ReplacesMotionBlur()) {
            g_pMotionBlur->DrawObjects();
            return;
        }

        // Continues with a new surface that has the same picture.
        pongPostEffects& effects = *g_renderContext;
        effects.EndCourt();
        s_pCourt = effects.m_pCourt;
        effects.Begin(false, true, true);
        grcState_Reset();
        SetIdentity();
        grcSetState(grcsColorWrite, 15);
        grcSetState(grcsAlphaBlend, 0);
        grcSetState(grcsAlphaTest, 0);
        grcSetState(grcsBlendSet, grcbsOverwrite);
        grcSetState(grcsCullMode, 0);
        grcSetState(grcsDepthTest, 0);
        grcSetState(grcsDepthWrite, 0);
        grcState_FlushIfNeeded();
        if (s_usesHiStencil) {
            g_pD3DDevice->SetRenderState(D3DRS_STENCILENABLE, 0);
            g_pD3DDevice->SetRenderState(D3DRS_HISTENCILWRITEENABLE, 0);
            g_pD3DDevice->SetRenderState(D3DRS_HISTENCILENABLE, 1);
        }
        hostScene_SetSteady(true);
        effects.Restore(s_pCourt, m_pDepthCopy);
        hostScene_SetSteady(false);
        if (s_usesHiStencil) {
            g_pD3DDevice->SetRenderState(D3DRS_HISTENCILENABLE, 0);
        }
        pongDrawBucket_SetDefaultSamplerStates();
        if (m_bDrawsBall) {
            DrawBall(true);
        }
    }
    g_pMotionBlur->DrawObjects();
}

void pongMotionBlur::DrawObject(int index) {
    SetVariables(m_objectScales[index], m_objectStrengths[index]);
    SetPreviousWorldMatrix(m_previousObjectMatrices[index], true);
    m_pObjects[index]->Draw(m_objectMatrices[index], 0, 0, nullptr);
}

template <uint32_t kBuckets>
void pongMotionBlur::DrawCharacter(int index) {
    rmcDrawable& drawable = *m_pCharacters[index];
    SetVariables(m_characterScales[index], 1.0f);
    // The shader finds the previous matrices of the bones behind the current ones.
    g_groundFog.f[3] = static_cast<float>(drawable.m_pSkeleton->m_boneCount) * (1.0f / kMaxBoneIndex);
    pongGetGraphicsManager()->UpdateGroundFog();
    drawable.SetPreviousBoneMatrices(m_previousBones[index], -1);
    if (const rmcLod* const pModels = drawable.m_lodGroup.m_pLods[0]) {
        pongGraphicsManager::DrawModels(*pModels, *m_pShader, *drawable.m_pShaders, m_pBones[index], kBuckets);
    }
}

/** What DrawCharacter draws as if it did not move: the parts whose vertices the game computes, relative to the first bone. */
inline void pongMotionBlur::DrawMovingCloth(int index) {
    rmcDrawable& drawable = *m_pCharacters[index];
    const rmcLod* const pModels = drawable.m_lodGroup.m_pLods[0];
    if (pModels == nullptr) {
        return;
    }
    cameraViewport& viewport = Viewport();
    const auto getMatrix = [](const cameraMatrix44& viewProjection, const Matrix34& matrix) {
        cameraMatrix44 world;
        for (int row = 0; row < 4; ++row) {
            world.m[row][0] = matrix.m_aRows[row].x;
            world.m[row][1] = matrix.m_aRows[row].y;
            world.m[row][2] = matrix.m_aRows[row].z;
            world.m[row][3] = row == 3 ? 1.0f : 0.0f;
        }
        cameraMatrix44 result;
        grcMultiply(result, viewProjection, world);
        return result;
    };
    viewport.SetWorldMatrix(m_pBones[index][0], m_pBones[index][0]);
    const cameraMatrix44 now = viewport.m_worldViewProjection;
    const cameraMatrix44 last = getMatrix(m_previousViewProjection, m_previousBones[index][0]);
    for (int i = 0; i < pModels->GetCount(); ++i) {
        const grmModel* const pModel = (*pModels)[i];
        if (pModel == nullptr || pModel->m_bSkinned) {
            continue;
        }
        for (int geometry = 0; geometry < pModel->m_geometryCount; ++geometry) {
            const grmGeometry& part = pModel->m_pGeometries[geometry];
            if (part.m_bUsesFrames) {
                hostScene_SetCloth(&part, part.m_pBuffers->m_pVertices[g_grmMemExportFrame]->m_count, now.m, last.m);
                pModel->Draw(geometry);
            }
        }
    }
    SetIdentity();
}

/** The loop of DrawObjects once more, for the velocities of the host. These have the hair as well. */
inline void pongMotionBlur::DrawMovingObjects() {
    for (int i = 0; i < 2; ++i) {
        if (m_objectCount > i) {
            DrawObject(i);
        }
        if (m_characterCount > i) {
            DrawCharacter<kBodyBuckets | kHairBuckets>(i);
        }
    }
}

/** pongMotionBlur::DrawObjects @ 0x820FDFC0 | size: 0x4FC */
void pongMotionBlur::DrawObjects() {
    if (!m_bEnabled || !m_bActive) {
        m_objectCount = 0;
        m_characterCount = 0;
        return;
    }
    if (s_usesPixelRegisters) {
        pongGetGraphicsManager()->SetPixelRegisters(96);
    }
    SetScreenSize();
    if (m_frameBufferTexVar >= 0) {
        m_pShader->m_effect.SetVar(m_frameBufferTexVar, m_pFrameCopy);
    }
    if (s_usesAlphaToMask) {
        EnableAlphaToMask();
    }
    SetIdentity();
    if (IsCut()) {
        KeepCamera();
        m_isCut[g_phFrameCounter] = false;
        s_isCut = 0;
    }

    g_grmForcedVariant = -1;
    g_pGrmOverrideShader = m_pShader;
    if (hostScene_BeginVelocities(kHostMovingCloth, s_blurScale)) {
        for (int i = 0; i < 2 && i < m_characterCount; ++i) {
            DrawMovingCloth(i);
        }
        hostScene_BeginVelocities(kHostMovingObjects, s_blurScale);
        DrawMovingObjects();
        hostScene_EndVelocities();
    }
    for (int i = 0; i < 2 && !hostScene_ReplacesMotionBlur(); ++i) {
        if (m_objectCount > i) {
            DrawObject(i);
        }
        if (m_characterCount > i) {
            DrawCharacter<kBodyBuckets>(i);
        }
    }
    if (s_usesAlphaToMask) {
        g_pD3DDevice->SetRenderState(D3DRS_ALPHATOMASKENABLE, 0);
    }
    m_objectCount = 0;
    m_characterCount = 0;
    g_pGrmOverrideShader = nullptr;
    if (m_bDrawsBall) {
        DrawBallEffects();
        if (hostScene_BeginVelocities(kHostMovingBall, s_blurScale)) {
            DrawBall(false);
            hostScene_BeginVelocities(kHostUnsteadyEffects, s_blurScale);
            DrawBallEffects();
            hostScene_EndVelocities();
        }
    }
    if (s_usesPixelRegisters) {
        pongGetGraphicsManager()->SetPixelRegisters(g_defaultPixelRegisters);
    }
    SetIdentity();
    KeepCamera();
    if (m_isCutNext[g_phFrameCounter]) {
        m_isCutNext[g_phFrameCounter] = false;
        s_isCut = 1;
    }
}

/** pongMotionBlur::DrawNet @ 0x820FE4C0 | size: 0xBC */
void pongMotionBlur::DrawNet(bool usesNetVariant) const {
    SetIdentity();
    g_pGrmOverrideShader = nullptr;
    g_grmForcedVariant = usesNetVariant ? m_netVariant : -1;
    // With a level of its own there is no net; the original then calls through a null pointer.
    lvlTable* const pTable = pongShowsFrontEndLevel() ? nullptr : g_pLevelMgr->m_pTable;
    pTable->DrawNet();
    g_grmForcedVariant = -1;
}

/** pongMotionBlur::DrawBall @ 0x820FE580 | size: 0x104 */
void pongMotionBlur::DrawBall(bool isDepthOnly) {
    static constexpr int kBallLights = 2;
    if (isDepthOnly) {
        grcSetState(grcsColorWrite, 0);
    } else {
        const gdLevelData& level = *g_pLevelDataManager->GetLevel(g_pGameData->m_level);
        grcState_SetLightingGroup(level.GetLights(kBallLights));
        pongLevel_SetAmbientCube(kBallLights);
    }
    g_activeBallNodePtr->Render(12);
    if (isDepthOnly) {
        grcSetState(grcsColorWrite, 15);
    }
}

/** pongMotionBlur::DrawBallEffects @ 0x820FE688 | size: 0x84 */
void pongMotionBlur::DrawBallEffects() {
    const gmBallNode* const pBallNode = g_activeBallNodePtr;
    pongDrawBucket_SetDefaultStates(13);
    if (auto* const pTrail = phGuestPtr<fxBallTrail>(pBallNode->m_pTrails[0])) {
        pTrail->Render(0);
    }
    if (auto* const pSpin = phGuestPtr<fxBallSpin>(pBallNode->m_pSpinEffect)) {
        pSpin->Render(0);
    }
    pongDrawBucket_SetDefaultStates(11);
}
