/**
 * lvl_table.cpp — the table with its net
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "lvl_table.hpp"

#include <algorithm>
#include <cmath>

#include "anim/clip_player.hpp"
#include "game/match/match_timing.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/ball/pong_ball_internal.hpp"
#include "game/camera/replay_data.hpp"
#include "game/data/gd_net_data.hpp"
#include "game/player/pong_player_internal.hpp"
#include "game/pong_lerp_queue.hpp"
#include "game/pong_shell.hpp"
#include "game/screen_capture.hpp"
#include "game/table_dims.hpp"
#include "graphics/grc_state.hpp"
#include "physics/environment_cloth.hpp"
#include "physics/ph_archetype.hpp"
#include "physics/ph_update_object.hpp"
#include "physics/ph_world.hpp"
#include "platform/host_frame_time.hpp"
#include "platform/platform.h"
#include "rage/data/resource_map.hpp"
#include "rage/rage_allocator.h"
#include "rage/math/refined_estimate.hpp"
#include "rage/math/rounded_product.hpp"
#include "rage/math/scaled_sum.hpp"
#include "rage/rmcore/rmc_drawable.hpp"
#include "rage/time_manager.hpp"


bool g_wasNetHit = false;                           // @ 0x8271A7F4  a hit was recorded that no replay has shown yet

vec3 g_lastNetHitVelocity = {};  // @ 0x82619D00  velocity of the last hit on the net; only written


namespace {

constexpr int      kNetBucket = 6;                      // of the drawable
constexpr float    kPi        = 3.14159274f;            // @ 0x82079B30

gdReplayMgr& Replay() {
    return *g_pReplayMgr;
}

const pongShell& Shell() {
    return *g_pShell;
}

bool IsReplayPlaying() {
    return Replay().m_state == gdReplayMgr::kPlaying;
}

const pongTableDims& Table() {
    return *g_pTableDims;
}

/** The ball that is in play, or null. */
pongBallInstance* GetBall() {
    return *g_gameBallStatePtr;
}

float GetRadius(const pongBallInstance& ball) {
    return ball.Bound()->m_radiusAboutCentroid;
}

const phMat44& GetMatrix(const pongBallInstance& ball) {
    return ball.m_matrix;
}

phVec4 ToVector(const vec3& v) {
    return {v.x, v.y, v.z, v.w};
}

FXLConstant ToConstant(const phVec4& v) {
    return {{v.x, v.y, v.z, v.w}};
}

/** The next sample of the predicted path, or null if there is no path. */
const gdBallPredictSample* GetPredictedSample() {
    const auto& path = g_pBallPredictManager->GetCorrectedPath()->m_queue.m_ring;
    return path.m_count > 0 ? &path.At(1) : nullptr;
}

/** Where the ball is in the replay or on its predicted path. */
phVec4 GetBallPosition(const pongBallInstance& ball) {
    if (IsReplayPlaying()) {
        return ToVector(Replay().m_ball.m_sample.m_position);
    }
    const gdBallPredictSample* const sample = GetPredictedSample();
    return sample != nullptr ? ToVector(sample->m_position) : ::GetMatrix(ball).row[3];
}

/** In a replay the result has the opposite direction. */
phVec4 GetBallVelocity() {
    if (!IsReplayPlaying()) {
        const gdBallPredictSample* const sample = GetPredictedSample();
        return sample != nullptr ? ToVector(sample->m_velocity) : phVec4{};
    }
    constexpr float kSamplesPerSecond = 59.9880028f;    // @ 0x8207A388
    gdReplayMgr& replay = Replay();
    if (replay.FindBallSample() <= 1) {
        return {};
    }
    const int32_t index = replay.FindBallSample();
    const auto& points = replay.m_ball.m_ring;
    return (ToVector(points.At(index - 1).m_position) - ToVector(points.At(index).m_position)) * kSamplesPerSecond;
}

float Reciprocal(float value) {
    return std::fabs(1.0f / value);
}

/** 0 for NaN. */
float Clamp01(float value) {
    if (!(value >= 0.0f)) {
        return 0.0f;
    }
    return value <= 1.0f ? value : 1.0f;
}

void DeleteObject(uint32_t object) {
    if (object != 0) {
        phGuestVCall<0, void, uint32_t>(phGuestPtr(object), 1);
    }
}

void PlaceCloth(uint32_t& cloth, const rage::ResourceMap& map) {
    rage::Relocate(cloth, map);
    if (cloth != 0) {
        environmentCloth_PlaceResource(phGuestPtr(cloth));
    }
}

}  // namespace

// ── Creation ────────────────────────────────────────────────────────────────

/** lvlTable::lvlTable @ 0x82243A68 | size: 0x2E0 */
lvlTable::lvlTable(const rage::ResourceMap& map)
    : sgPhysicalObject(map), m_hitPosition(m_hitPosition), m_hitVelocity(m_hitVelocity), m_strength(m_strength),
      m_timeSinceHit(m_timeSinceHit), m_reserved(m_reserved), m_netPenetrationVar(m_netPenetrationVar),
      m_netCenterPointVar(m_netCenterPointVar), m_netImpactVecVar(m_netImpactVecVar), m_netImpactPointVar(m_netImpactPointVar), m_netUpperLeftVar(m_netUpperLeftVar),
      m_netLowerRightVar(m_netLowerRightVar), m_posImpactRangeVar(m_posImpactRangeVar),
      m_negImpactRangeVar(m_negImpactRangeVar), m_netSizeVar(m_netSizeVar), m_netConstraintsVar(m_netConstraintsVar),
      m_penetration(m_penetration), m_wasHit(m_wasHit), m_pCloths{m_pCloths[0], m_pCloths[1], m_pCloths[2]},
      m_usesClothNet(m_usesClothNet), m_instances(m_instances), m_colliders(m_colliders),
      m_pSphereCollider(m_pSphereCollider), m_pSphereInstance(m_pSphereInstance), m_pSphereBound(m_pSphereBound),
      m_pSphereArchetype(m_pSphereArchetype) {
    rage::Relocate(m_instances.m_pElements, map);
    rage::Relocate(m_colliders.m_pElements, map);
    for (uint32_t& cloth : m_pCloths) {
        PlaceCloth(cloth, map);
    }
    rage::Relocate(m_pSphereCollider, map);
    if (m_pSphereCollider != 0) {
        new (phGuestPtr(m_pSphereCollider)) rage::phCollider(map);
    }
    rage::Relocate(m_pSphereInstance, map);
    if (m_pSphereInstance != 0) {
        new (phGuestPtr(m_pSphereInstance)) rage::phInst(map);
    }
    rage::Relocate(m_pSphereBound, map);
    if (m_pSphereBound != 0) {
        new (phGuestPtr(m_pSphereBound)) phBoundSphere(map);
    }
    rage::phArchetype_PlacePointer(map, m_pSphereArchetype);

    *phGuestPtr<uint32_t>(m_colliders.m_pElements) = m_pSphereCollider;
    *phGuestPtr<uint32_t>(m_instances.m_pElements) = m_pSphereInstance;
    if (m_pSphereArchetype != 0 && m_pSphereInstance != 0 && m_pSphereCollider != 0) {
        rage::phArchetype* const archetype = phGuestPtr<rage::phArchetype>(m_pSphereArchetype);
        archetype->SetBound(phGuestPtr<phBound>(m_pSphereBound));
        phGuestPtr<rage::phInst>(m_pSphereInstance)->SetArchetype(archetype);
        auto* const collider = phGuestPtr<rage::phCollider>(m_pSphereCollider);
        collider->m_pInstance = m_pSphereInstance;
        collider->ResetFromInstance();
    }
}

/** lvlTable::FindShaderVars @ 0x82243580 | size: 0x164 */
void lvlTable::FindShaderVars() {
    auto* const archetype = rage::phInst_GetArchetype(phGuestPtr(m_pInstance));
    archetype->m_typeFlags    = 16;
    archetype->m_includeFlags = 2;

    grmShaderGroup& shaders = *phGuestPtr<rmcDrawable>(phGuestPtr<phDemoObject>(m_pObject)->m_pDrawable)->m_pShaders;
    m_netPenetrationVar   = shaders.LookupVar("netPenetration");
    m_netCenterPointVar        = shaders.LookupVar("netCenterPoint");
    m_netImpactVecVar  = shaders.LookupVar("netImpactVec");
    m_netImpactPointVar   = shaders.LookupVar("netImpactPoint");
    m_netUpperLeftVar     = shaders.LookupVar("netUpperLeft");
    m_netLowerRightVar    = shaders.LookupVar("netLowerRight");
    m_posImpactRangeVar = shaders.LookupVar("posImpactRange");
    m_negImpactRangeVar = shaders.LookupVar("negImpactRange");
    m_netSizeVar          = shaders.LookupVar("netSize");
    m_netConstraintsVar   = shaders.LookupVar("netConstraints");
}

/** lvlTable::~lvlTable @ 0x82242050 | size: 0x150 */
lvlTable::~lvlTable() {
    delete phGuestPtr<rage::phArchetype>(m_pSphereArchetype);
    delete phGuestPtr<rage::phInst>(m_pSphereInstance);
    delete phGuestPtr<rage::phCollider>(m_pSphereCollider);
    delete phGuestPtr<phBound>(m_pSphereBound);
    DeleteObject(m_pCloths[2]);
    DeleteObject(m_pCloths[1]);
    DeleteObject(m_pCloths[0]);
    if (m_colliders.m_capacity != 0) {
        rage_free(phGuestPtr(m_colliders.m_pElements));
    }
    if (m_instances.m_capacity != 0) {
        rage_free(phGuestPtr(m_instances.m_pElements));
    }
}

// ── Movement ────────────────────────────────────────────────────────────────

/**
 * lvlTable::HitNet @ 0x822436E8 | size: 0x37C
 *
 * The movement is weaker near the edges of the net, and it does not start while
 * there is still more than a quarter of an earlier one. The replay gets two
 * samples, so that it does not blend the start with what was before.
 */
void lvlTable::HitNet(float timeUntilHit, const vec3& position, const vec3& velocity) {
    constexpr float kShortestTime = 0.0002f;            // @ 0x82079B70, negated @ 0x82079F98
    if (timeUntilHit < kShortestTime && timeUntilHit > -kShortestTime) {
        timeUntilHit = timeUntilHit < 0.0f ? -kShortestTime : kShortestTime;
    }
    const gdNetData& net = *Table().m_pNet;
    if (m_strength > net.m_netInitialImpact * 0.25f) {     // @ 0x825C8080
        return;
    }
    g_lastNetHitVelocity = velocity;
    m_hitPosition = ToVector(position);
    m_hitVelocity = ToVector(velocity);
    m_hitVelocity.x *= net.m_netInitialDampVector.x;
    m_hitVelocity.y *= net.m_netInitialDampVector.y;
    m_hitVelocity.z *= net.m_netInitialDampVector.z;

    // Everything below is relative to the middle of the net.
    const float middleX = (net.m_netLowerRight.x + net.m_netUpperLeft.x) * 0.5f;
    const float middleY = (net.m_netUpperLeft.y + net.m_netLowerRight.y) * 0.5f;
    const float highX = net.m_netUpperLeft.x - middleX, highY = net.m_netUpperLeft.y - middleY;
    const float lowX  = net.m_netLowerRight.x - middleX, lowY = net.m_netLowerRight.y - middleY;
    const float x = position.x - middleX, y = position.y - middleY;

    const float slopeX = std::fabs(net.m_netLooseSize[0] / ((highX - lowX) * 0.5f));
    const float slopeY = std::fabs(net.m_netLooseSize[1] / ((highY - lowY) * 0.5f));
    float fade = Clamp01((net.m_netConstraints[0] + highX - x) * slopeX);
    fade *= Clamp01(-((lowX - net.m_netConstraints[2] - x) * slopeX));
    fade *= Clamp01((net.m_netConstraints[1] + highY - y) * slopeY);
    fade *= Clamp01(-((lowY - net.m_netConstraints[3] - y) * slopeY));
    m_hitVelocity = m_hitVelocity * fade;

    const float hitTime = GetMatchTiming()->m_lastTime + timeUntilHit;
    const float before  = -std::fma(timeUntilHit, g_blendCurveOffset, -hitTime);
    m_timeSinceHit = 0.0f;
    const replayNetSample firstSample = {before, m_strength, 0.0f};
    if (Replay().m_state == gdReplayMgr::kRecording) {
        Replay().RecordNetSample(&firstSample);
    }
    m_strength = net.m_netInitialImpact;
    const float after = std::fma(timeUntilHit, 0.005f, before);     // @ 0x8202D17C
    const replayNetSample secondSample = {after, m_strength, m_timeSinceHit};
    if (Replay().m_state == gdReplayMgr::kRecording) {
        Replay().RecordNetSample(&secondSample);
    }
    m_penetration = 0.0f;
    m_wasHit      = 1;
}

/** lvlTable::Update @ 0x822421A0 | size: 0x1100 */
void lvlTable::Update() {
    constexpr float kMaxBallSpeed = 8.0f;               // @ 0x8202C518

    const float timeStep =
        IsReplayPlaying() ? hostFrameTime_PerPicture(gdReplayMgr_GetPlaybackSpeed(&Replay()) / Shell().m_fRefreshRate)
                          : g_timeManager.m_frameTime;
    m_timeSinceHit += timeStep;
    if (!Shell().m_bPaused && !g_pScreenCaptureMgr->m_captures[0].m_bActive) {
        UpdateStrength(timeStep);
    }
    if (m_netPenetrationVar == -1) {
        return;
    }
    SetShaderVars(timeStep);

    // The spheres that push the cloths grow with the speed of the ball.
    const phVec4 ballVelocity = GetBallVelocity();
    const float speed =
        rage::RefinedLength(phSumProducts(ballVelocity, ballVelocity.x, ballVelocity.y, ballVelocity.z));
    const float ballSpeed = speed >= kMaxBallSpeed ? kMaxBallSpeed : speed;
    for (int i = 0; i < CLOTH_COUNT; ++i) {
        if (m_pCloths[i] == 0 || !m_usesClothNet) {
            continue;
        }
        pongBallInstance* const ball = GetBall();
        if (ball == nullptr) {
            return;
        }
        if (i == 0) {
            UpdateBentCloth(*ball, ballSpeed, timeStep);
        } else {
            UpdateFreeCloth(i, *ball, ballVelocity, ballSpeed, timeStep);
        }
    }
}

/** Lets the movement fade, records it, and takes it from the replay that is shown. */
void lvlTable::UpdateStrength(float timeStep) {
    constexpr float kShortTime = 0.001f;                // @ 0x8202D168

    const gdNetData& net = *Table().m_pNet;
    gdReplayMgr& replay = Replay();
    if (m_strength < 0.0f) {
        m_strength     = 0.0f;
        m_timeSinceHit = 0.0f;
    }
    if (m_strength > 0.0f) {
        const float rate = net.m_netDampening + m_strength;
        m_strength -= rate * rate * timeStep;
    }
    if (replay.m_state == gdReplayMgr::kRecording && m_strength != net.m_netInitialImpact &&
        hostFrameTime_GetStepCount() != 0) {
        replayNetSample sample;
        sample.m_strength = m_strength;
        sample.m_timeSinceHit = m_timeSinceHit;
        sample.m_time     = GetMatchTiming()->m_lastTime;
        if (replay.HasSamples()) {
            const float earliest = replay.GetEndTime() + kShortTime;
            sample.m_time = sample.m_time >= earliest ? sample.m_time : earliest;
        }
        replay.RecordNetSample(&sample);
        if (m_strength != 0.0f) {
            g_wasNetHit = true;
        }
    }
    if (replay.m_state == gdReplayMgr::kPlaying) {
        m_timeSinceHit = replay.m_net.m_sample.m_timeSinceHit;
        m_strength     = replay.m_net.m_sample.m_strength;
        if (g_wasNetHit && m_strength > 0.0f) {
            m_timeSinceHit = 0.0f;
            g_wasNetHit    = false;
        }
    }
}

/** Tells the shader where the net is hit and how far it is pushed out. All positions are relative to its middle. */
void lvlTable::SetShaderVars(float timeStep) {
    const gdNetData& net = *Table().m_pNet;
    const phVec4 upperLeft  = ToVector(net.m_netUpperLeft);
    const phVec4 lowerRight = ToVector(net.m_netLowerRight);
    const phVec4 center = {
        (lowerRight.x + upperLeft.x) * 0.5f,
        (upperLeft.y + lowerRight.y) * 0.5f,
        upperLeft.z,
        0.0f,
    };
    const phVec4 upper = upperLeft - center;
    const phVec4 lower = lowerRight - center;

    // The point of the hit moves to the middle in time.
    phVec4 hit = m_hitPosition - center;
    hit.z = 0.0f;
    const float progress = net.m_netImpactTowardsCenterRate * m_timeSinceHit;
    hit = rage::AddScaled(hit, phVec4{} - hit, progress > 1.0f ? 1.0f : progress);

    const float size[2]  = {upper.x - lower.x, upper.y - lower.y};
    const float halfX    = size[0] * 0.5f;
    const float halfY    = size[1] * 0.5f;
    const float positiveRange[2] = {Reciprocal(halfX - hit.x), Reciprocal(halfY - hit.y)};
    const float negativeRange[2] = {Reciprocal(halfX + hit.x), Reciprocal(halfY + hit.y)};
    const float swing = static_cast<float>(std::sin(static_cast<double>(net.m_netSwingFrequency * m_timeSinceHit * kPi)));
    m_penetration = m_strength * swing * 60.0f * 3.0f;

    grmShaderGroup& shaders = *phGuestPtr<rmcDrawable>(phGuestPtr<phDemoObject>(m_pObject)->m_pDrawable)->m_pShaders;
    shaders.SetVar(m_netPenetrationVar, m_penetration);
    shaders.SetVar(m_netCenterPointVar, ToConstant(center));
    shaders.SetVar(m_netImpactVecVar, ToConstant(m_hitVelocity * hostFrameTime_PerConsolePicture(timeStep)));
    shaders.SetVar(m_netImpactPointVar, ToConstant(hit));
    shaders.SetVar(m_netUpperLeftVar, ToConstant(upper));
    shaders.SetVar(m_netLowerRightVar, ToConstant(lower));
    shaders.SetVar(m_posImpactRangeVar, positiveRange);
    shaders.SetVar(m_negImpactRangeVar, negativeRange);
    shaders.SetVar(m_netSizeVar, size);
    shaders.SetVar(m_netConstraintsVar, reinterpret_cast<const FXLConstant&>(net.m_netConstraints));
}

phBoundSphere* lvlTable::SphereBound() const {
    const uint32_t instance = *phGuestPtr<const uint32_t>(m_instances.m_pElements);
    return static_cast<phBoundSphere*>(rage::phInst_GetBound(phGuestPtr(instance)));
}

void lvlTable::MoveSphere(const phMat44& matrix, const phMat44& lastMatrix) {
    auto* const collider = phGuestPtr<rage::phCollider>(*phGuestPtr<uint32_t>(m_colliders.m_pElements));
    collider->m_matrix     = matrix;
    collider->m_lastMatrix = lastMatrix;
}

void lvlTable::SetSphereRadius(float radius) {
    phBoundSphere* const sphere = SphereBound();
    sphere->m_radiusAboutCentroid = radius;
    sphere->m_radius              = phSplat(radius);
    sphere->CalculateExtents();
}

/** The cloth that swings like the net of the shader, and is also pushed by the ball. */
void lvlTable::UpdateBentCloth(pongBallInstance& ball, float ballSpeed, float timeStep) {
    constexpr float kHalfPi = 1.57079637f;              // @ 0x8202CFF0
    constexpr float kPart   = 0.55f;                    // @ 0x8207A37C  of the width; a little more than half

    const float radius = GetRadius(ball);
    phMat44 matrix = ::GetMatrix(ball);
    matrix.row[3] = GetBallPosition(ball);
    phGuestPtr<rage::phInst>(*phGuestPtr<uint32_t>(m_instances.m_pElements))->m_matrix = matrix;

    const float growth = rage::RoundedProduct(ballSpeed * 0.125f, 2.5f);
    const gmBallNode& node = *g_activeBallNodePtr;
    if (!(node.m_scale > 1.0f)) {
        SetSphereRadius((growth + 2.0f) * radius);
    }
    SphereBound()->SetUpdatesWorldSpace(true);
    matrix.row[3].y += (growth + 1.0f) * radius;
    MoveSphere(matrix, matrix);
    SphereBound()->UpdateWorldSpace(&matrix);

    rage::environmentCloth& part = *Cloth(0);
    void* const controller = phGuestPtr(part.m_pController);
    if (static_cast<rage::clothController*>(controller)->m_limitsDistance) {
        clothController_MoveFixedPoints(controller);
    }

    // Only the points that are not simulated: the edge that holds the cloth.
    rage::phVerletCloth& cloth = *part.Cloth();
    const gdNetData& net = *Table().m_pNet;
    const float centerX = (net.m_netLowerRight.x + net.m_netUpperLeft.x) * 0.5f;
    const float width   = (net.m_netUpperLeft.x - centerX) - (net.m_netLowerRight.x - centerX);
    const phVec4* const startPositions = phGuestPtr<const phVec4>(cloth.m_pStartPositions);
    phVec4* const positions     = phGuestPtr<phVec4>(cloth.m_pPositions);
    phVec4* const lastPositions = phGuestPtr<phVec4>(cloth.m_pLastPositions);
    for (int i = 0; i < cloth.m_firstFree; ++i) {
        const phVec4 start = startPositions[i];
        const float angle = std::fabs(1.0f - (start.x - centerX) / (width * kPart)) * kHalfPi;
        const float bend  = static_cast<float>(std::sin(static_cast<double>(angle)));
        const phVec4 position = start + phVec4{0.0f, 0.0f, bend * m_penetration * 0.001f, 0.0f};
        positions[i]     = position;
        lastPositions[i] = position;
    }

    // Slow motion has less effect on the cloth when the ball is far away.
    const float distance = std::fabs(GetBallPosition(ball).z);
    const float share    = distance >= 1.0f ? 1.0f : distance;
    cloth.Update((g_timeManager.m_realFrameTime - timeStep) * share + timeStep, &m_instances, &m_colliders);
    SetSphereRadius(radius);
    clothController_UpdateVertices(controller);
}

/** One of the cloths that only the ball moves. */
void lvlTable::UpdateFreeCloth(int index, pongBallInstance& ball, const phVec4& ballVelocity, float ballSpeed,
                               float timeStep) {
    const float radius = GetRadius(ball);
    const phMat44& matrix = ::GetMatrix(ball);
    phMat44 lastMatrix = matrix;
    lastMatrix.row[3] = rage::SubtractScaled(matrix.row[3], ballVelocity, g_timeManager.m_frameTime);
    phGuestPtr<rage::phInst>(*phGuestPtr<uint32_t>(m_instances.m_pElements))->m_matrix = matrix;
    MoveSphere(matrix, lastMatrix);
    SetSphereRadius((ballSpeed * 0.375f + 2.0f) * radius);
    SphereBound()->SetUpdatesWorldSpace(true);
    SphereBound()->UpdateWorldSpace(&matrix);

    rage::environmentCloth& part = *Cloth(index);
    void* const controller = phGuestPtr(part.m_pController);
    if (static_cast<rage::clothController*>(controller)->m_limitsDistance) {
        clothController_MoveFixedPoints(controller);
    }
    part.Cloth()->Update(timeStep, &m_instances, &m_colliders);
    SetSphereRadius(radius);
    if (index == 2) {
        SlowBallBehindTable(ball);
    }
    clothController_UpdateVertices(controller);
}

/** Slows the ball down when it comes back from behind the far end of the table. */
void lvlTable::SlowBallBehindTable(const pongBallInstance& ball) {
    constexpr float kFarEnd      = -1.5f;               // @ 0x825C9C80
    constexpr float kMinDistance = 0.014f;              // @ 0x8207A378  from the middle

    const phVec4 position = ::GetMatrix(ball).row[3];
    if (rage::phLevel_GetState(rage::phLevel_Current(), ball.m_levelIndex) != rage::PH_LEVEL_ACTIVE ||
        !(position.z < kFarEnd)) {
        return;
    }
    rage::phCollider* const collider = rage::phSimulator_Current()->GetCollider(ball.m_levelIndex);
    phVec4 velocity = collider->m_velocity;
    if (!(velocity.z > 0.0f) || !(std::fabs(position.x) > kMinDistance) ||
        position.y <= Table().m_surfaceY + GetRadius(ball)) {
        return;
    }
    velocity.x *= hostFrameTime_Keep(0.9f);
    velocity.z *= hostFrameTime_Keep(0.8f);
    velocity.y *= hostFrameTime_Keep(velocity.y - 0.1f >= 0.0f ? 0.5f : 1.0f);
    collider->SetVelocity(&velocity);
}

// ── Drawing ─────────────────────────────────────────────────────────────────

/** lvlTable::Render @ 0x822432A0 | size: 0x108. The net does not write to the depth buffer. */
void lvlTable::Render(int bucket) {
    if (m_pObject == 0) {
        return;
    }
    if (bucket != kNetBucket) {
        phGuestPtr<phDemoObject>(m_pObject)->DrawMatrix(&m_matrix, bucket);
        return;
    }
    constexpr int32_t kColors = 7;
    constexpr int32_t kColorsAndAlpha = 15;
    grcSetState(grcsColorWrite, kColors);
    grcSetState(grcsDepthWrite, 0);
    DrawNet();
    grcSetState(grcsDepthWrite, 1);
    grcSetState(grcsColorWrite, kColorsAndAlpha);
}

/** lvlTable::DrawNet @ 0x822433A8 | size: 0xF8 */
void lvlTable::DrawNet() {
    if (!m_usesClothNet) {
        phGuestPtr<phDemoObject>(m_pObject)->DrawMatrix(&m_matrix, kNetBucket);
        return;
    }
    for (const int i : {1, 2, 0}) {
        if (m_pCloths[i] != 0) {
            phGuestPtr<rmcDrawable>(Cloth(i)->m_pDrawable)
                ->Draw(reinterpret_cast<const rage::Matrix34&>(m_matrix), kNetBucket, 0, nullptr);
        }
    }
}

#if !TT_PLATFORM_XBOX360
/** The same as pongShadowNet::Draw @ 0x822434A0, see pong_shadow_map.cpp */
void lvlTable::DrawNetShadow() const {
    constexpr uint32_t kShadowBucket = 6;
    for (int i = 0; i < CLOTH_COUNT; ++i) {
        if (m_pCloths[i] != 0 && m_usesClothNet) {
            phGuestPtr<rmcDrawable>(Cloth(i)->m_pDrawable)
                ->Draw(reinterpret_cast<const rage::Matrix34&>(m_matrix), kShadowBucket, 0, nullptr);
        }
    }
}
#endif
