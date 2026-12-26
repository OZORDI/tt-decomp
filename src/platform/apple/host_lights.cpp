/**
 * host_lights.cpp — the fog, the beams and the lamps of the level for the effects of the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The original draws a beam as a few planes with a pattern of dust and a lamp as a square that
 * faces the camera (fx_light_shaft_beam.cpp, pong_light_glow.cpp). Here both are places in the air, see scene_shaders.metal.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/host_lights.hpp"

#include <algorithm>
#include <cmath>

#include "game/pong_level_view.hpp"
#include "graphics/fx_light_shaft.hpp"
#include "graphics/fx_light_shaft_beam.hpp"
#include "graphics/fx_light_shaft_tune.hpp"
#include "graphics/pong_light_glow.hpp"

extern float g_gameTime;    // @ 0x825CAECC  seconds

namespace {

using metal::effects::Air;
using metal::effects::Camera;
using metal::effects::Glow;
using metal::effects::Shaft;

constexpr int kMaxShaftCount = 12;    // as in host_shader_types.h
constexpr int kMaxGlowCount = 48;

Shaft s_shafts[kMaxShaftCount];
Glow  s_glows[kMaxGlowCount];
Air   s_air{};

struct Vector {
    float x, y, z;
};

Vector operator-(const Vector& a, const Vector& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }

float Dot(const Vector& a, const Vector& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

Vector Cross(const Vector& a, const Vector& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Vector Normalize(const Vector& a) {
    const float size = std::sqrt(Dot(a, a));
    return size > 0.0f ? Vector{a.x / size, a.y / size, a.z / size} : Vector{};
}

template <typename Source>
Vector ToVector(const Source& source) {
    return {source.x, source.y, source.z};
}

void Write(float (&target)[3], const Vector& source) {
    target[0] = source.x;
    target[1] = source.y;
    target[2] = source.z;
}

/** The levels give colours as the screen takes them. */
float ToLight(float color) {
    return std::pow(std::max(color, 0.0f), 2.2f);
}

/** False if the camera does not see it: then it is too near, as in the original, and only makes the picture pale. */
bool Convert(const fxLightShaftTune& tune, const Vector& camera, Shaft& shaft) {
    const Vector position = ToVector(tune.m_matrix.m_aRows[3]);
    const Vector axis = Normalize(ToVector(tune.m_lookAtPos) - position);
    constexpr Vector kUp = {0.0f, 0.0f, 1.0f};
    constexpr Vector kOtherUp = {0.0f, 1.0f, 0.0f};
    const Vector right = Normalize(Cross(std::fabs(axis.z) < 0.99f ? kUp : kOtherUp, axis));
    const Vector up = Cross(axis, right);
    const float length = tune.m_farSize.z;
    if (length <= 0.0f || Dot(axis, axis) == 0.0f) {
        return false;
    }
    constexpr float kNearest = 8.0f;
    constexpr float kFade = 3.0f;
    const float middleX = position.x + axis.x * length * 0.5f;
    const float middleZ = position.z + axis.z * length * 0.5f;
    const float radius = std::hypot(tune.m_farSize.x, tune.m_farSize.y);
    const float opacity = std::clamp(
        (std::hypot(camera.x - middleX, camera.z - middleZ) - std::max(kNearest, radius)) / kFade, 0.0f, 1.0f);
    if (opacity == 0.0f) {
        return false;
    }
    Write(shaft.m_position, position);
    Write(shaft.m_axis, axis);
    Write(shaft.m_right, right);
    Write(shaft.m_up, up);
    shaft.m_length = length;
    shaft.m_falloff = tune.m_lightFalloffExp;
    shaft.m_near[0] = tune.m_nearSize.x;
    shaft.m_near[1] = tune.m_nearSize.y;
    shaft.m_far[0] = tune.m_farSize.x;
    shaft.m_far[1] = tune.m_farSize.y;
    // The way through the beam is about as long as it is wide; this makes it as bright as the planes were.
    constexpr float kBrightness = 0.35f;
    const float scale = tune.m_sampleColorMod * opacity * kBrightness / std::max(tune.m_farSize.x, 0.1f);
    const float colors[3] = {tune.m_ptxColorMod.x, tune.m_ptxColorMod.y, tune.m_ptxColorMod.z};
    for (int i = 0; i < 3; ++i) {
        shaft.m_color[i] = ToLight(colors[i]) * scale;
    }
    shaft.m_dust = std::clamp(tune.m_noiseScale, 0.0f, 1.0f);
    shaft.m_hasCorners = tune.m_useSquareCookie;
    return true;
}

void AddGlow(const rage::cmVec4& a, const rage::cmVec4& b, const rage::cmVec4& color, float size, int piece) {
    const int index = std::max(piece - 1, 0);
    if (s_air.m_glowCount == kMaxGlowCount || a.y < 0.0f || (g_pLightGlowMgr->m_visiblePieces & 1u << index) == 0) {
        return;
    }
    Glow& glow = s_glows[s_air.m_glowCount++];
    Write(glow.m_a, ToVector(a));
    Write(glow.m_b, ToVector(b));
    glow.m_size = size;
    const float brightness = g_pLevelDataManager->GetLevelBrightness();
    const float colors[3] = {color.x, color.y, color.z};
    for (int i = 0; i < 3; ++i) {
        glow.m_color[i] = ToLight(colors[i] * brightness) * color.w;
    }
}

/** A haze as strong as the fog of the level at the distance where that is complete. */
void SetFog(const gdLevelData& level) {
    constexpr float kLeast = 0.03f;
    constexpr float kMost = 0.2f;
    const float amount = std::clamp(level.m_fogMaxColorDensity, kLeast, kMost);
    const float size = std::max(level.m_fogEndPos - level.m_fogStartPos, 10.0f);
    // Without a density the colour of the level means nothing.
    const bool hasColor = level.m_fogMaxColorDensity > 0.0f;
    const Vector color = hasColor ? ToVector(level.m_fogColor) : Vector{0.42f, 0.45f, 0.5f};
    const float brightness = g_pLevelDataManager->GetLevelBrightness();
    s_air.m_fog[0] = ToLight(color.x * brightness);
    s_air.m_fog[1] = ToLight(color.y * brightness);
    s_air.m_fog[2] = ToLight(color.z * brightness);
    s_air.m_density = -std::log(1.0f - amount) / size;
    s_air.m_fogStart = std::max(level.m_fogStartPos, 0.0f);
    s_air.m_fogHeight = 3.0f;
}

}  // namespace

const Air* hostLights_Collect(const Camera& camera) {
    const gdLevelData* const pLevel = pongGetCurrentLevel();
    if (pLevel == nullptr) {
        return nullptr;
    }
    s_air = {};
    s_air.m_time = g_gameTime;
    SetFog(*pLevel);
    const Vector position = {camera.m_position[0], camera.m_position[1], camera.m_position[2]};
    if (const fxLightShaftMgr* const pManager = g_pLightShaftMgr; pManager != nullptr && pManager->m_bEnabled) {
        for (int i = 0; i < pManager->m_shaftCount && s_air.m_shaftCount < kMaxShaftCount; ++i) {
            const fxLightShaft& shaft = pManager->m_pShafts[i];
            if (shaft.m_isVisible && shaft.m_pTune != nullptr &&
                Convert(*shaft.m_pTune, position, s_shafts[s_air.m_shaftCount])) {
                ++s_air.m_shaftCount;
            }
        }
    }
    if (g_pLightGlowMgr != nullptr) {
        for (int i = 0; i < g_pLightGlowMgr->m_squareCount; ++i) {
            const pongLightGlowSquare& glow = *g_pLightGlowMgr->m_pSquares[i];
            AddGlow(glow.m_pos, glow.m_pos, glow.m_color, glow.m_size, glow.m_levelPieceAttachment);
        }
        for (int i = 0; i < g_pLightGlowMgr->m_capsuleCount; ++i) {
            const pongLightGlowCapsule& glow = *g_pLightGlowMgr->m_pCapsules[i];
            AddGlow(glow.m_posA, glow.m_posB, glow.m_color, glow.m_size, glow.m_levelPieceAttachment);
        }
    }
    s_air.m_pShafts = s_shafts;
    s_air.m_pGlows = s_glows;
    return &s_air;
}

#endif  // TT_PLATFORM_APPLE
