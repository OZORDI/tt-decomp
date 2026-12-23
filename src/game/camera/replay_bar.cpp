/**
 * replay_bar.cpp — a bar that shows the course of a replay, for the developers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "replay_bar.hpp"

#include "camera_viewport.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_immediate.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "replay_data.hpp"

extern void* g_pReplayMgr;                      // @ 0x8271A2EC  gdReplayMgr
extern void* g_pGrcDeviceAlt;                   // @ 0x825EBA9C  the default cameraViewport
extern void* g_pHudOverlay;                     // @ 0x825EBAA0  the current cameraViewport
extern int32_t g_screenWidth;                   // @ 0x825C9014
extern int32_t g_screenHeight;                  // @ 0x825C9018
extern float g_blendCurveOffset;                // @ 0x825C8078  0.01
extern "C" const float g_identityMatrix[16]; // @ 0x825CB800

extern void game_2E80(void* viewport);          // @ 0x82152E80  sends the matrices to the shader registers
extern "C" void grcState_SetTexture(int group, int stage, void* texture);   // @ 0x820F76F8 (was hudFlashBase_76F8_g)  selects a texture

namespace {

// ARGB
const uint32_t kSegmentColor = 0x9900FF00;
const uint32_t kBorderColor = 0x99E5E5E5;
const uint32_t kPositionColor = 0xFFE5E5E5;

gdReplayMgr* GetReplay() {
    return static_cast<gdReplayMgr*>(g_pReplayMgr);
}

void SetViewport(void* viewport) {
    g_pHudOverlay = viewport;
    if (viewport != nullptr) {
        cameraViewport* const camera = static_cast<cameraViewport*>(viewport);
        camera->UpdateScreenMatrix();
        game_2E80(camera);
        grcDevice_SetViewport(camera->m_window);
    }
}

}  // namespace

/** DrawReplayBar @ 0x82312700 | size: 0x460 (was pongShadowMap_2700_g) */
void DrawReplayBar(void*) {
    void* const previousViewport = g_pHudOverlay;
    SetViewport(g_pGrcDeviceAlt);
    grcSetLighting(grclmNone);
    grcSetState(grcsAlphaBlend, 1);
    grcSetState(grcsDepthTest, 0);
    grcSetState(grcsBlendSet, grcbsNormal);
    grcState_SetTexture(0, 0, g_pNoneTexture);
    const rage::cmMatrix34& identity = *reinterpret_cast<const rage::cmMatrix34*>(g_identityMatrix);
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(identity, identity);

    const float centerY = g_screenHeight * 0.75f;
    const float width = g_screenWidth * 0.8f;
    const float left = (g_screenWidth - width) * 0.5f;
    const float halfHeight = g_screenHeight * g_blendCurveOffset * 0.5f;
    const float markerHeight = g_screenHeight * g_blendCurveOffset * 2.0f;

    const float endTime = GetReplay()->GetEndTime();
    const float duration = endTime - GetReplay()->GetStartTime();
    for (int i = 0; i < GetReplay()->GetSegmentCount(); ++i) {
        const replaySegment& segment = (*GetReplay()->m_pSegments)[i];
        const float segmentLeft = (segment.m_start - GetReplay()->GetStartTime()) * (1.0f / duration) * width + left;
        const float segmentRight = (segment.m_end - GetReplay()->GetStartTime()) * (1.0f / duration) * width + left;
        g_grcImmediateColor = kSegmentColor;
        grcBegin(grcdmTriangleStrip, 4);
        grcVertex2(segmentLeft, centerY + halfHeight);
        grcVertex2(segmentLeft, centerY - halfHeight);
        grcVertex2(segmentRight, centerY + halfHeight);
        grcVertex2(segmentRight, centerY - halfHeight);
        grcEnd();
    }

    g_grcImmediateColor = kBorderColor;
    grcBegin(grcdmLineStrip, 5);
    grcVertex2(left, centerY + halfHeight);
    grcVertex2(left + width, centerY + halfHeight);
    grcVertex2(left + width, centerY - halfHeight);
    grcVertex2(left, centerY - halfHeight);
    grcVertex2(left, centerY + halfHeight);
    grcEnd();

    float position = (GetReplay()->m_time - GetReplay()->GetStartTime()) / duration;
    position = position >= 0.0f ? position : 0.0f;
    position = position - 1.0f >= 0.0f ? 1.0f : position;
    const float x = position * width + left;
    g_grcImmediateColor = kPositionColor;
    grcBegin(grcdmTriangleStrip, 4);
    grcVertex2(x - halfHeight, centerY - markerHeight * 0.5f);
    grcVertex2(x + halfHeight, centerY - markerHeight * 0.5f);
    grcVertex2(x - halfHeight, centerY + markerHeight * 0.5f);
    grcVertex2(x + halfHeight, centerY + markerHeight * 0.5f);
    grcEnd();

    SetViewport(previousViewport);
}
