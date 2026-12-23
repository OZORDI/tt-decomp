/**
 * ball_splash.cpp — the marks of the ball where it hits the table or a paddle, and its shadow
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A mark grows and turns around while it fades. The faster the ball turns, the
 * more its color goes from that of a ball without spin to the one of its spin.
 */

#include "ball_splash.hpp"

#include "game/camera/camera_viewport.hpp"
#include "game/player/pong_player_internal.hpp"
#include "game/pong_lerp_queue.hpp"
#include "graphics/grc_immediate.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/data/dat_parser.hpp"
#include "game/camera/replay_data.hpp"

#include <cmath>

using namespace pongGuest;

struct fiAssetManager;

extern void*    g_pHudOverlay;              // @ 0x825EBAA0  the current cameraViewport
extern void*    g_pCharDataMgr;             // @ 0x8271A2E4
extern "C" const float g_identityMatrix[16];       // @ 0x825CB800
extern uint32_t g_assetManager[];           // @ 0x825D0080  the depth of its folder stack is at +0x600
extern uint32_t g_phFrameIndex;             // @ 0x826065DC  the frame that is being filled
extern "C" uint32_t g_phFrameCounter;       // @ 0x825C4898  the frame that is being drawn
extern uint32_t g_prngState[2];             // @ 0x825CA2C8

extern void  fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);    // @ 0x822E2E60
extern float gdSpin_GetRevolutions(const void* settings, uint32_t direction, int32_t swingType, bool isServe);    // @ 0x8220E1B0
extern "C" void grcState_SetTexture(int group, int stage, void* texture);               // @ 0x820F76F8 (was hudFlashBase_76F8_g)  selects a texture
extern "C" uint32_t* util_PackColorRGBA(uint32_t* outColor, const float* rgba);         // @ 0x8223F840
extern "C" void nop_8240E6D0(const char* format, ...);                                  // @ 0x8240E6D0

fxBallSplashLook g_ballSplashLooks[fxBallSplash2D::kMarkCount];    // @ 0x82630730

namespace {

constexpr float kFullTurn   = 6.2831855f;   // @ 0x8202C02C
constexpr float kFarBelow   = -1000.0f;     // @ 0x82079C04
constexpr float kTableGap   = 0.005f;       // @ 0x8202D17C  between the table and its mark
constexpr float kRandomTurn = 7.490141e-07f;    // @ 0x8207A090  a full turn / 2^23

const char* const kLookNames[fxBallSplash2D::kMarkCount] = {"paddlesplash", "tablesplash"};    // @ 0x825C2DC8
grcTexture* s_textures[fxBallSplash2D::kMarkCount];    // @ 0x82602800

float       s_shadowColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};    // @ 0x825D0F40
float       s_shadowScale    = 2.5f;                        // @ 0x825C2DC4
grcTexture* s_pShadowTexture = nullptr;                     // @ 0x8260669C
/** Place of the ball in the two frames. */
alignas(16) vec3 s_shadowMatrices[2][4];                    // @ 0x82630810

pongBallInstance* Ball() {
    return ReadGuestPtr<pongBallInstance>(GuestPtr<void>(g_gameBallStatePtr), 0);
}

const vec3* BallMatrix(const pongBallInstance* ball) {
    return &FieldAt<vec3>(ball, 0x10);
}

gdBallPredictData* BallPrediction() {
    return ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14);
}

/** Angular speed of a ball with the full spin of the last shot. */
float FullSpin() {
    const pongBallHitData* const shot = ShotEntry(g_currentInputSlot);
    const bool isServe = (FieldAt<uint16_t>(shot, 0xC6) & 0x1000) != 0;
    return gdSpin_GetRevolutions(ReadGuestPtr<void>(g_pCharDataMgr, 0x14), shot->GetSpinDirection(),
                                 shot->m_swingType, isServe) * kFullTurn;
}

/** Turn of a mark for a ball that turns with `speed` around the vertical axis. */
float TurnForSpin(float speed, float maxAngle) {
    const float fullSpin = FullSpin();
    return (fullSpin > 0.0f ? -1.0f / fullSpin * speed : 0.0f) * maxAngle;
}

float RandomAngle() {
    const uint64_t product = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
    g_prngState[0] = static_cast<uint32_t>(product);
    g_prngState[1] = static_cast<uint32_t>(product >> 32);
    return static_cast<float>(g_prngState[0] & 0x7FFFFF) * kRandomTurn;
}

grcTexture* LoadTexture(const char* name) {
    return g_pGrcTextureFactory->Create(name);
}

void PushTextureFolder() {
    fiAssetManager_PushFolder(reinterpret_cast<fiAssetManager*>(g_assetManager), "tex");
}

void PopFolder() {
    --g_assetManager[0x600 / 4];
}

}  // namespace

// ── Tuning ──────────────────────────────────────────────────────────────────

/** fxBallSplashLook::RegisterFields @ 0x82389950 | size: 0x174 (was pongHairData_9950_fw) */
void fxBallSplashLook::RegisterFields(rage::datParser* parser) {
    parser->AddValue(1, "Enable", &m_isEnabled);
    parser->AddValue(9, "TopSpinColor", m_topspinColor);
    parser->AddValue(9, "BackSpinColor", m_backspinColor);
    parser->AddValue(9, "NoSpinColor", m_noSpinColor);
    parser->AddValue(7, "BeginSize", m_beginSize);
    parser->AddValue(7, "EndSizeSmall", m_endSizeSmall);
    parser->AddValue(7, "EndSizeLarge", m_endSizeLarge);
    parser->AddValue(6, "ScaleTimeFast", &m_scaleTimeFast);
    parser->AddValue(6, "ScaleTimeSlow", &m_scaleTimeSlow);
    parser->AddValue(6, "MaxRotAngle", &m_maxRotAngle);
}

void fxBallSplash2D::ResetLooks() {
    for (int i = 0; i < kMarkCount; ++i) {
        s_textures[i] = nullptr;
        g_ballSplashLooks[i] = fxBallSplashLook();
    }
}

/** fxBallSplash2D::LoadTuning @ 0x82389AC8 | size: 0x10C (was pongHairData_9AC8_g) */
void fxBallSplash2D::LoadTuning() {
    rage::datParser parser("BallSplashData");
    for (int i = 0; i < kMarkCount; ++i)
        g_ballSplashLooks[i].RegisterFields(parser.AddParser(kLookNames[i]));
    if (!parser.Load("ballsplash", "fx"))
        nop_8240E6D0("Cannot load ball splash tuning file ballsplash.fx!");

    PushTextureFolder();
    for (int i = 0; i < kMarkCount; ++i) {
        if (s_textures[i] == nullptr)
            s_textures[i] = LoadTexture(kLookNames[i]);
    }
    PopFolder();
}

/** fxBallShadow::LoadTuning @ 0x8238A968 | size: 0x100 (was pongHairData_A968_g) */
void fxBallShadow::LoadTuning() {
    rage::datParser parser("BallShadowData");
    parser.AddValue(9, "Color", s_shadowColor);
    parser.AddValue(6, "Scale", &s_shadowScale);
    if (!parser.Load("ballshadow", "fx"))
        nop_8240E6D0("Cannot load ball shadow tuning file ballshadow.fx!");
    if (s_pShadowTexture == nullptr) {
        PushTextureFolder();
        s_pShadowTexture = LoadTexture("ballshadow");
        PopFolder();
    }
}

// ── Marks ───────────────────────────────────────────────────────────────────

void fxBallSplash2D::Mark::Reset() {
    m_isActive = 0;
    for (float (&corner)[2] : m_corners) {
        corner[0] = 0.0f;
        corner[1] = kFarBelow;
    }
    m_position.x = 0.0f;
    m_position.y = kFarBelow;
    m_position.z = 1000.0f;
    m_age        = 0.0f;
    m_startAngle = 0.0f;
    m_turn       = 0.0f;
}

/** fxBallSplash2D::Reset @ 0x82389BD8 | size: 0x74 */
fxBallSplash2D* fxBallSplash2D::Reset() {
    for (Mark& mark : m_marks)
        mark.Reset();
    return this;
}

/** fxBallSplash2D::StartMark @ 0x8238A8C8 | size: 0xA0 (was fxBallSplash2D_A8C8_h) */
__attribute__((always_inline)) inline void fxBallSplash2D::StartMark(int mark) {
    if (!g_ballSplashLooks[mark].m_isEnabled)
        return;
    const pongBallInstance* const ball = Ball();
    if (ball == nullptr)
        return;
    m_marks[mark].m_isActive = 1;
    m_marks[mark].m_position = BallMatrix(ball)[3];
    if (mark == kTableMark) {
        const void* const bound = ReadGuestPtr<void>(ReadGuestPtr<void>(ball, 0x04), 0x0C);
        m_marks[kTableMark].m_position.y -= FieldAt<float>(bound, 0x08) - kTableGap;
    }
}

/**
 * fxBallSplash2D::OnMessage @ 0x82389C50 | size: 0x384 (was fxBallSplash2D_rtti_7198_1)
 *
 * The mark before the paddle gets the spin of the ball as it is now, the one on
 * the table the spin it has after the bounce.
 */
void fxBallSplash2D::OnMessage(const pongMessage* message) {
    enum { kBounceTableA = 1, kBounceTableB, kBouncePaddleA, kBouncePaddleB };
    if (message->m_id == kBouncePaddleA || message->m_id == kBouncePaddleB) {
        Mark& mark = m_marks[kPaddleMark];
        mark.Reset();
        alignas(16) vec3 velocity;
        alignas(16) vec3 spin = {};
        if (!BallPrediction()->GetCurrentVelocity(&velocity, &spin))
            return;
        mark.m_turn       = TurnForSpin(spin.y, g_ballSplashLooks[kPaddleMark].m_maxRotAngle);
        mark.m_startAngle = RandomAngle();
        StartMark(kPaddleMark);
    }
    if (message->m_id == kBounceTableA || message->m_id == kBounceTableB) {
        Mark& mark = m_marks[kTableMark];
        mark.Reset();
        alignas(16) vec3 velocity;
        alignas(16) vec3 spin = {};
        if (!BallPrediction()->GetNextVelocity(&velocity, &spin))
            return;
        mark.m_turn       = TurnForSpin(spin.y, g_ballSplashLooks[kTableMark].m_maxRotAngle);
        mark.m_startAngle = RandomAngle();
        StartMark(kTableMark);
    }
}

/**
 * fxBallSplash2D::Update @ 0x82389FD8 | size: 0x350 (was phBoundCapsule_9FD8_g)
 *
 * Turns and resizes the two marks. The first one plays its size and angle
 * backwards. A ball with topspin has other sizes and times.
 */
void fxBallSplash2D::Update() {
    if (Ball() == nullptr)
        return;
    alignas(16) vec3 velocity = {};
    alignas(16) vec3 spin     = {};
    if (!BallPrediction()->GetNextVelocity(&velocity, &spin))
        return;

    const bool isTopspin = (velocity.z > 0.0f && spin.x > 0.0f) || (velocity.z < 0.0f && spin.x < 0.0f);
    for (int i = 0; i < kMarkCount; ++i) {
        Mark& mark = m_marks[i];
        const fxBallSplashLook& look = g_ballSplashLooks[i];
        if (!mark.m_isActive)
            continue;
        if (GuestPtr<gdReplayMgr>(g_pReplayMgr)->m_state == gdReplayMgr::kPlaying)
            mark.m_isActive = 0;
        mark.m_age += g_cm_frameTime;
        const float duration = isTopspin ? look.m_scaleTimeFast : look.m_scaleTimeSlow;
        if (mark.m_age >= duration)
            mark.m_isActive = 0;
        if (!mark.m_isActive)
            continue;

        float part = duration > 0.0f ? mark.m_age / duration : 1.0f;
        if (i == kPaddleMark)
            part = 1.0f - part;
        const float (&end)[2] = isTopspin ? look.m_endSizeLarge : look.m_endSizeSmall;
        const float height = ((end[1] - look.m_beginSize[1]) * part + look.m_beginSize[1]) * 0.5f;
        const float width  = ((end[0] - look.m_beginSize[0]) * part + look.m_beginSize[0]) * 0.5f;
        mark.m_corners[0][0] = -width;
        mark.m_corners[0][1] = -height;
        mark.m_corners[1][0] = -width;
        mark.m_corners[1][1] = height;
        mark.m_corners[2][0] = width;
        mark.m_corners[2][1] = -height;
        mark.m_corners[3][0] = width;
        mark.m_corners[3][1] = height;

        float angle = mark.m_turn * part + mark.m_startAngle;
        if (angle > kFullTurn)
            angle -= kFullTurn;
        for (float (&corner)[2] : mark.m_corners) {
            const float x = corner[0], y = corner[1];
            corner[0] = std::cos(angle) * x - std::sin(angle) * y;
            corner[1] = std::cos(angle) * y + std::sin(angle) * x;
            corner[0] += mark.m_position.x;
            corner[1] += i == kPaddleMark ? mark.m_position.y : mark.m_position.z;
        }
    }
}

/** fxBallSplash2D::OnAdded @ 0x8238A328 | size: 0x15C (was fxBallSplash2D_rtti_71A8_1) — copies the marks for the frame. */
void fxBallSplash2D::OnAdded() {
    const uint32_t frame = g_phFrameIndex;
    vec3& velocity = m_frameVelocities[frame];
    vec3& spin     = m_frameAngularVelocities[frame];
    if (!BallPrediction()->GetCurrentVelocity(&velocity, &spin)) {
        for (Mark& mark : m_marks)
            mark.m_isActive = 0;
        velocity = {};
        spin     = {};
    }
    for (int i = 0; i < kMarkCount; ++i)
        m_frameMarks[frame][i] = m_marks[i];
}

/** fxBallSplash2D::Draw @ 0x8238A488 | size: 0x440 (was fxBallSplash2D_rtti_71A8_0) */
void fxBallSplash2D::Draw(int) {
    if (Ball() == nullptr)
        return;
    grcSetState(grcsBlendSet, grcbsAdd);
    grcState_FlushIfNeeded();

    const uint32_t frame = g_phFrameCounter;
    const vec3 velocity  = m_frameVelocities[frame];
    const vec3 spin      = m_frameAngularVelocities[frame];
    const float fullSpin = FullSpin();
    if (fullSpin <= 0.0f)
        return;
    const bool isTopspin = (velocity.z > 0.0f && spin.x > 0.0f) || (velocity.z < 0.0f && spin.x < 0.0f);

    const auto& identity = reinterpret_cast<const rage::cmMatrix34&>(g_identityMatrix);
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(identity, identity);
    for (int i = 0; i < kMarkCount; ++i) {
        const Mark& mark = m_frameMarks[frame][i];
        if (!mark.m_isActive)
            continue;
        const fxBallSplashLook& look = g_ballSplashLooks[i];
        grcState_SetTexture(0, 0, s_textures[i] != nullptr ? s_textures[i] : g_pNoneTexture);

        const float (&spinColor)[4] = isTopspin ? look.m_topspinColor : look.m_backspinColor;
        const float amount = rage::cmSaturate(std::fabs(spin.x / fullSpin));
        float color[4];
        for (int channel = 0; channel < 3; ++channel)
            color[channel] = __builtin_fmaf(spinColor[channel] - look.m_noSpinColor[channel], amount, look.m_noSpinColor[channel]);
        color[3] = rage::cmSaturate(1.0f - mark.m_age / look.m_scaleTimeSlow);
        uint32_t packedColor;
        util_PackColorRGBA(&packedColor, color);

        grcBegin(grcdmTriangleStrip, 4);
        for (int corner = 0; corner < 4; ++corner) {
            const float (&place)[2] = mark.m_corners[corner];
            const float u = corner < 2 ? 0.0f : 1.0f;
            const float v = corner % 2 == 0 ? 1.0f : 0.0f;
            if (i == kTableMark)
                grcVertex(place[0], mark.m_position.y, place[1], 0.0f, 0.0f, -1.0f, packedColor, u, v);
            else
                grcVertex(place[0], place[1], mark.m_position.z, 0.0f, 0.0f, -1.0f, packedColor, u, v);
        }
        grcEnd();
    }
    pongDrawBucket_SetDefaultSamplerStates();
}

// ── Shadow ──────────────────────────────────────────────────────────────────

/** fxBallShadow::OnAdded @ 0x8238AA68 | size: 0x6C (was fxBallShadow_rtti_7188_1) */
void fxBallShadow::OnAdded() {
    const pongBallInstance* const ball = Ball();
    if (ball == nullptr)
        return;
    for (int row = 0; row < 4; ++row)
        s_shadowMatrices[g_phFrameIndex][row] = BallMatrix(ball)[row];
}
