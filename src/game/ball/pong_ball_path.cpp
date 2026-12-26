/**
 * pong_ball_path.cpp — The path of the ball after a hit
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * After a hit the whole path is worked out sample by sample, together with the
 * outcome of the shot (net, out, two bounces). From then on the ball follows
 * the samples; new ones are added at the end as old ones are used up.
 */

#include "pong_ball_internal.hpp"
#include "pong_ball_audio.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/pong_shell.hpp"
#include "game/match/match_timing.hpp"
#include "game/level/lvl_level.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/pong_lerp_queue.hpp"
#include "physics/ph_update_object.hpp"
#include "physics/ph_world.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_net_data.hpp"
#include "game/table_dims.hpp"
#include "rage/math/dot_product.hpp"
#include "rage/math/normalize.hpp"
#include "rage/math/refined_estimate.hpp"
#include "rage/math/rounded_product.hpp"
#include "rage/math/scaled_sum.hpp"
#include "rage/sys_param.hpp"
#include "game/camera/replay_data.hpp"
#include "game/match/event_targets.hpp"

#include <cmath>

using namespace pongGuest;

extern gmBallNode* g_activeBallNodePtr;    // @ 0x82606570
extern sysParam g_networkedShotTester;      // @ 0x825CB3C0

extern void  gdBallPredictManager_ResetPrediction(void* gameState, int unused, const char* caller);  // @ 0x821D3860  clears the prediction
extern int32_t gdBallPredictData_FindFirstBounced(gdBallPredictData* ball);          // @ 0x821D8990
extern int32_t gdBallPredictData_FindEndOfBounced(gdBallPredictData* ball, int32_t first);  // @ 0x821D8A30
extern void  PostGameMessagef(int messageId, int flags, const char* format, ...);    // @ 0x8225E480

namespace {

constexpr float kTinyNumber    = 1e-6f;
constexpr float kTinyLength    = 1e-12f;  // squared
constexpr float kProbeMargin   = 0.001f;
constexpr float kFloorMargin   = 0.01f;   // @ 0x825C8078
constexpr float kShortWidth    = 1.36f;   // @ 0x825C7554
constexpr float kShortLength   = 1.71f;   // @ 0x825C7558
constexpr int   kMaxSamples    = 120;

gdBallPredictManager* State() {
    return g_pBallPredictManager;
}
/** The path that the ball follows. */
gdBallPredictData* CorrectedPath() {
    return State()->GetCorrectedPath();
}
gdBallPredictData* Path(int32_t queue) {
    return State()->m_pPaths[queue];
}

float MatchTime() {
    return GetMatchTiming()->m_time;
}
pongBallHit* CurrentShot() {
    return &g_playerShots[g_currentInputSlot];
}
pongBallInstance* Ball() {
    return *g_gameBallStatePtr;
}
pongBallInstance* CastBall() {
    return dynamic_cast<pongBallInstance*>(static_cast<rage::phInst*>(Ball()));
}

/** Rounded before anything is added to it, as in the original. */
vec3 Scaled(const vec3& v, float scale) {
    return { rage::RoundedProduct(v.x, scale), rage::RoundedProduct(v.y, scale), rage::RoundedProduct(v.z, scale),
             rage::RoundedProduct(v.w, scale) };
}
float InverseLength(float squared) {
    return squared == 0.0f ? 0.0f : 1.0f / sqrtf(squared);
}
float Length(const vec3& v) {
    return rage::RefinedLength(rage::DotProduct3(v, v));
}

/** Turns the table's normal at its edge up or down by some degrees. */
void BendNormal(vec3* normal, float degrees) {
    const float flatSquared = normal->z * normal->z + rage::RoundedProduct(normal->x, normal->x);
    if (!(std::fabs(degrees) > kTinyNumber) || !(flatSquared > kTinyNumber))
        return;
    const float angle = static_cast<float>(acos(normal->y)) + degrees * 0.017453292f;
    vec3 bent = *normal;
    bent.y = static_cast<float>(cos(angle));
    const float scale = static_cast<float>(sin(angle)) * InverseLength(flatSquared);
    bent.x *= scale;
    bent.z *= scale;
    *normal = rage::NormalizeAsVectorUnit(bent);
}

/** The numbers of a strange contact with the net. The original asks to send them to a colleague. */
void LogNetContact(const vec3& position, const vec3& start, const vec3& way, float radius, float length) {
    rage_DebugLog("\nCollided with net. Sample pos x:%f, y:%f, z:%f", position.x, position.y, position.z);
    if (std::fabs(position.z) > TableDims()->m_extentZ * 0.25f && std::fabs(way.z) < 0.25f) {  // @ 0x825C8080
        rage_DebugLog("\n\nstart: %f %f %f", start.x, start.y, start.z);
        rage_DebugLog("\naxis: %f %f %f", way.x, way.y, way.z);
        rage_DebugLog("\nradius: %f", radius);
        rage_DebugLog("\nlength: %f", length);
        rage_DebugLog("\n\nPlease send these numbers to Nathan Carlin\n");
    }
}

/** Looks for the fault after `first`: no bounce where one is needed. False if there is none or it is not clear. */
bool FindMissingBounce(gdBallPredictData* path, bool needsNegativeZ, int32_t first, int32_t* outBounce) {
    int32_t index = path->FindBounceOnSide(needsNegativeZ, first);
    if (index >= 0) {
        *outBounce = index;
        return false;
    }
    *outBounce = -1;
    if (index == -1 || index == -3)
        index = path->FindLeavingTable(first);
    else if (index == -2)
        index = path->FindBounceOnSide(!needsNegativeZ, first);
    if (index < 0)
        return false;
    const float time = path->m_queue.m_ring.At(index).m_time;
    path->Outcome() |= gdBallPredictData::kOutcomeKnown;
    path->Outcome() |= gdBallPredictData::kOutcomeFault;
    path->m_outcome.m_time = time;
    return true;
}

}  // namespace

/** IsFiniteVector @ 0x82280358 | size: 0x98 */
bool IsFiniteVector(const vec3* vector) {
    const auto isFinite = [](const float& value) {
        return (reinterpret_cast<const uint32_t&>(value) & 0x7F800000) != 0x7F800000;
    };
    return isFinite(vector->x) && isFinite(vector->y) && isFinite(vector->z);
}

// ── One step ────────────────────────────────────────────────────────────────

/** ballPredict::Step @ 0x82288368 | size: 0x8FC */
void ballPredict::Step(gdBallPredictSample* sample, int32_t queue) {
    const pongBallHit* const shot = CurrentShot();
    alignas(16) vec3 velocity = sample->m_velocity;
    alignas(16) vec3 spin     = sample->m_angularVelocity;
    const vec3 acceleration = shot->GetAcceleration(&velocity, &spin);

    float stepTime   = 1.0f / static_cast<float>(static_cast<int32_t>(static_cast<const pongShell*>(g_pShell)->m_fRefreshRate + 0.5f));
    float sampleTime = State()->m_sampleTime;
    const bool wasNegative = std::signbit(velocity.z);
    velocity = rage::AddScaled(velocity, acceleration, stepTime);
    if (std::signbit(velocity.z) != wasNegative)
        velocity.z = 0.0f;
    alignas(16) vec3 end = rage::AddScaled(sample->m_position, velocity, stepTime);
    alignas(16) vec3 way = rage::AddScaled(end, sample->m_position, -1.0f);

    const lvlTableTop& top = *static_cast<const lvlLevelMgr*>(g_pLevelMgr)->m_pTableTop;
    void* const tableInst  = GuestPtr<void>(GuestPtr<phDemoObject>(top.m_pObject)->m_pInstance);
    phBound* const tableBound = rage::phInst_GetBound(tableInst);

    alignas(16) phSegmentHit hit;
    phSegmentHit_Reset(&hit);
    vec3& hitNormal = reinterpret_cast<vec3&>(hit.m_normal);

    // The test starts a little before the last position.
    const float waySquared = rage::DotProduct3(way, way);
    float length = 0.0f;
    if (waySquared > kTinyLength) {
        const float exact = sqrtf(waySquared);
        length = exact + kProbeMargin;
        way = Scaled(way, length / exact);
    } else {
        const float speedSquared = rage::DotProduct3(velocity, velocity);
        if (speedSquared > kTinyLength) {
            length = kProbeMargin;
            way = Scaled(velocity, InverseLength(speedSquared) * kProbeMargin);
        }
    }

    const float radius = BallRadius();
    bool isTable = false;
    bool isNet   = false;
    if (length > 0.0f) {
        const pongTableDims* const table = TableDims();
        alignas(16) vec3 start = rage::AddScaled(end, way, -1.0f);
        const float limit = table->m_extentZ * 0.5f + radius + kFloorMargin;
        if (std::fabs(start.z) < limit || !(std::fabs(end.z) >= limit)) {
            const float surface = table->m_surfaceY;
            const float rest    = radius + surface;
            if (sample->m_isNetHit && way.y < 0.0f && end.y < rest && start.y > surface && start.y < rest + kProbeMargin) {
                start.y = rest + kProbeMargin;  // the net has pushed the ball into the table
                way     = rage::AddScaled(end, start, -1.0f);
                length  = Length(way);
            }
            if (tableBound->TestMovingSphere(reinterpret_cast<const phVec4*>(&start),
                                             reinterpret_cast<const phVec4*>(&way), radius, length, &hit, true)) {
                float friction = 0.0f, restitution = 0.0f;
                if (hit.m_compositePart == 0) {  // the table
                    isTable = hit.m_normal.y > 0.0f;
                    if (isTable && hit.m_normal.y < 1.0f)
                        BendNormal(&hitNormal, CorrectedPath()->m_hit.m_extraCornerBounceAngle);
                    const rage::phMaterial* const material = rage::phInst_GetBound(Ball())->GetMaterial(0);
                    restitution = CurrentShot()->m_hit.m_elasticity;
                    friction = restitution == 0.95f ? 0.1f
                                                    : material->m_friction * TableDims()->m_friction;
                } else if (hit.m_compositePart == 1) {  // the net
                    isNet = true;
                    const gdNetData* const net = TableDims()->m_pNet;
                    friction    = net->m_netBallFriction;
                    restitution = net->m_netBallElasticity;
                    LogNetContact(sample->m_position, start, way, radius, length);
                }
                if (isTable || isNet) {
                    if (waySquared > kTinyLength) {  // back to the contact
                        const float part = 1.0f - (kProbeMargin / sqrtf(waySquared) + 1.0f) * (1.0f - hit.m_t);
                        const float back = (1.0f - part) * stepTime;
                        end      = rage::SubtractScaled(end, velocity, back);
                        velocity = rage::SubtractScaled(velocity, acceleration, back);
                    }
                    CurrentShot()->Bounce(&hitNormal, &end, &velocity, &spin, radius, friction, restitution);
                    const float used = stepTime - (1.0f - ClampToRange(hit.m_t, 0.0f, 1.0f)) * stepTime;
                    sampleTime = used / stepTime * sampleTime;
                    stepTime   = used;
                }
            }
        }
    }

    if (sample->m_isTableBounce && isTable)
        rage_DebugLog("Adjacent samples are being marked as BounceTable");
    sample->m_velocity        = velocity;
    sample->m_isTableBounce   = isTable;
    sample->m_isNetHit        = isNet;
    sample->m_position        = end;
    sample->m_angularVelocity = spin;
    if (isTable || sample->m_position.y <= radius) {
        sample->m_isInReach = 0;
    } else {
        auto& ring = Path(queue)->m_queue.m_ring;
        if (ring.m_count != 0 && ring.At(ring.m_count - 1).IsHittable())
            sample->m_isInReach = 1;
    }
    sample->m_time  += sampleTime;
    sample->m_simulationTime += stepTime;
}

// ── The path after a hit ────────────────────────────────────────────────────

/** gdBallPredictManager_MarkHittable @ 0x821D38E8 | size: 0x374 */
void gdBallPredictManager_MarkHittable(gdBallPredictManager* state, int32_t /*unused*/, int32_t first, int32_t end,
                                       int32_t /*unused2*/) {
    auto& ring = state->GetCorrectedPath()->m_queue.m_ring;
    int32_t i = first;
    while (ring.At(i).m_isTableBounce)
        ++i;
    for (; i < end; ++i) {
        gdBallPredictSample& sample = ring.At(i);
        if (sample.m_position.y <= BallRadius() || sample.m_isTableBounce)
            return;
        sample.m_isInReach = 1;
    }
}

/**
 * ballPredict::SlowStart @ 0x82289738 | size: 0x2D0
 *
 * When the paddle is faster than the ball, the ball leaves it with the speed
 * of the paddle; in 15 samples the times go back to those of the flight.
 */
void ballPredict::SlowStart(const vec3* paddleVelocity, int32_t /*unused*/) {
    gdBallPredictData* const path = CorrectedPath();
    auto& ring = path->m_queue.m_ring;
    const float paddleSquared = rage::DotProduct3(*paddleVelocity, *paddleVelocity);
    const vec3& second = ring.At(1).m_velocity;
    if (paddleSquared < rage::DotProduct3(second, second))
        return;
    const float paddleSpeed = rage::RefinedLength(paddleSquared);
    float lastTime = ring.At(1).m_time;
    for (int32_t i = 2; i < path->m_queue.m_ring.m_count; ++i) {
        const float share = ClampToRange(static_cast<float>(i - 2) * 0.06666667f, 0.0f, 1.0f);
        float ease = 0.0f;
        if (share > 0.0f)
            ease = share < 1.0f ? static_cast<float>(sin(share * 1.5707964f)) : 1.0f;
        const gdBallPredictSample& before = ring.At(i - 1);
        gdBallPredictSample&       sample = ring.At(i);
        const float byPaddle = Length(rage::AddScaled(sample.m_position, before.m_position, -1.0f)) / paddleSpeed;
        const float time     = sample.m_time;
        sample.m_time = before.m_time + ((time - lastTime - byPaddle) * ease + byPaddle);
        lastTime = time;
    }
}

inline void gdBallPredictData::SetInitialBallAngVelocity(const vec3& angVelocity) {
    if (!(rage::DotProduct3(angVelocity, angVelocity) < 1e6f))
        rage_DebugLog("gdBallPredictData::SetInitialBallAngVelocity() - angVelocity is bad");
    m_initialAngularVelocity = angVelocity;
}

/**
 * ballPredict::ProcessHit @ 0x82287B50 | size: 0x818
 *
 * Builds the whole path. A negative `time` is a hit by the player of this
 * machine: the sample that is just played stays the first one. `updatesBall`
 * moves the ball at once.
 */
void ballPredict::ProcessHit(pongBallHitData* hit, const vec3* velocity, const vec3* spin, float time,
                            bool /*unused*/, bool updatesBall) {
    const bool usesGivenTime = g_pGameData->IsOnlineMatch()
                            || g_networkedShotTester.IsSet();
    const float pace = hit->m_gamePace;
    CorrectedPath()->m_hit.SentData() = hit->SentData();
    pongBallInstance* const ball = CastBall();
    if (!(rage::DotProduct3(*spin, *spin) < 1e6f))
        rage_DebugLog("ballPredict::ProcessHit() - postHitAngVel is bad");
    ball->m_tableHitFrame[0] = 0;
    ball->m_tableHitFrame[1] = 0;

    alignas(16) gdBallPredictSample first;
    first.Clear();
    float startTime;
    vec3  startPosition;
    vec3  startAngularVelocity;
    const auto& oldRing = CorrectedPath()->m_queue.m_ring;
    if (oldRing.m_count > 1 && !usesGivenTime && !(time >= 0.0f)) {
        const gdBallPredictSample& current = oldRing.At(0);
        startTime            = current.m_time;
        startPosition        = current.m_position;
        startAngularVelocity = current.m_angularVelocity;
        first.m_velocity     = current.m_velocity;
    } else {
        if (usesGivenTime)
            startTime = time >= 0.0f ? time : MatchTime();
        else
            startTime = hit->m_hitElapsedTime;
        startPosition        = hit->m_ballPos;
        startAngularVelocity = *spin;
        first.m_velocity     = *velocity;
    }
    first.m_time            = startTime;
    first.m_simulationTime  = startTime;
    first.m_position        = startPosition;
    first.m_angularVelocity = startAngularVelocity;
    gdBallPredictManager_ResetPrediction(g_pBallPredictManager, 1, "ballPredict::ProcessHit");

    const float paceShare  = ClampToRange(pace, -1.0f, 1.0f);
    const float paceFactor = g_pGameData->m_gamePaceFactor;
    const float timeFactor = paceShare <= 0.0f ? (paceFactor - 1.0f) * std::fabs(paceShare) + 1.0f
                                               : (1.0f / paceFactor - 1.0f) * paceShare + 1.0f;
    State()->m_sampleTime = 1.0f / static_cast<const pongShell*>(g_pShell)->m_fRefreshRate * timeFactor;
    CorrectedPath()->PushSample(first);

    if (time < 0.0f && g_pReplayMgr->m_state == gdReplayMgr::kRecording && startTime != MatchTime()) {
        gdReplayMgr* const replay = g_pReplayMgr;
        if (hit->m_flags & pongBallHitData::kFlagServe)
            replayBallRing_RemoveAt(&replay->m_ball.m_ring, replay->m_ball.m_ring.m_count - 1);
        alignas(16) replayBallSample point;
        point.m_time    = startTime;
        point.m_simulationTime = startTime;
        point.m_position = startPosition;
        point.m_angularVelocity = startAngularVelocity;
        if (replay->m_state == gdReplayMgr::kRecording)
            replay->RecordBallPoint(&point);
    }

    alignas(16) gdBallPredictSample sample;
    sample.Clear();
    sample.m_time            = startTime;
    sample.m_simulationTime  = startTime;
    sample.m_position        = startPosition;
    sample.m_velocity        = *velocity;
    sample.m_angularVelocity = *spin;
    CorrectedPath()->PushSample(sample);

    // Until the ball has bounced twice on a side or stays below the table's height.
    float   lastBounceZ = 0.0f;
    int32_t bounces     = 0;
    int32_t lowSamples  = 0;
    while (CorrectedPath()->m_queue.m_ring.m_count < kMaxSamples) {
        ballPredict::Step(&sample, 1);
        gdBallPredictData* const path = CorrectedPath();
        auto& ring = path->m_queue.m_ring;
        if (sample.m_isTableBounce) {
            const float z = sample.m_position.z;
            if (!ring.At(ring.m_count - 1).m_isTableBounce) {
                const bool isSameSide = (z < 0.0f && lastBounceZ < 0.0f) || (z > 0.0f && lastBounceZ > 0.0f);
                bounces = isSameSide ? bounces + 1 : 1;
            }
            lastBounceZ = z;
        }
        if (sample.m_position.y <= BallRadius())
            ++lowSamples;
        if (bounces >= 2)
            ++lowSamples;
        const bool isDone = lowSamples > 6 || bounces > 2;
        if (gdBallPredictSample* const slot = ring.PushSlot())
            slot->CopyFrom(sample);
        if (isDone) {
            path->m_hasRest = 1;
            break;
        }
    }

    if (!usesGivenTime)
        ballPredict::SlowStart(&hit->m_paddleVelocity, 1);
    ballPredict::FindOutcome(1);
    CorrectedPath()->CollectBounces();
    {
        gdBallPredictData* const path = CorrectedPath();
        const auto& ring = path->m_queue.m_ring;
        if (ring.At(ring.m_count - 1).m_time <= MatchTime()) {
            rage_DebugLog("******** ballPredict::ProcessHit() - buffer will be immediately consumed! ********");
            rage_DebugLog("Num samples: %d", ring.m_count);
            path->LogBounces();
            rage_DebugLog("First Sample:");
            rage_DebugLog("Last Sample:");
            rage_DebugLog("RallyElapsedTime: %f", MatchTime());
            rage_DebugLog("ballPredict::ProcessHit() - buffer will be immediately consumed!");
        }
    }
    if (updatesBall)
        ballPredict::UpdateBall();

    alignas(16) vec3 startVelocity, startSpin;
    CorrectedPath()->GetNextVelocity(&startVelocity, &startSpin);
    pongBallHitData::GetAngularVelocity(&hit->m_spinAxis, &startSpin, hit, false);
    gdBallPredictData* const path = CorrectedPath();
    path->SetInitialBallAngVelocity(startSpin);
    path->m_initialVelocity        = startVelocity;
    PostGameMessagef(34, kEventSendNow, "i", 1);
}

// ── Outcome ─────────────────────────────────────────────────────────────────

/** ballPredict::FindOutcome @ 0x82289A08 | size: 0x104 */
void ballPredict::FindOutcome(int32_t /*unused*/) {
    gdBallPredictData* const path = CorrectedPath();
    path->m_outcome.Reset();
    ballPredict::FindFault(1);
    if (!(path->Outcome() & gdBallPredictData::kOutcomeKnown))
        ballPredict::FindSecondBounce(1);
    if (!(path->Outcome() & gdBallPredictData::kOutcomeKnown)) {
        rage_DebugLog("Ball prediction outcome unknown!");
        path->Outcome() |= gdBallPredictData::kOutcomeKnown;
        path->Outcome() |= gdBallPredictData::kOutcomeFault;
        path->m_outcome.m_time = MatchTime();
    }
}

/**
 * ballPredict::FindFault @ 0x82289B10 | size: 0x37C
 *
 * A serve must bounce on the server's side first, then every ball on the other
 * side. If it does, the samples after that bounce can be hit.
 */
void ballPredict::FindFault(int32_t /*unused*/) {
    gdBallPredictData* const path = CorrectedPath();
    auto& ring = path->m_queue.m_ring;
    const int32_t count = ring.m_count;
    const bool isFromPositiveZ = ring.At(0).m_position.z > 0.0f;
    int32_t bounce = 0;
    if (CurrentShot()->m_hit.m_flags & pongBallHitData::kFlagServe) {
        const int32_t net = path->FindFirstNetHit(0);
        if (net >= 0) {
            path->Outcome() |= gdBallPredictData::kOutcomeKnown;
            path->Outcome() |= gdBallPredictData::kOutcomeFault;
            path->m_outcome.m_time = ring.At(net).m_time;
            if (path->FindSideChange(net) < 0)
                path->Outcome() |= gdBallPredictData::kOutcomeNet;
            return;
        }
        FindMissingBounce(path, !isFromPositiveZ, 0, &bounce);
        if (bounce < 0)
            return;
    }
    const int32_t next = bounce + 1;
    if (FindMissingBounce(path, isFromPositiveZ, next, &bounce)) {
        const int32_t net = path->FindFirstNetHit(next);
        if (net > 0 && path->FindSideChange(net) < 0)
            path->Outcome() |= gdBallPredictData::kOutcomeNet;
    } else if (bounce >= 0) {
        gdBallPredictManager_MarkHittable(State(), 1, bounce + 1, count, 1);
    }
}

/**
 * ballPredict::FindSecondBounce @ 0x82289E90 | size: 0x654
 *
 * For a ball without a fault so far: finds a second bounce, if need be by
 * flying further than the path goes.
 */
void ballPredict::FindSecondBounce(int32_t /*unused*/) {
    gdBallPredictData* const path = CorrectedPath();
    auto& ring = path->m_queue.m_ring;
    const int32_t first = gdBallPredictData_FindFirstBounced(path);
    if (first > 0) {
        const int32_t second = gdBallPredictData_FindEndOfBounced(path, first + 1);
        if (second > 0) {
            path->Outcome() |= gdBallPredictData::kOutcomeKnown;
            path->Outcome() &= ~gdBallPredictData::kOutcomeFault;
            if (ring.At(second).m_isTableBounce) {
                path->Outcome() |= gdBallPredictData::kOutcomeTwoBounces;
                path->m_outcome.m_time = ring.At(second).m_time;
            } else {
                path->m_outcome.m_time = MatchTime();
                ballPredict::FindShortBall(1, &path->m_outcome, first);
            }
            return;
        }
        if (!path->MayStillReachSide(ring.At(first).m_position.z < 0.0f)) {
            path->Outcome() |= gdBallPredictData::kOutcomeKnown;
            path->m_outcome.m_time = MatchTime();
            ballPredict::FindShortBall(1, &path->m_outcome, first);
            return;
        }
        rage_DebugLog("This used to be an \"outcome unknown)\" situation.");
        int32_t event = 0;
        alignas(16) gdBallPredictSample sample;
        sample.CopyFrom(ring.At(ring.m_count - 1));
        ballPredict::Extrapolate(&sample, &event);
        path->Outcome() |= gdBallPredictData::kOutcomeKnown;
        path->Outcome() &= ~gdBallPredictData::kOutcomeFault;
        path->m_outcome.m_time = ring.At(first).m_time;
        switch (event) {
        case 0:
            rage_DebugLog("This shot may end up being a double-table bounce or dinker, but we're not marking it as such.");
            break;
        case 1:
        case 2:
            path->Outcome() |= gdBallPredictData::kOutcomeTwoBounces;
            break;
        case 3:
            if (std::fabs(sample.m_position.x) < kShortWidth && std::fabs(sample.m_position.z) < kShortLength)
                path->Outcome() |= gdBallPredictData::kOutcomeShort;
            break;
        }
        return;
    }

    const bool isOtherSideNegative = !g_pGameData->m_bFarSide[g_currentInputSlot == 0 ? 1 : 0];
    if (!path->MayStillReachSide(isOtherSideNegative)) {
        path->Outcome() |= gdBallPredictData::kOutcomeKnown;
        path->Outcome() |= gdBallPredictData::kOutcomeFault;
        path->m_outcome.m_time = ring.At(ring.m_count - 1).m_time;
        return;
    }
    rage_DebugLog("This used to be an \"outcome unknown)\" situation.  Extrapolating an outcome...");
    rage_DebugLog("(This shot may end up being a double-table bounce or dinker, but we're not marking it as such.)");
    int32_t event = 0;
    alignas(16) gdBallPredictSample sample;
    sample.CopyFrom(ring.At(ring.m_count - 1));
    ballPredict::Extrapolate(&sample, &event);
    if (event == 0)
        return;
    // Side 1 is the positive half of the table, side 2 the negative one.
    const bool isFault = event == 3 || (event == 1 && isOtherSideNegative) || (event == 2 && !isOtherSideNegative);
    path->Outcome() |= gdBallPredictData::kOutcomeKnown;
    if (isFault)
        path->Outcome() |= gdBallPredictData::kOutcomeFault;
    else
        path->Outcome() &= ~gdBallPredictData::kOutcomeFault;
    path->m_outcome.m_time = sample.m_time;
}

/**
 * ballPredict::FindShortBall @ 0x8228A4E8 | size: 0x1A0
 *
 * Marks a ball that comes down to the table's height close to the table and
 * can still be hit there.
 */
void ballPredict::FindShortBall(int32_t /*unused*/, TimedBitSet* outcome, int32_t first) {
    const auto& ring   = CorrectedPath()->m_queue.m_ring;
    const float height = TableDims()->m_surfaceY + BallRadius();
    int32_t i = first;
    while (i < ring.m_count && !(ring.At(i).m_position.y <= height))
        ++i;
    if (i >= ring.m_count || i <= 0 || first + 2 >= i)
        return;
    const gdBallPredictSample& sample = ring.At(i);
    if (sample.IsHittable() && std::fabs(sample.m_position.x) < kShortWidth
        && std::fabs(sample.m_position.z) < kShortLength)
        outcome->m_pWords[0] |= gdBallPredictData::kOutcomeShort;
}

/** ballPredict::Extrapolate @ 0x8228A688 | size: 0x14C */
void ballPredict::Extrapolate(gdBallPredictSample* sample, int32_t* outEvent) {
    *outEvent = 0;
    const float floor = TableDims()->m_surfaceY - BallRadius();
    int32_t steps = 0;
    while (true) {
        if (!IsFiniteVector(&sample->m_position) || !IsFiniteVector(&sample->m_velocity)) {
            rage_DebugLog("Invalid sample found while extrapolating next event.  See output for details.");
            break;
        }
        if (sample->m_isTableBounce)
            *outEvent = sample->m_position.z < 0.0f ? 2 : 1;
        if (sample->m_position.y < floor && sample->m_velocity.y < 0.0f) {
            *outEvent = 3;
            break;
        }
        if (*outEvent != 0)
            break;
        ballPredict::Step(sample, 1);
        ++steps;
        if (*outEvent != 0 || steps >= kMaxSamples)
            break;
    }
    if (steps >= kMaxSamples)
        rage_DebugLog("Could not extrapolate a ball event after computing %d extra samples!", kMaxSamples);
}

// ── Every frame ─────────────────────────────────────────────────────────────

/** gdBallPredictManager_Sample @ 0x821D3C60 | size: 0x1B0 */
void gdBallPredictManager_Sample(gdBallPredictManager* state, float time, gdBallPredictSample* outSample) {
    if (!gdBallPredictManager_IsCorrecting(state)) {
        state->GetCorrectedPath()->m_queue.SampleTo(time, outSample);
        return;
    }
    alignas(16) gdBallPredictSample corrected, target;
    corrected.CopyFrom(*state->GetCorrectedPath()->m_queue.Sample(time));
    target.CopyFrom(*state->GetTargetPath()->m_queue.Sample(time));
    outSample->BlendKeepHeight(ClampToRange((time - state->m_startTime) * state->m_rate, 0.0f, 1.0f),
                               corrected, target);
}

/**
 * ballPredict::Advance @ 0x82287930 | size: 0x220
 *
 * When the path is used up the ball is given to the physics.
 */
void ballPredict::Advance(int32_t queue, bool record) {
    gdBallPredictData* path = Path(queue);
    const int32_t removed = path->RemoveExpiredSamples(record);
    if (removed > 0) {
        path = Path(queue);
        auto& ring = path->m_queue.m_ring;
        const gdBallPredictSample& last = ring.At(ring.m_count - 1);
        if (path->m_fudgeTime == last.m_time) {
            gdBallPredictData* const corrected = CorrectedPath();
            if (corrected->m_queue.m_ring.m_count != kMaxSamples)
                corrected->AppendRest();
        } else if (!path->m_hasRest) {
            alignas(16) gdBallPredictSample sample;
            sample.CopyFrom(last);
            for (int32_t i = removed; i > 0; --i) {
                ballPredict::Step(&sample, queue);
                Path(queue)->PushSample(sample);
            }
        }
    }
    path = Path(queue);
    if (path->m_queue.m_ring.m_count < 2) {
        pongBallInstance* const ball = CastBall();
        rage_DebugLog("Hit end of buffer -- activating ball");
        ball->ActivateBall(nullptr);
        return;
    }
    path->CollectNewBounces(removed);
}

/**
 * ballPredict::UpdateBall @ 0x822870C8 | size: 0x868
 *
 * Moves the ball along its path and tells the game what it passes: bounces,
 * the net, the highest point, the edges of the table, the players, the floor.
 */
void ballPredict::UpdateBall() {
    gdBallPredictManager* const state = State();
    gdBallPredictData* const path = CorrectedPath();
    auto& ring = path->m_queue.m_ring;
    int32_t serverSide, otherSide;
    path->CountExpiredBounces(&serverSide, &otherSide);
    const bool isServerSideBounce = serverSide > state->m_serverSideBounces;
    const bool isBounce = isServerSideBounce || otherSide > state->m_otherSideBounces;
    const bool hitsNet  = path->HasHitSinceLastFrame();

    bool isHighest = false, fallsBelowTable = false, leavesTableEnd = false, hitsFloor = false, passesPlayer = false;
    int32_t slot = -1;
    if (ring.m_count > 1 && ring.At(0).m_time < GetMatchTiming()->m_lastTime) {
        const pongTableDims* const table = TableDims();
        const float tableEnd    = table->m_extentZ * 0.5f + BallRadius();
        const float tableHeight = table->m_surfaceY - BallRadius();
        alignas(16) gdBallPredictSample before, now;
        before.Clear();
        path->m_queue.SampleTo(GetMatchTiming()->m_lastTime, &before);
        now.CopyFrom(ring.At(ring.m_count - 1));
        if (ring.At(ring.m_count - 1).m_time >= MatchTime())
            path->m_queue.SampleTo(MatchTime(), &now);

        const vec3& from = before.m_position;
        const vec3& to   = now.m_position;
        isHighest       = before.m_velocity.y > 0.0f && now.m_velocity.y <= 0.0f;
        fallsBelowTable = std::fabs(from.y) >= tableHeight && std::fabs(to.y) < tableHeight;
        leavesTableEnd  = std::fabs(from.z) < tableEnd && std::fabs(to.z) >= tableEnd;
        hitsFloor       = from.y > BallRadius() && to.y <= BallRadius();
        slot = (to.z > 0.0f ? 1 : 0) != g_pGameData->m_bFarSide[0] ? 1 : 0;
        const float behindPlayer = std::fabs(g_pGameData->GetPlayerMatrix(slot)[14]) + 1.0f;
        passesPlayer = std::fabs(from.z) < behindPlayer && std::fabs(to.z) >= behindPlayer;
    }

    if (ring.m_count > 1) {
        if (gdBallPredictManager_IsCorrecting(State())) {
            ballPredict::Advance(1, true);
            ballPredict::Advance(0, false);
        } else {
            ballPredict::Advance(1, true);
        }
    }

    pongBallInstance* const ball = CastBall();
    if (ring.m_count > 1) {
        alignas(16) gdBallPredictSample sample;
        sample.Clear();
        gdBallPredictManager_Sample(State(), MatchTime(), &sample);
        ball->m_lastAngularVelocity = ball->m_angularVelocity;
        ball->m_angularVelocity     = sample.m_angularVelocity;
        alignas(16) const vec3 spin = sample.m_angularVelocity;
        alignas(16) vec3 matrix[4] = { ball->Rows()[0], ball->Rows()[1], ball->Rows()[2], sample.m_position };
        g_activeBallNodePtr->SpinMatrix(g_cm_frameTime, &spin, matrix);
        for (int i = 0; i < 3; ++i) {
            ball->LastRows()[i] = ball->Rows()[i];
            ball->Rows()[i]     = matrix[i];
        }
        ball->LastRows()[3] = ball->Position();
        ball->Position()    = matrix[3];
        rage::phLevel_Current()->UpdateLocation(ball->m_levelIndex);
        if (ring.m_count > 1)
            rage::phSimulator_Current()->TestInactive(ball->m_levelIndex);
    }

    alignas(16) vec3 velocity;
    velocity.x = velocity.y = velocity.z = 0.0f;
    ball->GetVelocity(reinterpret_cast<phVec4*>(&velocity));
    const auto playImpact = [&](pongBallCollision collision) {
        const float speed   = std::fabs(velocity.y);
        const float impulse = ball->Archetype()->GetMass() * speed * 2.0f;
        ball->m_pAudio->PreImpact(impulse * impulse, collision, &ball->Position(), 0);
    };
    if (isHighest)
        PostGameMessage(11, kEventSendNow, 0, nullptr);
    if (isBounce) {
        rage_DebugLog("Sending msgBall::kBounceTable%s now(%f)", isServerSideBounce ? "A" : "B", MatchTime());
        PostGameMessage(isServerSideBounce ? 1 : 2, kEventSendNow, 0, nullptr);
        playImpact(BALL_HIT_TABLE);
    }
    if (hitsNet) {
        PostGameMessage(7, kEventSendNow, 0, nullptr);
        playImpact(BALL_HIT_NET);
    }
    if (leavesTableEnd)
        PostGameMessage(13, kEventSendNow, 0, nullptr);
    if (fallsBelowTable)
        PostGameMessage(12, kEventSendNow, 0, nullptr);
    if (hitsFloor) {
        PostGameMessage(10, kEventSendNow, 0, nullptr);
        PostGameMessage(44, kEventSendNow, 0, nullptr);
    }
    if (passesPlayer)
        PostGameMessage(14, SlotMask(slot) | kEventSendNow, 0, nullptr);
}
