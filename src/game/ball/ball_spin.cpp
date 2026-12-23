/**
 * ball_spin.cpp — the arcs of light around the ball that show its spin
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The arcs lie in the plane that is at right angles to the axis of the spin
 * and go around the ball. Their color tells the direction of the spin.
 */

#include "ball_spin.hpp"

#include "game/camera/camera_viewport.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/data/gd_cheats.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/player/pong_player_internal.hpp"
#include "game/pong_lerp_queue.hpp"
#include "graphics/d3d_device.hpp"
#include "graphics/grc_effect.hpp"
#include "graphics/grc_immediate.hpp"
#include "graphics/grc_sprite.hpp"
#include "graphics/grc_state.hpp"
#include "physics/ph_spatial_math.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/data/dat_parser.hpp"

#include <cmath>

using namespace pongGuest;

extern void*    g_pHudOverlay;                     // @ 0x825EBAA0  the current cameraViewport
extern void*    g_pCharDataMgr;                    // @ 0x8271A2E4
extern void*    g_activeBallNodePtr;               // @ 0x82606570
extern uint32_t g_phFrameIndex;                    // @ 0x826065DC  the frame that is being filled
extern "C" uint32_t g_phFrameCounter;              // @ 0x825C4898  the frame that is being drawn
extern "C" const float g_identityMatrix[16];       // @ 0x825CB800

extern uint32_t g_messageSinkCount;                // @ 0x825F3864
extern void*    g_messageSinks[256];               // @ 0x825F3868
extern uint32_t g_messageSinkGroups[256];          // @ 0x825F3968
extern uint8_t  g_messageSinkTargets[64];          // @ 0x825F3A68

extern float gdSpin_GetRevolutions(const void* settings, uint32_t direction, int32_t swingType, bool isServe);    // @ 0x8220E1B0
extern void  Matrix_FromAxisAngle(phMat44* matrix, const float* axis, float angle);     // @ 0x820C3DA0
extern "C" uint32_t* util_PackColorRGBA(uint32_t* outColor, const float* rgba);         // @ 0x8223F840
extern "C" void nop_8240E6D0(const char* format, ...);                                  // @ 0x8240E6D0

fxBallSpinDataMgr* g_ballSpinLooks     = nullptr;    // @ 0x8271A7F8
grcTexture*        g_pBallTrailTexture = nullptr;    // @ 0x82606694

namespace {

constexpr float kFullTurn     = 6.2831855f;    // @ 0x8202C02C
constexpr float kTooLargeSq   = 1000000.0f;    // @ 0x82079C9C
constexpr int   kArcPoints    = 31;            // pictures in an arc
constexpr float kPointSize    = 0.002f;        // @ 0x82079E28
constexpr float kPointGrowth  = 0.008f;        // @ 0x8207A3A4
alignas(16) constexpr float kWorldUp[4] = {0.0f, 1.0f, 0.0f, 0.0f};    // @ 0x825CB7A0

const char* const kColorNames[kSpinDirectionCount] = {    // @ 0x825C2DD0
    "topspin", "topleftspin", "leftspin", "backleftspin", "backspin", "backrightspin", "rightspin", "toprightspin", "nospin"};
const char* const kLookNames[fxBallSpinDataMgr::kLookCount][3] = {    // @ 0x825C2DF8
    {"spin_lines_a", "spin_tex_a", "spin_wisp_a"},
    {"spin_lines_b", "spin_tex_b", "spin_wisp_b"},
    {"spin_lines_c", "spin_tex_c", "spin_wisp_c"}};

pongBallInstance* Ball() {
    return ReadGuestPtr<pongBallInstance>(GuestPtr<void>(g_gameBallStatePtr), 0);
}

const gdBallPredictData* BallPrediction() {
    return ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14);
}

/** Angular speed of a ball with the full spin of the last shot. */
float FullSpin() {
    const pongBallHitData* const shot = ShotEntry(g_currentInputSlot);
    const bool isServe = (shot->m_flags & 0x1000) != 0;
    return gdSpin_GetRevolutions(ReadGuestPtr<void>(g_pCharDataMgr, 0x14), shot->GetSpinDirection(),
                                 shot->m_swingType, isServe) * kFullTurn;
}

float Dot(const vec3& a, const vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

phMat44* AsMatrix(vec3* rows) {
    return reinterpret_cast<phMat44*>(rows);
}

/** origin + direction * distance */
vec3 PointOn(const vec3& origin, const vec3& direction, float distance) {
    return {direction.x * distance + origin.x, direction.y * distance + origin.y, direction.z * distance + origin.z, 0.0f};
}

/** Turns the axes of a matrix around a direction. */
void Turn(vec3* rows, const vec3& axis, float angle) {
    alignas(16) phMat44 rotation;
    Matrix_FromAxisAngle(&rotation, &axis.x, angle);
    Matrix_MultiplyColumns(AsMatrix(rows), &rotation);
}

void SetIdentity(vec3 (&rows)[4]) {
    for (int row = 0; row < 3; ++row) {    // the fourth components are not set
        rows[row].x = row == 0 ? 1.0f : 0.0f;
        rows[row].y = row == 1 ? 1.0f : 0.0f;
        rows[row].z = row == 2 ? 1.0f : 0.0f;
    }
    rows[3] = {};
}

}  // namespace

// ── Tuning ──────────────────────────────────────────────────────────────────

/** fxBallSpinData::RegisterFields @ 0x82388100 | size: 0xC0 (was util_8100) */
void fxBallSpinData::RegisterFields(rage::datParser* parser) {
    parser->AddValue(6, "Radius", &m_radius);
    for (int i = 0; i < kSpinDirectionCount; ++i)
        parser->AddValue(9, kColorNames[i], m_colors[i]);
    parser->AddValue(1, "AxisSpin", &m_axisSpin);
    parser->AddValue(6, "MinTopspin", &m_minTopspin);
}

/** fxBallSpinData::GetDirection @ 0x823881C0 | size: 0x118 (was fxBallSpinTex_81C0_wrh) */
int fxBallSpinData::GetDirection(const vec3* angularVelocity, const vec3* velocity) const {
    const float travel  = velocity->z > 0.0f ? 1.0f : -1.0f;
    const float topspin = angularVelocity->x * travel;
    const bool  isSeenFromBehind = static_cast<const ActiveCamera*>(static_cast<const void*>(g_pMatchConfig))->m_unk05
                                   != (travel < 0.0f);
    const float sidespin = isSeenFromBehind ? angularVelocity->y : -angularVelocity->y;

    int direction;
    if (topspin > 0.0f)
        direction = sidespin < 0.0f ? kSpinTopLeft : sidespin > 0.0f ? kSpinTopRight : kSpinTop;
    else if (topspin < 0.0f)
        direction = sidespin < 0.0f ? kSpinBackLeft : sidespin > 0.0f ? kSpinBackRight : kSpinBack;
    else
        direction = sidespin < 0.0f ? kSpinLeft : sidespin > 0.0f ? kSpinRight : kSpinNone;
    return m_hasFixedDirection ? m_fixedDirection : direction;
}

/** fxBallSpinData::fxBallSpinData @ 0x823882D8 | size: 0x130 (was cmOperatorCtor_82D8_wrh) */
fxBallSpinData::fxBallSpinData()
    : m_axisSpin(0), m_radius(0.05f), m_minTopspin(0.0f), m_hasFixedDirection(0), m_fixedDirection(kSpinTop),
      m_maxAngVel(15.707964f), m_arcCount(1), m_lineSpread(0.01f), m_primaryAngle(1.5707964f), m_radMin(0.2f),
      m_radMax(0.2f), m_spawnRate(0.1f), m_lifeTime(0.5f), m_lineCount(3), m_secondaryAngle(6.2831855f) {
    for (float (&color)[4] : m_colors) {
        color[0] = 0.0f;
        color[1] = 0.5f;
        color[2] = 1.0f;
        color[3] = 1.0f;
    }
}

/** fxBallSpinLineData::RegisterFields @ 0x82388408 | size: 0xF8 */
void fxBallSpinLineData::RegisterFields(rage::datParser* parser) {
    fxBallSpinData::RegisterFields(parser);
    parser->AddValue(6, "MaxAngVel", &m_maxAngVel);
    parser->AddValue(5, "NumArcs", &m_arcCount);
    parser->AddValue(5, "NumLines", &m_lineCount);
    parser->AddValue(6, "LineSpread", &m_lineSpread);
    parser->AddValue(6, "PrimaryAngle", &m_primaryAngle);
    parser->AddValue(6, "SecondaryAngle", &m_secondaryAngle);
}

/** fxBallSpinTexData::RegisterFields @ 0x82388500 | size: 0xB8 */
void fxBallSpinTexData::RegisterFields(rage::datParser* parser) {
    fxBallSpinData::RegisterFields(parser);
    parser->AddValue(6, "MaxAngVel", &m_maxAngVel);
    parser->AddValue(5, "NumArcs", &m_arcCount);
    parser->AddValue(6, "LineSpread", &m_lineSpread);
    parser->AddValue(6, "PrimaryAngle", &m_primaryAngle);
}

/** fxBallSpinWispData::RegisterFields @ 0x823885B8 | size: 0xB8 */
void fxBallSpinWispData::RegisterFields(rage::datParser* parser) {
    fxBallSpinData::RegisterFields(parser);
    parser->AddValue(6, "m_radMin", &m_radMin);
    parser->AddValue(6, "m_radMax", &m_radMax);
    parser->AddValue(6, "m_spawnRate", &m_spawnRate);
    parser->AddValue(6, "m_lifeTime", &m_lifeTime);
}

/** fxBallSpinDataMgr::fxBallSpinDataMgr @ 0x82388670 | size: 0x118 (was cmOperatorCtor_8670_w) — m_lookCount is not set. */
fxBallSpinDataMgr::fxBallSpinDataMgr() {
    for (Look& look : m_looks) {
        look.m_pLines   = new fxBallSpinLineData;
        look.m_pTexture = new fxBallSpinTexData;
        look.m_pWisps   = new fxBallSpinWispData;
    }
    m_currentLook = 1;
}

/** fxBallSpinDataMgr::~fxBallSpinDataMgr @ 0x823887D8 | size: 0x60. The original also calls no destructor of the data. */
fxBallSpinDataMgr::~fxBallSpinDataMgr() {
    for (Look& look : m_looks) {
        ::operator delete(look.m_pLines);
        ::operator delete(look.m_pTexture);
        ::operator delete(look.m_pWisps);
    }
}

/** fxBallSpinDataMgr::LoadTuning @ 0x82388838 | size: 0x140 (was pongHairData_8838_g) */
void fxBallSpinDataMgr::LoadTuning() {
    rage::datParser parser("BallSpinData");
    if (rage::datParser* const indicators = parser.AddParser("spindicators"))
        indicators->AddValue(5, "Number", &m_lookCount);
    // The first pass tells how many looks there are.
    if (!parser.Load("ballspin", "fx"))
        nop_8240E6D0("Cannot load ball spin tuning file ballspin.fx!");
    for (int i = 0; i < m_lookCount; ++i) {
        fxBallSpinData* const parts[] = {m_looks[i].m_pLines, m_looks[i].m_pTexture, m_looks[i].m_pWisps};
        for (int part = 0; part < 3; ++part)
            parts[part]->RegisterFields(parser.AddParser(kLookNames[i][part]));
    }
    if (!parser.Load("ballspin", "fx"))
        nop_8240E6D0("Cannot load ball spin tuning file ballspin.fx!");
}

// ── fxBallSpin ──────────────────────────────────────────────────────────────

/** fxBallSpin::Init @ 0x82388978 | size: 0x88 */
void fxBallSpin::Init() {
    m_pData = nullptr;
    Reset();
    g_messageSinkTargets[g_messageSinkCount] = 0x80;
    g_messageSinks[g_messageSinkCount]       = static_cast<pongMessageSink*>(this);
    g_messageSinkGroups[g_messageSinkCount]  = 2;
    ++g_messageSinkCount;
}

/** fxBallSpin::Reset @ 0x82388A00 | size: 0x88 */
void fxBallSpin::Reset() {
    Clear();
}

/** fxBallSpin::SetData @ 0x82280898 | size: 0x8 */
void fxBallSpin::SetData(const fxBallSpinData* data) {
    m_pData = data;
}

/** fxBallSpin::OnMessage @ 0x82388A88 | size: 0xE8 — shows the spin during a serve and hides it after the point. */
void fxBallSpin::OnMessage(const pongMessage* message) {
    switch (message->m_id) {
    case msgGame::kServeLet:
    case msgGame::kPointScoredA:
    case msgGame::kPointScoredB:
        m_isShown[g_phFrameIndex] = false;
        break;
    case msgGame::kReadyServeA:
    case msgGame::kReadyServeB:
        m_isShown[g_phFrameIndex] = true;
        break;
    case msgGame::kServeToss:
        Reset();
        break;
    }
}

/** fxBallSpin::OnAdded @ 0x82388B70 | size: 0xE8 — copies what is needed to draw the frame. */
void fxBallSpin::OnAdded() {
    const uint32_t frame = g_phFrameIndex;
    m_isShown[frame] = true;
    if (lbl_825C5EC8[CHEAT_NO_BALL_SPIN].m_bEntered)
        m_isShown[frame] = false;
    if (const pongBallInstance* const ball = Ball()) {
        for (int row = 0; row < 4; ++row)
            m_frameMatrices[frame][row] = (&FieldAt<vec3>(ball, 0x10))[row];
    }
    m_frameFade[frame]              = m_fade;
    m_unkD0[frame]                  = BallPrediction()->m_initialAngularVelocity;
    m_frameAngularVelocities[frame] = BallPrediction()->m_initialAngularVelocity;
    m_frameVelocities[frame]        = BallPrediction()->m_initialVelocity;
}

// ── fxBallSpinTex ───────────────────────────────────────────────────────────

/** fxBallSpinTex::Reset @ 0x82388C58 | size: 0x118 */
void fxBallSpinTex::Reset() {
    fxBallSpin::Reset();
    SetIdentity(m_orbitMatrices[0]);
    SetIdentity(m_orbitMatrices[1]);
    m_orbitAngle = 0.0f;
    m_spinAmount = 0.0f;
    m_lineCount  = 0;
}

/**
 * fxBallSpinTex::Update @ 0x82388D70 | size: 0x4D8
 *
 * Finds the axis of the arcs and turns them. The messages call the class
 * fxBallSpinLines.
 */
void fxBallSpinTex::Update() {
    const pongBallInstance* const ball = Ball();
    if (ball == nullptr)
        return;
    const pongBallHitData* const shot = ShotEntry(g_currentInputSlot);
    const float fullSpin = FullSpin();
    if (fullSpin <= 0.0f)
        return;

    vec3 spin = BallPrediction()->m_initialAngularVelocity;
    if (!(Dot(spin, spin) < kTooLargeSq))
        nop_8240E6D0("fxBallSpinLines::Update() - initialAngVel is bad");
    if (m_pData->m_minTopspin > 0.1f && !m_pData->m_axisSpin) {
        if (spin.y > 0.0f)
            spin.x = m_pData->m_minTopspin + spin.x;
        else if (spin.y < 0.0f)
            spin.x = spin.x - m_pData->m_minTopspin;
    }
    spin.x = -spin.x;
    spin.y = -spin.y;
    const float spinSq = Dot(spin, spin);
    m_spinAmount = spinSq / (fullSpin * fullSpin);
    if (m_spinAmount > 1.0f)
        m_spinAmount = 1.0f;

    if (spinSq <= 0.000001f) {
        Reset();
    } else {
        const vec3& shotAxis = shot->m_spinAxis;
        if (shotAxis.x < 0.0f)
            spin.y *= -1.0f;
        const vec3 ballPosition = FieldAt<vec3>(ball, 0x40);
        const vec3 position = {spin.x + ballPosition.x, spin.y + ballPosition.y, spin.z + ballPosition.z,
                               spin._pad + ballPosition._pad};
        if (!(Dot(ballPosition, ballPosition) < kTooLargeSq))
            nop_8240E6D0("fxBallSpinLines::Update() - ballPos is bad");
        if (!(Dot(position, position) < kTooLargeSq))
            nop_8240E6D0("fxBallSpinLines::Update() - pos is bad");

        vec3 (&orbit)[4] = m_orbitMatrices[g_phFrameIndex];
        orbit[3] = ballPosition;
        alignas(16) const vec3 direction = {position.x - orbit[3].x, position.y - orbit[3].y, position.z - orbit[3].z,
                                            position._pad - orbit[3]._pad};
        Matrix_LookAlong(&orbit[0].x, &direction.x, kWorldUp);
        if (!(Dot(orbit[2], orbit[2]) < 1.5f))    // @ 0x825C9C8C
            nop_8240E6D0("fxBallSpinLines::Update() - m_OrbitMtx.c is bad");

        // Backwards if there is more sidespin than backspin.
        const bool isReversed = shotAxis.x < 0.0f && (shotAxis.y > -shotAxis.x || -shotAxis.y > -shotAxis.x);
        const float speed = m_pData->m_maxAngVel * m_spinAmount;
        m_orbitAngle = __builtin_fmaf(isReversed ? -speed : speed, g_cm_frameTime, m_orbitAngle);
        while (m_orbitAngle >= kFullTurn)
            m_orbitAngle -= kFullTurn;
        Turn(orbit, orbit[2], m_orbitAngle);
        m_lineCount = m_pData->m_lineCount;
    }

    // The original tests the address of m_isShown here, not its values, so this never fades out.
    m_fade += g_cm_frameTime * 3.0f;    // @ 0x825C2EA0
    m_fade = rage::cmSaturate(m_fade);
}

/** fxBallSpinTex::Draw @ 0x82389248 | size: 0x4F8 */
void fxBallSpinTex::Draw(int bucket) {
    grcState_Reset();
    const uint32_t frame = g_phFrameCounter;
    if (!m_isShown[frame] || m_frameFade[frame] <= 0.01f || bucket == 3 || Ball() == nullptr)
        return;
    if (FullSpin() <= 0.0f || m_pData->m_arcCount <= 0)
        return;
    const vec3 velocity = m_frameVelocities[frame];
    const vec3 spin     = m_frameAngularVelocities[frame];
    if (__builtin_fmaf(velocity.z, velocity.z, velocity.x * velocity.x) < 1.0f)    // flies straight up or down
        return;

    const pongBallInstance* const ball = Ball();
    const float ballRadius =
        ball != nullptr ? FieldAt<float>(ReadGuestPtr<void>(ReadGuestPtr<void>(ball, 0x04), 0x0C), 0x08) : 0.0f;
    m_orbitMatrices[frame][3] = m_frameMatrices[frame][3];
    cameraViewport* const viewport = static_cast<cameraViewport*>(g_pHudOverlay);
    const auto& identity = reinterpret_cast<const rage::cmMatrix34&>(g_identityMatrix);
    viewport->SetWorldMatrix(identity, identity);

    const float radius   = __builtin_fmaf(m_spinAmount, 0.6667f, 0.3333f) * (m_pData->m_radius + ballRadius);
    const float stepAngle = m_pData->m_primaryAngle * (1.0f / 30.0f);
    const float arcAngle = kFullTurn / static_cast<float>(m_pData->m_arcCount);
    float color[4];
    const int direction = m_pData->GetDirection(&spin, &velocity);
    for (int i = 0; i < 4; ++i)
        color[i] = m_pData->m_colors[direction][i];
    const float power = pongShot_GetSpinPower(&spin, &velocity);
    color[3] = power * power * static_cast<const gmBallNode*>(g_activeBallNodePtr)->m_fadeValue * m_spinAmount *
               color[3] * m_frameFade[frame];
    viewport->SetWorldMatrix(identity, identity);

    grcSetState(0, 0);
    grcSetState(grcsAlphaBlend, 1);
    grcSetState(7, 0);
    grcSetState(grcsBlendSet, grcbsAdd);
    grcState_FlushIfNeeded();
    g_grcSpriteFrames = g_grcGridFrames[0];
    grcBindTexture(g_pBallTrailTexture);
    for (int arc = 0; arc < m_pData->m_arcCount; ++arc) {
        alignas(16) vec3 matrix[4];
        for (int row = 0; row < 4; ++row)
            matrix[row] = m_orbitMatrices[frame][row];
        Turn(matrix, matrix[2], static_cast<float>(arc) * arcAngle);
        grcBegin(grcdmQuads, 4 * kArcPoints);
        for (int i = 0; i < kArcPoints; ++i) {
            const vec3 point = PointOn(matrix[3], matrix[1], radius);
            const float size = __builtin_fmaf(static_cast<float>(i) * (1.0f / 30.0f), kPointGrowth, kPointSize);
            uint32_t packedColor;
            util_PackColorRGBA(&packedColor, color);
            grcSprite_Draw(0, 0.0f, point.x, point.y, point.z, size, size, packedColor);
            Turn(matrix, matrix[2], stepAngle);
        }
        grcEnd();
    }
    g_pD3DDevice->SetRenderState(D3DRS_ALPHATOMASKENABLE, 0);
    pongDrawBucket_SetDefaultSamplerStates();
}

/** fxBallSpinTex::DrawArc @ 0x82389740 | size: 0x210. What is below the ball is not drawn. */
void fxBallSpinTex::DrawArc(const phMat44* matrix, const vec3* axis, const float* color, float radius) const {
    const vec3* const rows = reinterpret_cast<const vec3*>(matrix);
    grcBegin(grcdmQuads, 4 * kArcPoints);
    for (int i = 0; i < kArcPoints; ++i) {
        const float place = static_cast<float>(i - kArcPoints / 2) * (1.0f / 15.0f);    // -1 to 1
        alignas(16) phMat44 rotation;
        Matrix_FromAxisAngle(&rotation, &axis->x, place * 1.75f);    // @ 0x825C9D60
        const vec3& middle = rows[1];
        const phVec4 (&turn)[4] = rotation.row;
        const vec3 direction = {middle.x * turn[0].x + middle.y * turn[1].x + middle.z * turn[2].x,
                                middle.x * turn[0].y + middle.y * turn[1].y + middle.z * turn[2].y,
                                middle.x * turn[0].z + middle.y * turn[1].z + middle.z * turn[2].z, 0.0f};
        const vec3 point = PointOn(rows[3], direction, radius);
        float pointColor[4] = {color[0], color[1], color[2], color[3]};
        if (point.z < m_frameMatrices[g_phFrameCounter][3].z)
            pointColor[3] *= 0.0f;
        const float size = __builtin_fmaf(1.0f - std::fabs(place), kPointGrowth, kPointSize);
        uint32_t packedColor;
        util_PackColorRGBA(&packedColor, pointColor);
        grcSprite_Draw(0, 0.0f, point.x, point.y, point.z, size, size, packedColor);
    }
    grcEnd();
}
