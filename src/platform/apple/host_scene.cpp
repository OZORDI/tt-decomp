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

/** Twips. The commands are those of swfSHAPE::Draw. */
rage::swfRECT GetOutline(const rage::swfSHAPE& shape) {
    rage::swfRECT outline = shape.m_bounds;
    const auto add = [&outline](float x, float y) {
        outline.m_left = std::min(outline.m_left, static_cast<int32_t>(x));
        outline.m_top = std::min(outline.m_top, static_cast<int32_t>(y));
        outline.m_right = std::max(outline.m_right, static_cast<int32_t>(x));
        outline.m_bottom = std::max(outline.m_bottom, static_cast<int32_t>(y));
    };
    for (const auto* pWord = shape.m_pCommands;;) {
        const uint32_t command = (pWord++)->m_command;
        switch (command) {
        case 1:    // a line through points
        case 2:    // a fan, with integers
        case 6:    // single lines
        case 7: {  // triangles
            const uint32_t count = (pWord++)->m_command * (command == 6 ? 2 : 1);
            for (uint32_t i = 0; i < count; ++i, pWord += 2) {
                if (command == 2) {
                    add(static_cast<float>(pWord[0].m_integer), static_cast<float>(pWord[1].m_integer));
                } else {
                    add(pWord[0].m_coordinate, pWord[1].m_coordinate);
                }
            }
            break;
        }
        case 3:
            pWord += 2;
            break;
        case 4:
        case 5:
            ++pWord;
            break;
        default:
            return outline;
        }
    }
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
    if (pBounds == nullptr) {    // a text: only its place is known
        const float y = matrix.m_y * g_swfScreenScaleY;
        if (s_endsAtStage && (y < 0.0f || y > height)) {
            metal::effects::SetFit(kHostFitClipped);
        }
        return;
    }
    rage::swfRECT bounds = *pBounds;
    if (object.m_type == rage::swfOBJECT::kShape &&
        (bounds.m_left == bounds.m_right || bounds.m_top == bounds.m_bottom)) {
        // The black behind the start screen says that it has no height.
        bounds = GetOutline(static_cast<const rage::swfSHAPE&>(object));
    }
    float left = FLT_MAX;
    float top = FLT_MAX;
    float right = -FLT_MAX;
    float bottom = -FLT_MAX;
    for (const int32_t cornerX : {bounds.m_left, bounds.m_right}) {
        for (const int32_t cornerY : {bounds.m_top, bounds.m_bottom}) {
            const float x = static_cast<float>(cornerX) * kTwip;
            const float y = static_cast<float>(cornerY) * kTwip;
            const float screenX = (matrix.m_a * x + matrix.m_c * y + matrix.m_x) * g_swfScreenScaleX;
            const float screenY = (matrix.m_b * x + matrix.m_d * y + matrix.m_y) * g_swfScreenScaleY;
            left = std::min(left, screenX);
            top = std::min(top, screenY);
            right = std::max(right, screenX);
            bottom = std::max(bottom, screenY);
        }
    }
    const bool isBeside = right <= 0.0f || bottom <= 0.0f || left >= width || top >= height;
    const bool isWide = left <= kTolerance && right >= width - kTolerance;
    if (isBeside || (s_endsAtStage && !isWide && (top < 0.0f || bottom > height))) {
        metal::effects::SetFit(kHostFitClipped);
        return;
    }
    const bool isTurned = matrix.m_b != 0.0f || matrix.m_c != 0.0f;
    if (!isTurned && left <= kTolerance && top <= kTolerance && right >= width - kTolerance &&
        bottom >= height - kTolerance) {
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
