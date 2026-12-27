/**
 * host_scene.cpp — include/platform/host_scene.hpp and host_display.hpp for macOS and iOS
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Takes what the effects need out of the objects of the game; metal_effects.mm draws them.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "game/camera/camera_viewport.hpp"
#include "game/pong_level_view.hpp"
#include "game/pong_reflections.hpp"
#include "graphics/grc_texture.hpp"
#include "platform/apple/host_lights.hpp"
#include "platform/apple/graphics_settings.hpp"
#include "platform/apple/metal_effects.hpp"
#include "platform/apple/movie_bounds.hpp"
#include "platform/host_display.hpp"
#include "platform/host_scene.hpp"
#include "rage/swf_internal.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <initializer_list>

extern int32_t g_screenWidth;               // @ 0x825C9014
extern int32_t g_screenHeight;              // @ 0x825C9018

namespace {

constexpr float kOriginalRatio = 16.0f / 9.0f;

metal::effects::Camera       s_camera{};
metal::effects::DepthOfField s_depthOfField{};
bool                         s_endsAtStage = false;   // of the movie that is drawn

bool IsSetTo(graphics::Setting setting, int value) {
    return graphics::Get(setting) == value;
}

/** A part of a Flash movie on the console's screen, in pixels. */
struct Area {
    float m_left = FLT_MAX, m_top = FLT_MAX, m_right = -FLT_MAX, m_bottom = -FLT_MAX;

    bool IsBeside() const {
        return m_right <= 0.0f || m_bottom <= 0.0f || m_left >= static_cast<float>(g_screenWidth) ||
               m_top >= static_cast<float>(g_screenHeight);
    }
};

Area FindArea(const rage::swfMATRIX& matrix, float left, float top, float right, float bottom) {
    Area area;
    for (const float x : {left, right}) {
        for (const float y : {top, bottom}) {
            const float screenX = (matrix.m_a * x + matrix.m_c * y + matrix.m_x) * g_swfScreenScaleX;
            const float screenY = (matrix.m_b * x + matrix.m_d * y + matrix.m_y) * g_swfScreenScaleY;
            area.m_left = std::min(area.m_left, screenX);
            area.m_top = std::min(area.m_top, screenY);
            area.m_right = std::max(area.m_right, screenX);
            area.m_bottom = std::max(area.m_bottom, screenY);
        }
    }
    return area;
}

/** Some texts wait beside the stage, where only a wider screen would show them. */
bool IsTextBeside(const rage::swfOBJECT& object, const rage::swfDRAWSTATE& state) {
    const bool hasRoom = std::fabs(metal::effects::GetCurrentRatio() - kOriginalRatio) > 0.001f;
    if (!hasRoom || object.m_type != rage::swfOBJECT::kEditText || g_pSwfContext == nullptr) {
        return false;
    }
    const auto& field = static_cast<const rage::swfEDITTEXT&>(object);
    movieBounds::TextPlace place;
    return !field.m_bHtml && movieBounds::FindText(*g_pSwfContext, field, state, place) &&
           FindArea(state.m_worldMatrix, place.m_left, 0.0f, place.m_right, place.m_height).IsBeside();
}

}  // namespace

float hostDisplay_GetAspectRatio(float aspectRatio) {
    return aspectRatio / kOriginalRatio * metal::effects::GetCurrentRatio();
}

float hostDisplay_GetFieldOfView(float fieldOfView) {
    const float ratio = metal::effects::GetCurrentRatio();
    if (ratio >= kOriginalRatio) {
        return fieldOfView;
    }
    constexpr float kHalfDegree = 3.14159265f / 360.0f;
    return std::atan(std::tan(fieldOfView * kHalfDegree) * kOriginalRatio / ratio) / kHalfDegree;
}

void hostDisplay_SetFit(hostPictureFit fit) {
    metal::effects::SetFit(fit);
}

void hostDisplay_BeginFlashMovie(bool endsAtStage) {
    s_endsAtStage = endsAtStage;
    metal::effects::SetFit(kHostFitInside);
}

void hostDisplay_BeginFlashObject(rage::swfOBJECT& object, const rage::swfDRAWSTATE& state) {
    constexpr float kTwip = 0.05f;
    constexpr float kTolerance = 4.0f;    // pixels
    const rage::swfMATRIX& matrix = state.m_worldMatrix;
    const float width = static_cast<float>(g_screenWidth);
    const float height = static_cast<float>(g_screenHeight);
    const rage::swfRECT* const pBounds = object.GetBounds();
    if (pBounds == nullptr) {    // a text
        const float y = matrix.m_y * g_swfScreenScaleY;
        if ((s_endsAtStage && (y < 0.0f || y > height)) || IsTextBeside(object, state)) {
            metal::effects::SetFit(kHostFitClipped);
        }
        return;
    }
    const rage::swfRECT bounds = movieBounds::Correct(object, *pBounds);
    const Area area = FindArea(matrix, static_cast<float>(bounds.m_left) * kTwip, static_cast<float>(bounds.m_top) * kTwip,
                               static_cast<float>(bounds.m_right) * kTwip, static_cast<float>(bounds.m_bottom) * kTwip);
    const bool isWide = area.m_left <= kTolerance && area.m_right >= width - kTolerance;
    if (area.IsBeside() || (s_endsAtStage && !isWide && (area.m_top < 0.0f || area.m_bottom > height))) {
        metal::effects::SetFit(kHostFitClipped);
        return;
    }
    const bool isTurned = matrix.m_b != 0.0f || matrix.m_c != 0.0f;
    if (!isTurned && isWide && area.m_top <= kTolerance && area.m_bottom >= height - kTolerance) {
        metal::effects::SetFit(kHostFitStretch);
    }
}

void hostDisplay_EndFlashObject() {
    metal::effects::SetFit(kHostFitInside);
}

/** Half of its width and length. */
static constexpr metal::effects::Mirror kTable = {0.763f, 0.7612f, 1.372f};

void hostScene_Begin(const cameraViewport& camera) {
    metal::effects::Camera& to = s_camera;
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            float sum = 0.0f;
            for (int i = 0; i < 4; ++i) {
                sum += camera.m_view.m[row][i] * camera.m_projection.m[i][column];
            }
            to.m_viewProjection[row][column] = sum;
        }
    }
    const auto copy = [](float (&target)[3], const auto& source) {
        target[0] = source.x;
        target[1] = source.y;
        target[2] = source.z;
    };
    copy(to.m_direction, camera.m_camera.m_aRows[2]);
    copy(to.m_position, camera.m_camera.m_aRows[3]);
    to.m_near = camera.m_nearClip;
    to.m_far = camera.m_farClip;
    to.m_depthScale = -camera.m_projection.m[2][2];
    to.m_depthOffset = -camera.m_projection.m[3][2];
    to.m_fieldOfView = camera.m_fieldOfView;
    to.m_aspectRatio = camera.GetAspectRatio();
    metal::effects::BeginScene(to);
}

bool hostScene_ReplacesReflections() {
    return true;
}

void hostScene_KeepMirrored(bool isFloor) {
    metal::effects::KeepMirrored(isFloor, kTable);
}

void hostScene_DrawReflections(const pongReflections& reflections, bool isUsed) {
    // What the game does not blur keeps its brightness.
    const auto getBrightness = [isUsed](int blurCount, float brightness) {
        return !isUsed || blurCount < 0 ? 0.0f : blurCount == 0 ? 1.0f : brightness;
    };
    metal::effects::DrawReflections(reflections.m_pFloor->GetTexturePtr(), reflections.m_pTable->GetTexturePtr(), kTable,
                                    getBrightness(reflections.m_floorBlurCount, reflections.m_floorBrightness),
                                    getBrightness(reflections.m_tableBlurCount, reflections.m_tableBrightness));
}

bool hostScene_ReplacesSurroundings() {
    return IsSetTo(graphics::kReflections, graphics::kReflectionsCube) && metal::effects::HasFaces();
}

void hostScene_End(grcRenderTarget* pCourt, bool hasLights) {
    metal::effects::EndScene(pCourt->GetTexturePtr(), hasLights ? hostLights_Collect(s_camera) : nullptr);
}

bool hostScene_ReplacesLights() {
    return true;
}

void hostScene_SetSteady(bool isSteady) {
    metal::effects::SetSteady(isSteady);
}

void hostScene_KeepPicture() {
    metal::effects::KeepPicture();
}

void hostScene_CoverPicture() {
    metal::effects::CoverPicture();
}

void hostScene_FadePicture(grcRenderTarget* pCover, uint32_t color) {
    metal::effects::FadePicture(pCover != nullptr ? pCover->GetTexturePtr() : nullptr, color);
}

bool hostScene_ReplacesMotionBlur() {
    return !IsSetTo(graphics::kMotionBlur, graphics::kEffectOriginal);
}

bool hostScene_BeginVelocities(hostMovingThings things, float blurScale) {
    return metal::effects::BeginVelocities(things, blurScale);
}

void hostScene_SetCloth(const void* pCloth, int vertexCount, const float (&now)[4][4], const float (&last)[4][4]) {
    metal::effects::SetCloth(pCloth, vertexCount, now, last);
}

void hostScene_EndVelocities() {
    metal::effects::EndVelocities();
}

bool hostScene_BeginHairBehind() {
    metal::effects::SetHairBehind(true);
    return true;
}

void hostScene_EndHairBehind() {
    metal::effects::SetHairBehind(false);
}

float hostScene_TakeDepthOfField(float focus, float inverseRange, float largest) {
    s_depthOfField = {focus, inverseRange, largest};
    return IsSetTo(graphics::kDepthOfField, graphics::kEffectOriginal) ? largest : 0.0f;
}

bool hostScene_ReplacesBloom() {
    return !IsSetTo(graphics::kBloom, graphics::kEffectOriginal);
}

bool hostScene_ReplacesGrading(bool callsDrawLens) {
    return callsDrawLens;
}

void hostScene_BeginTrail(grcRenderTarget* pPicture) {
    metal::effects::BeginTrail(pPicture->GetTexturePtr());
}

void hostScene_EndTrail() {
    metal::effects::EndTrail();
}

void hostScene_BeginMenuBlur(grcRenderTarget* pPicture, grcRenderTarget* pBlurred) {
    metal::effects::BeginMenuBlur(pPicture->GetTexturePtr(), pBlurred->GetTexturePtr());
}

void hostScene_EndMenuBlur(grcRenderTarget* pBlurred) {
    metal::effects::EndMenuBlur(pBlurred->GetTexturePtr());
}

void hostScene_DrawLens(grcRenderTarget* pCourt, grcRenderTarget* pDepth, bool hasBloom) {
    metal::effects::Grading grading = {{1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, 1.0f, 1.0f};
    if (const gdLevelData* const pLevel = pongGetCurrentLevel()) {
        const auto& correct = pLevel->m_postColorCorrect;
        const auto& add = pLevel->m_postConstAdd;
        grading = {{correct.f[0] * 2.0f, correct.f[1] * 2.0f, correct.f[2] * 2.0f}, {add.f[0], add.f[1], add.f[2]},
                   pLevel->m_postdeSat, pLevel->m_postContrast};
    }
    const bool hasDepthOfField =
        IsSetTo(graphics::kDepthOfField, graphics::kEffectModern) && s_depthOfField.m_largest > 0.0f;
    metal::effects::DrawLens(pCourt->GetTexturePtr(), pDepth->GetTexturePtr(), s_camera,
                             hasDepthOfField ? &s_depthOfField : nullptr,
                             hasBloom && IsSetTo(graphics::kBloom, graphics::kEffectModern), grading);
}

bool hostScene_ReplacesFinish() {
    return !IsSetTo(graphics::kDepthOfField, graphics::kEffectOriginal);
}

void hostScene_BeginFinished(grcRenderTarget* pCourt) {
    metal::effects::BeginFinished(pCourt->GetTexturePtr());
}

void hostScene_EndFinished(grcRenderTarget* pCourt, grcRenderTarget* pDepth) {
    metal::effects::EndFinished(pCourt->GetTexturePtr(), pDepth->GetTexturePtr());
}

#endif  // TT_PLATFORM_APPLE
