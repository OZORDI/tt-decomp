/**
 * fx_ball_trail.cpp — trails of light behind the ball and behind the arm of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "fx_ball_trail.hpp"

#include "game/ball/pong_ball.hpp"
#include "game/camera/camera_viewport.hpp"
#include "game/player/pong_player_internal.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_lerp_queue.hpp"
#include "game/pong_post_effects.hpp"
#include "graphics/grc_effect.hpp"
#include "graphics/grc_immediate.hpp"
#include "graphics/grc_sprite.hpp"
#include "graphics/grc_state.hpp"
#include "rage/audio/aud_text_file.hpp"
#include "rage/data/dat_parser.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "game/camera/replay_data.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

using namespace pongGuest;

extern void*    g_pHudOverlay;                     // @ 0x825EBAA0  the current cameraViewport
extern void*    g_pCharDataMgr;                    // @ 0x8271A2E4
extern void*    g_activeBallNodePtr;               // @ 0x82606570
extern uint32_t g_phFrameIndex;                    // @ 0x826065DC  the frame that is being filled
extern "C" uint32_t g_phFrameCounter;              // @ 0x825C4898  the frame that is being drawn
extern "C" const float g_identityMatrix[16];       // @ 0x825CB800
extern uint8_t  lbl_825C5EC8[];                    // @ 0x825C5EC8  the cheats; [0x10] no effects of the ball
extern float    g_ballSpinPower;                   // @ 0x825C4940  spin of the last hit, 0 to 1

extern float   gdSpin_GetRevolutions(const void* settings, uint32_t direction, int32_t swingType, bool isServe);    // @ 0x8220E1B0
extern int32_t pongShot_GetSpinOctant(const vec3* spin, const vec3* velocity);          // @ 0x821D61A8
extern int     WrapInclusive(int value, int low, int high);                             // @ 0x820DC4E8
extern "C" uint32_t* util_PackColorRGBA(uint32_t* outColor, const float* rgba);         // @ 0x8223F840
extern "C" void grcState_SetTexture(int group, int stage, void* texture);               // @ 0x820F76F8 (was hudFlashBase_76F8_g)  selects a texture
extern "C" void nop_8240E6D0(const char* format, ...);                                  // @ 0x8240E6D0

fxTrailDataMgr* g_pTrailDataMgr = nullptr;    // @ 0x8271A394

namespace {

constexpr float kFullTurn    = 6.2831855f;    // @ 0x8202C02C
constexpr float kBallRadius  = 0.02f;         // @ 0x825C8138
constexpr float kSectionStep = 0.01f;         // @ 0x825C8078  metres between the positions of AddPosition

const char* const kSpinNames[fxBallTrailData::kSpinCount] = {    // @ 0x825C2E28, followed by "num_spins"
    "top_spin", "top_left_spin", "left_spin", "back_left_spin", "back_spin", "back_right_spin", "right_spin", "top_right_spin",
    "no_spin"};
const char* const kPowerNames[fxBallTrailData::kPowerCount] = {    // @ 0x825C2E50
    "ball_normal", "ball_partial_itz", "ball_full_itz", "ball_max_itz"};
const char* const kKindNames[fxTrailDataMgr::kKindCount] = {       // @ 0x825C2E60
    "ball_normal", "creature_pow", "ball_comet"};

int Round(float value) {
    return static_cast<int>(value < 0.0f ? value - 0.5f : value + 0.5f);
}

vec3 Subtract(const vec3& a, const vec3& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z, 0.0f};
}

vec3 Cross(const vec3& a, const vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x, 0.0f};
}

/** 0 for equal positions, like the original. */
float Distance(const vec3& a, const vec3& b) {
    const vec3 way = Subtract(a, b);
    return __builtin_sqrtf(way.x * way.x + way.y * way.y + way.z * way.z);
}

/** a + (b - a) * part */
vec3 Interpolate(const vec3& a, const vec3& b, float part) {
    return {__builtin_fmaf(b.x - a.x, part, a.x), __builtin_fmaf(b.y - a.y, part, a.y), __builtin_fmaf(b.z - a.z, part, a.z), 0.0f};
}

/** Color of a part of a trail, faded with the ball and packed. */
uint32_t GetColor(const float* startColor, const float* endColor, float part, float alpha) {
    float start[4];
    float end[4];
    std::memcpy(start, startColor, sizeof(start));
    std::memcpy(end, endColor, sizeof(end));
    start[3] = alpha * start[3];
    end[3]   = alpha * end[3];
    float color[4];
    for (int i = 0; i < 4; ++i)
        color[i] = __builtin_fmaf(end[i] - start[i], part, start[i]);
    uint32_t packedColor;
    util_PackColorRGBA(&packedColor, color);
    return packedColor;
}

float ActiveBallAlpha() {
    return static_cast<const gmBallNode*>(g_activeBallNodePtr)->m_fadeValue;
}

void DrawVertex(const vec3& position, const vec3& normal, uint32_t color, float u, float v) {
    grcVertex(position.x, position.y, position.z, normal.x, normal.y, normal.z, color, u, v);
}

}  // namespace

// ── Tuning ──────────────────────────────────────────────────────────────────

/** fxTrailData::RegisterFields @ 0x82380938 | size: 0x114 */
void fxTrailData::RegisterFields(rage::datParser* parser) {
    parser->AddValue(5, "Length", &m_length);
    parser->AddValue(6, "Converge", &m_converge);
    parser->AddValue(6, "FadeOutTime", &m_fadeOutTime);
    parser->AddValue(9, "StartColor", m_startColor);
    parser->AddValue(9, "EndColor", m_endColor);
    parser->AddValue(1, "refractTrail", &m_isRefracting);
    parser->AddValue(1, "drawAsVolume", &m_isVolume);
}

/** fxBallTrailData::fxBallTrailData @ 0x82380A50 | size: 0x11C (was fxTrailData_0A50_wrh) */
fxBallTrailData::fxBallTrailData() {
    for (int i = 0; i < kPowerCount; ++i) {
        m_lengths[i]     = 2.0f;
        m_alphaScales[i] = 1.0f;
    }
    for (float (&color)[4] : m_spinColors)
        for (float& component : color)
            component = 1.0f;
}

/** fxBallTrailData::RegisterFields @ 0x82380BB8 | size: 0x180. The colors of the start and the end and the time to fade out are not read. */
void fxBallTrailData::RegisterFields(rage::datParser* parser) {
    char name[256];
    parser->AddValue(5, "Length", &m_length);
    parser->AddValue(6, "Converge", &m_converge);
    for (int i = 0; i < kPowerCount; ++i) {
        std::sprintf(name, "trail_length_%s", kPowerNames[i]);
        parser->AddValue(6, name, &m_lengths[i]);
        std::sprintf(name, "swing_power_alpha_scale_%s", kPowerNames[i]);
        parser->AddValue(6, name, &m_alphaScales[i]);
    }
    for (int i = 0; i < kSpinCount; ++i) {
        std::sprintf(name, "trail_color_%s", kSpinNames[i]);
        parser->AddValue(9, name, m_spinColors[i]);
    }
    parser->AddValue(1, "refractTrail", &m_isRefracting);
    parser->AddValue(1, "drawAsVolume", &m_isVolume);
}

/** fxTrailDataMgr::fxTrailDataMgr @ 0x82380D38 | size: 0x144 */
fxTrailDataMgr::fxTrailDataMgr() {
    m_pData[kBallNormal]    = new fxBallTrailData;
    m_pData[kCreaturePower] = new fxTrailData;
    m_pData[kBallComet]     = new fxBallTrailData;
}

/** fxTrailDataMgr::~fxTrailDataMgr @ 0x82380ED0 | size: 0x68 */
fxTrailDataMgr::~fxTrailDataMgr() {
    for (fxTrailData* data : m_pData)
        delete data;
}

/** fxTrailDataMgr::LoadTuning @ 0x82380F38 | size: 0xD8 (was pongHairData_0F38_g) */
void fxTrailDataMgr::LoadTuning() {
    rage::datParser parser("TrailData");
    for (int i = 0; i < kKindCount; ++i)
        m_pData[i]->RegisterFields(parser.AddParser(kKindNames[i]));
    fiAssetManager_PushFolder(&g_assetManager, "$/fx");
    if (!parser.Load("trail", "fx"))
        nop_8240E6D0("Cannot load trail tuning file trail.fx!");
    --g_assetManager.m_folderDepth;
}

// ── fxTrail ─────────────────────────────────────────────────────────────────

/** fxTrail::Reset @ 0x82381150 | size: 0xB8 */
void fxTrail::Reset() {
    if (m_pData != nullptr) {
        for (int i = 0; i < m_pData->m_length; ++i)
            m_sections[i] = {};
    }
    m_end            = 0;
    m_count          = 0;
    m_fadeTime       = -1.0f;
    m_fadeStartScale = 1.0f;
    m_lengthScale    = 1.0f;
    m_isFirst        = true;
    m_alpha          = 1.0f;
    m_unkB464        = 0.0f;
}

/** fxTrail::SetLook @ 0x82381208 | size: 0x2C */
void fxTrail::SetLook(int kind, int32_t power, fxBallTrailShader* shader) {
    m_power   = power;
    m_pShader = shader;
    m_pData   = g_pTrailDataMgr->m_pData[kind];
}

/**
 * fxTrail::AddPosition @ 0x82381238 | size: 0x2C0
 *
 * Only for a look that is an fxBallTrailData. The length of the trail depends
 * on the power and on the spin of the ball.
 */
void fxTrail::AddPosition(const vec3* position, const vec3* otherEnd) {
    float distance = Distance(*position, m_lastPosition);
    if (m_isFirst) {
        m_lastPosition  = *position;
        m_isFirst       = false;
        m_unkB464       = 0.0f;
        m_firstPosition = *position;
        distance        = kSectionStep;
    }
    const auto* const data = static_cast<const fxBallTrailData*>(m_pData);
    const float spinScale = (g_ballSpinPower + 1.0f) * 0.5f;
    while (distance > kSectionStep) {
        const vec3 direction = NormalizeOrZero(Subtract(*position, m_lastPosition));
        m_lastPosition = {direction.x * kSectionStep + m_lastPosition.x, direction.y * kSectionStep + m_lastPosition.y,
                          direction.z * kSectionStep + m_lastPosition.z, 0.0f};
        m_sections[m_end].m_ends[0] = m_lastPosition;
        m_sections[m_end].m_ends[1] = *otherEnd;
        distance = Distance(*position, m_lastPosition);
        m_end    = WrapInclusive(m_end + 1, 0, kMaxSections - 1);
        const int length = Round(data->m_lengths[m_power] * spinScale * m_lengthScale);
        ++m_count;
        m_count = m_count < 0 ? 0 : std::min(m_count, length);
    }
}

/** fxTrail::AddSection @ 0x823814F8 | size: 0x288 */
void fxTrail::AddSection(const vec3* end, const vec3* endBefore, const vec3* otherEnd, const vec3* otherEndBefore) {
    Section& section = m_sections[m_end];
    section.m_ends[0] = *end;
    section.m_ends[1] = *otherEnd;
    Section& normals = m_normals[m_end];
    normals.m_ends[0] = NormalizeOrZero(Cross(Subtract(*end, *otherEnd), Subtract(*end, *endBefore)));
    normals.m_ends[1] = NormalizeOrZero(Cross(Subtract(*otherEnd, *otherEndBefore), Subtract(*otherEnd, *end)));

    int length = Round(static_cast<float>(m_pData->m_length) * m_lengthScale);
    if (length == 0)
        length = 1;
    m_end   = WrapInclusive(m_end + 1, 0, length - 1);
    m_count = std::min(m_count + 1, length);
}

/** fxTrail::UpdateFade @ 0x82381780 | size: 0x68 */
void fxTrail::UpdateFade() {
    if (!(m_fadeTime >= 0.0f))
        return;
    m_fadeTime -= g_cm_frameTime;
    if (m_fadeTime < 0.0f)
        Reset();
    else
        m_lengthScale = m_fadeStartScale / m_pData->m_fadeOutTime * m_fadeTime;
}

/** fxTrail::Draw @ 0x823817E8 | size: 0x7C */
void fxTrail::Draw(int) {
    const float* const endColor = m_pData->GetEndColor(0);
    DrawSections(m_pData->GetStartColor(0), endColor, 0);
}

/** The pictures of a trail that is drawn as a volume, the oldest one first. */
inline void fxTrail::DrawVolume(int frame, const float* startColor, const float* endColor) const {
    constexpr int kBatchSize = 32;
    const int count = m_frameCounts[frame];
    g_grcSpriteFrames = g_grcGridFrames[0];
    grcBindTexture(m_pShader->m_pTrailTexture);
    const int first = WrapInclusive(m_frameEnds[frame] - count, 0, kMaxSections - 1);
    int batchSize = std::min(count, kBatchSize);
    grcBegin(grcdmQuads, 4 * batchSize);
    int batchCount = 0;
    for (int i = 0; i < count; ++i) {
        if (batchCount >= batchSize) {
            batchSize = std::min(count - i, kBatchSize);
            grcEnd();
            grcBegin(grcdmQuads, 4 * batchSize);
            batchCount = 0;
        }
        const float place = std::clamp(static_cast<float>(i) / static_cast<float>(count), 0.0f, 1.0f);
        const float age   = 1.0f - place;
        const uint32_t color = GetColor(startColor, endColor, age, ActiveBallAlpha() * m_alpha);
        const int section = (first + i) % kMaxSections + (first + i < 0 ? kMaxSections : 0);
        const float sizeRate = __builtin_fmaf(1.0f - m_pData->m_converge, kBallRadius, -kBallRadius);
        const float size     = __builtin_fmaf(sizeRate, age, kBallRadius);
        const vec3 position = m_frameSections[frame][section].m_ends[0];
        grcSprite_Draw(0, 0.0f, position.x, position.y, position.z, size, size, color);
        ++batchCount;
    }
    if (batchCount != 0)
        grcEnd();
}

/** A trail that is drawn as a surface. The newest section has the color `endColor`. */
inline void fxTrail::DrawStrip(int frame, const float* startColor, const float* endColor) const {
    constexpr int kMaxStripSections = 512;
    const int count = m_frameCounts[frame];
    int i = 0;
    int stripEnd = std::min(count, kMaxStripSections);
    for (;;) {
        grcBegin(grcdmTriangleStrip, std::min(2 * (count - i), 2 * kMaxStripSections));
        for (; i < stripEnd; ++i) {
            const int index = WrapInclusive(m_frameEnds[frame] + i, 0, count - 1);
            const float part = static_cast<float>(count - i) / static_cast<float>(count);
            const uint32_t color = GetColor(startColor, endColor, part, m_alpha * ActiveBallAlpha());
            const Section& section = m_frameSections[frame][index];
            const Section& normals = m_frameNormals[frame][index];
            const float narrowing = m_pData->m_converge * part * 0.5f;
            DrawVertex(Interpolate(section.m_ends[0], section.m_ends[1], narrowing), normals.m_ends[0], color, 0.0f, part);
            DrawVertex(Interpolate(section.m_ends[1], section.m_ends[0], narrowing), normals.m_ends[1], color, 1.0f, part);
        }
        grcEnd();
        if (stripEnd == count)
            break;
        stripEnd = std::min(count, stripEnd + kMaxStripSections);
    }
}

/** fxTrail::DrawSections @ 0x82381868 | size: 0x8E4 (was hudFlashBase_1868_g) */
void fxTrail::DrawSections(const float* startColor, const float* endColor, int) const {
    const int frame = g_phFrameCounter;
    if (m_frameCounts[frame] < 2)
        return;
    const auto& identity = reinterpret_cast<const rage::cmMatrix34&>(g_identityMatrix);
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(identity, identity);
    grcState_SetTexture(0, 0, g_pNoneTexture);
    grcSetState(grcsBlendSet, grcbsAdd);
    grcSetState(7, 0);

    const bool isVolume = m_pData->m_isVolume;
    if (m_pData->m_isRefracting) {
        const pongPostEffects* const effects = static_cast<const pongPostEffects*>(g_renderContext);
        if (!effects->m_bIsDrawingCourt) {
            if (m_pShader->m_frameTextureVar != 0)
                m_pShader->m_pShader->m_effect.SetVar(m_pShader->m_frameTextureVar, effects->m_pCourt);
            if (m_pShader->m_bumpTextureVar != 0)
                m_pShader->m_pShader->m_effect.SetVar(m_pShader->m_bumpTextureVar, m_pShader->m_pBumpTexture);
            const float screenSize[2] = {1280.0f, 720.0f};
            if (m_pShader->m_screenSizeVar != 0)
                m_pShader->m_pShader->m_effect.SetVar(m_pShader->m_screenSizeVar, screenSize);
        }
        if (isVolume) {
            if (m_pShader->m_bumpTextureVar != 0)
                m_pShader->m_pShader->m_effect.SetVar(m_pShader->m_bumpTextureVar, m_pShader->m_pTrailTexture);
            g_grmForcedVariant = g_refractingSpriteVariant;
        }
        fxBallTrailShader* const shader = m_pShader;
        shader->m_pShader->BeginDraw(0, true, 0);
        shader->m_pShader->Bind(0);
    }

    if (isVolume)
        DrawVolume(frame, startColor, endColor);
    else
        DrawStrip(frame, startColor, endColor);

    if (m_pData->m_isRefracting) {
        fxBallTrailShader* const shader = m_pShader;
        shader->m_pShader->UnBind();
        shader->m_pShader->EndDraw();
        if (isVolume)
            g_grmForcedVariant = -1;
    }
}

/** fxTrail::OnAdded @ 0x82382150 | size: 0xE0 — copies what is needed to draw the frame. */
void fxTrail::OnAdded() {
    // Trails that refract are not shown in replays.
    if (m_pData->m_isRefracting && GuestPtr<gdReplayMgr>(g_pReplayMgr)->m_state == gdReplayMgr::kPlaying && m_count > 0)
        Reset();
    const uint32_t frame = g_phFrameIndex;
    m_frameCounts[frame] = m_count;
    m_frameEnds[frame]   = m_end;
    std::memcpy(m_frameSections[frame], m_sections, sizeof(m_sections));
    std::memcpy(m_frameNormals[frame], m_normals, sizeof(m_normals));
}

// ── fxBallTrail ─────────────────────────────────────────────────────────────

/** fxBallTrail::fxBallTrail @ 0x822812A8 | size: 0x5C */
fxBallTrail::fxBallTrail() {}

/** fxBallTrail::Draw @ 0x82382450 | size: 0x60 */
void fxBallTrail::Draw(int) {
    const uint32_t frame = g_phFrameCounter;
    if (m_isShown[frame])
        DrawSections(m_frameStartColors[frame], m_frameEndColors[frame], 1);
    pongDrawBucket_SetDefaultSamplerStates();
}

/** fxBallTrail::OnAdded @ 0x82382230 | size: 0x220 — the color is that of the spin. */
void fxBallTrail::OnAdded() {
    fxTrail::OnAdded();
    const uint32_t frame = g_phFrameIndex;
    m_isShown[frame] = true;
    alignas(16) vec3 velocity = {};
    alignas(16) vec3 angularVelocity;
    if (ReadGuestPtr<void>(GuestPtr<void>(g_gameBallStatePtr), 0) == nullptr || lbl_825C5EC8[0x10]) {
        m_isShown[frame] = false;
        return;
    }
    const auto prediction = [] { return ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14); };
    if (!prediction()->GetNextVelocity(&velocity, &angularVelocity)) {
        m_isShown[frame] = false;
        return;
    }
    const vec3 firstSpin     = prediction()->m_initialAngularVelocity;
    const vec3 firstVelocity = prediction()->m_initialVelocity;
    if (__builtin_fmaf(velocity.z, velocity.z, velocity.x * velocity.x) < 1.0f) {    // flies straight up or down
        m_isShown[frame] = false;
        return;
    }
    const uint32_t direction = ShotEntry(g_currentInputSlot)->GetSpinDirection();
    if (gdSpin_GetRevolutions(ReadGuestPtr<void>(g_pCharDataMgr, 0x14), direction, 0, false) * kFullTurn <= 0.0f)
        return;    // keeps the colors of an earlier frame
    const auto* const data = static_cast<const fxBallTrailData*>(m_pData);
    const float* const color = data->GetSpinColor(pongShot_GetSpinOctant(&firstSpin, &firstVelocity));
    float startColor[4];
    float endColor[4];
    std::memcpy(startColor, color, sizeof(startColor));
    std::memcpy(endColor, color, sizeof(endColor));
    startColor[3] = data->m_alphaScales[m_power] * startColor[3];
    endColor[3]   = 0.0f;
    std::memcpy(m_frameStartColors[frame], startColor, sizeof(startColor));
    std::memcpy(m_frameEndColors[frame], endColor, sizeof(endColor));
}
