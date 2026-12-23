/**
 * pong_ball_path.cpp — The path of the ball after a hit
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * After a hit the whole path is worked out sample by sample, together with the
 * outcome of the shot (net, out, two bounces). From then on the ball follows
 * the samples; new ones are added at the end as old ones are used up.
 */

#include "pong_ball_internal.hpp"
#include "game/pong_lerp_queue.hpp"

#include <cmath>

using namespace pongGuest;

extern uint32_t g_pLevelMgr;               // @ 0x82606564
extern uint32_t g_activeBallNodePtr;       // @ 0x82606570
extern uint8_t  g_replayStateData[];       // @ 0x825CB3C0
extern float    lbl_82606740[];            // @ 0x82606740  origin
extern uint8_t  lbl_825D2CB8[];            // @ 0x825D2CB8  type descriptor of rage::phInst
extern uint8_t  lbl_825D2CD4[];            // @ 0x825D2CD4  type descriptor of pongBallInstance

extern "C" int io_Input_poll_9D68(void* pMatch);                                    // @ 0x821C9D68
extern void* rlEvent_Init(void* object, int offset, void* fromType, void* toType, int isReference);  // @ 0x82430978
extern void  util_6470(void* to, const void* from);                                  // @ 0x821E6470
extern void  game_3860(void* gameState, int unused, const char* caller);             // @ 0x821D3860  clears the prediction
extern bool  game_1B98_h(void* simulator, uint32_t levelIndex);                      // @ 0x822C1B98
extern void  game_AD58(void* audio, float impactSquared, int collision, const vec3* position, int soundIndex);  // @ 0x8228AD58
extern int32_t BallPath_FindFirstBounced(gdBallPredictData* ball);                   // @ 0x821D8990
extern int32_t BallPath_FindEndOfBounced(gdBallPredictData* ball, int32_t first);    // @ 0x821D8A30
extern void  PostGameMessagef(int messageId, int flags, const char* format, ...);    // @ 0x8225E480

namespace {

constexpr float kTinyNumber    = 1e-6f;
constexpr float kTinyLength    = 1e-12f;  // squared
constexpr float kProbeMargin   = 0.001f;
constexpr float kFloorMargin   = 0.01f;   // @ 0x825C8078
constexpr float kShortWidth    = 1.36f;   // @ 0x825C7554
constexpr float kShortLength   = 1.71f;   // @ 0x825C7558
constexpr int   kMaxSamples    = 120;
constexpr uint32_t kReplayIsPlaying = 0x68CF0;

/** Result of a bound's sweep test. */
struct SweepHit {
    int32_t  m_unk00;        // +0x00
    uint8_t  _pad04[0x0C];   // +0x04
    vec3     m_position;     // +0x10
    vec3     m_normal;       // +0x20
    float    m_t;            // +0x30  part of the way until the hit
    float    m_unk34;        // +0x34
    int32_t  m_unk38;        // +0x38
    int32_t  m_unk3C;        // +0x3C
    int16_t  m_unk40;        // +0x40
    int16_t  m_unk42;        // +0x42
    uint8_t  m_unk44;        // +0x44
    uint8_t  _pad45;         // +0x45
    uint16_t m_part;         // +0x46  0 the table, 1 the net
    uint8_t  _pad48[8];      // +0x48
};
static_assert(sizeof(SweepHit) == 0x50, "SweepHit size");

pongLerpCorrection* State() {
    return static_cast<pongLerpCorrection*>(g_pBallPredictManager);
}
/** The path that the ball follows. */
gdBallPredictData* CorrectedPath() {
    return GuestPtr<gdBallPredictData>(State()->m_pCorrected);
}
gdBallPredictData* Path(int32_t queue) {
    return ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, (queue + 4) * 4);
}
uint32_t& Outcome(gdBallPredictData* path) {
    return *GuestPtr<uint32_t>(path->m_pFlags);
}

float MatchTime() {
    return FieldAt<float>(g_pongMatchTiming, 0x30);
}
pongShot* CurrentShot() {
    return reinterpret_cast<pongShot*>(g_ballSplashArray + g_currentInputSlot * kShotEntrySize);
}
pongBallInstance* Ball() {
    return ReadGuestPtr<pongBallInstance>(GuestPtr<void>(g_gameBallStatePtr), 0);
}
pongBallInstance* CastBall() {
    return static_cast<pongBallInstance*>(rlEvent_Init(Ball(), 0, lbl_825D2CB8, lbl_825D2CD4, 0));
}

float Dot(const vec3& a, const vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
vec3 AddScaled(const vec3& a, const vec3& b, float scale) {
    return { a.x + b.x * scale, a.y + b.y * scale, a.z + b.z * scale, a._pad + b._pad * scale };
}
vec3 Scaled(const vec3& v, float scale) {
    return { v.x * scale, v.y * scale, v.z * scale, v._pad * scale };
}
float InverseLength(float squared) {
    return squared == 0.0f ? 0.0f : 1.0f / sqrtf(squared);
}
float Length(const vec3& v) {
    const float squared = Dot(v, v);
    return squared * InverseLength(squared);
}

/** Turns the table's normal at its edge up or down by some degrees. */
void BendNormal(vec3* normal, float degrees) {
    const float flatSquared = normal->z * normal->z + normal->x * normal->x;
    if (!(std::fabs(degrees) > kTinyNumber) || !(flatSquared > kTinyNumber))
        return;
    const float angle = static_cast<float>(acos(normal->y)) + degrees * 0.017453292f;
    vec3 bent = *normal;
    bent.y = static_cast<float>(cos(angle));
    const float scale = static_cast<float>(sin(angle)) * InverseLength(flatSquared);
    bent.x *= scale;
    bent.z *= scale;
    *normal = Scaled(bent, InverseLength(Dot(bent, bent)));
}

/** The numbers of a strange contact with the net. The original asks to send them to a colleague. */
void LogNetContact(const vec3& position, const vec3& start, const vec3& way, float radius, float length) {
    nop_8240E6D0("\nCollided with net. Sample pos x:%f, y:%f, z:%f", position.x, position.y, position.z);
    if (std::fabs(position.z) > TableDims()->m_extentZ * 0.25f && std::fabs(way.z) < 0.25f) {  // @ 0x825C8080
        nop_8240E6D0("\n\nstart: %f %f %f", start.x, start.y, start.z);
        nop_8240E6D0("\naxis: %f %f %f", way.x, way.y, way.z);
        nop_8240E6D0("\nradius: %f", radius);
        nop_8240E6D0("\nlength: %f", length);
        nop_8240E6D0("\n\nPlease send these numbers to Nathan Carlin\n");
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
    Outcome(path) |= gdBallPredictData::kOutcomeKnown;
    Outcome(path) |= gdBallPredictData::kOutcomeFault;
    path->m_outcomeTime = time;
    return true;
}

}  // namespace

/** IsFiniteVector @ 0x82280358 | size: 0x98 (was atSingleton_0358_2h) */
bool IsFiniteVector(const vec3* vector) {
    const auto isFinite = [](const float& value) {
        return (reinterpret_cast<const uint32_t&>(value) & 0x7F800000) != 0x7F800000;
    };
    return isFinite(vector->x) && isFinite(vector->y) && isFinite(vector->z);
}

// ── One step ────────────────────────────────────────────────────────────────

/** BallPath_Step @ 0x82288368 | size: 0x8FC (was phBoundCapsule_8368_g) */
void BallPath_Step(pongLerpEntry* sample, int32_t queue) {
    const pongShot* const shot = CurrentShot();
    alignas(16) vec3 velocity = sample->m_velocity;
    alignas(16) vec3 spin     = sample->m_angularVelocity;
    const vec3 acceleration = shot->GetAcceleration(&velocity, &spin);

    float stepTime   = 1.0f / static_cast<float>(static_cast<int32_t>(FieldAt<float>(g_pShell, 0x208) + 0.5f));
    float sampleTime = State()->m_sampleTime;
    const bool wasNegative = std::signbit(velocity.z);
    velocity = AddScaled(velocity, acceleration, stepTime);
    if (std::signbit(velocity.z) != wasNegative)
        velocity.z = 0.0f;
    alignas(16) vec3 end = AddScaled(sample->m_position, velocity, stepTime);
    alignas(16) vec3 way = AddScaled(end, sample->m_position, -1.0f);

    void* const scene      = ReadGuestPtr<void>(GuestPtr<void>(g_pLevelMgr), 0x48);
    void* const tableInst  = ReadGuestPtr<void>(ReadGuestPtr<void>(scene, 0x7C), 0x14);
    void* const tableBound = ReadGuestPtr<void>(ReadGuestPtr<void>(tableInst, 0x04), 0x0C);

    alignas(16) SweepHit hit;
    hit.m_unk00    = 0;
    hit.m_position = *reinterpret_cast<const vec3*>(lbl_82606740);
    hit.m_normal   = *reinterpret_cast<const vec3*>(lbl_82606740);
    hit.m_t        = 0.0f;
    hit.m_unk34    = 0.0f;
    hit.m_unk38    = 0;
    hit.m_unk3C    = -1;
    hit.m_unk40    = -1;
    hit.m_unk42    = 0;
    hit.m_unk44    = 0;
    hit.m_part     = 0;

    // The test starts a little before the last position.
    const float waySquared = Dot(way, way);
    float length = 0.0f;
    if (waySquared > kTinyLength) {
        const float exact = sqrtf(waySquared);
        length = exact + kProbeMargin;
        way = Scaled(way, length / exact);
    } else {
        const float speedSquared = Dot(velocity, velocity);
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
        alignas(16) vec3 start = AddScaled(end, way, -1.0f);
        const float limit = table->m_extentZ * 0.5f + radius + kFloorMargin;
        if (std::fabs(start.z) < limit || !(std::fabs(end.z) >= limit)) {
            const float surface = table->m_surfaceY;
            const float rest    = radius + surface;
            if (sample->m_unk09 && way.y < 0.0f && end.y < rest && start.y > surface && start.y < rest + kProbeMargin) {
                start.y = rest + kProbeMargin;  // the net has pushed the ball into the table
                way     = AddScaled(end, start, -1.0f);
                length  = Length(way);
            }
            if (CallVirtual<bool>(tableBound, 22, &start, &way, radius, length, &hit, 1)) {
                float friction = 0.0f, restitution = 0.0f;
                if (hit.m_part == 0) {
                    isTable = hit.m_normal.y > 0.0f;
                    if (isTable && hit.m_normal.y < 1.0f)
                        BendNormal(&hit.m_normal, reinterpret_cast<const pongBallHitData*>(CorrectedPath()->m_hit)
                                                      ->m_extraCornerBounceAngle);
                    void* const bound    = ReadGuestPtr<void>(GuestPtr<void>(Ball()->m_pArchetype), 0x0C);
                    void* const material = CallVirtual<void*>(bound, 11, 0);
                    restitution = CurrentShot()->m_hit.m_elasticity;
                    friction = restitution == 0.95f ? 0.1f
                                                    : FieldAt<float>(material, 0x0C) * FieldAt<float>(TableDims(), 0x04);
                } else if (hit.m_part == 1) {
                    isNet = true;
                    const void* const set = ReadGuestPtr<void>(TableDims(), 0);
                    friction    = FieldAt<float>(set, 0x78);
                    restitution = FieldAt<float>(set, 0x7C);
                    LogNetContact(sample->m_position, start, way, radius, length);
                }
                if (isTable || isNet) {
                    if (waySquared > kTinyLength) {  // back to the contact
                        const float part = 1.0f - (kProbeMargin / sqrtf(waySquared) + 1.0f) * (1.0f - hit.m_t);
                        const float back = (1.0f - part) * stepTime;
                        end      = AddScaled(end, velocity, -back);
                        velocity = AddScaled(velocity, acceleration, -back);
                    }
                    CurrentShot()->Bounce(&hit.m_normal, &end, &velocity, &spin, radius, friction, restitution);
                    const float used = stepTime - (1.0f - ClampToRange(hit.m_t, 0.0f, 1.0f)) * stepTime;
                    sampleTime = used / stepTime * sampleTime;
                    stepTime   = used;
                }
            }
        }
    }

    if (sample->m_unk08 && isTable)
        nop_8240E6D0("Adjacent samples are being marked as BounceTable");
    sample->m_velocity        = velocity;
    sample->m_unk08           = isTable;
    sample->m_unk09           = isNet;
    sample->m_position        = end;
    sample->m_angularVelocity = spin;
    if (isTable || sample->m_position.y <= radius) {
        sample->m_unk0A = 0;
    } else {
        auto& ring = Path(queue)->m_queue.m_ring;
        if (ring.m_count != 0 && ring.At(ring.m_count - 1).IsHittable())
            sample->m_unk0A = 1;
    }
    sample->m_time  += sampleTime;
    sample->m_unk04 += stepTime;
}

// ── The path after a hit ────────────────────────────────────────────────────

/** BallPath_MarkHittable @ 0x821D38E8 | size: 0x374 (was atSingleton_38E8_2h) */
void BallPath_MarkHittable(pongLerpCorrection* state, int32_t /*unused*/, int32_t first, int32_t end,
                           int32_t /*unused2*/) {
    auto& ring = GuestPtr<gdBallPredictData>(state->m_pCorrected)->m_queue.m_ring;
    int32_t i = first;
    while (ring.At(i).m_unk08)
        ++i;
    for (; i < end; ++i) {
        pongLerpEntry& sample = ring.At(i);
        if (sample.m_position.y <= BallRadius() || sample.m_unk08)
            return;
        sample.m_unk0A = 1;
    }
}

/**
 * BallPath_SlowStart @ 0x82289738 | size: 0x2D0 (was phBoundCapsule_9738_fw)
 *
 * When the paddle is faster than the ball, the ball leaves it with the speed
 * of the paddle; in 15 samples the times go back to those of the flight.
 */
void BallPath_SlowStart(const vec3* paddleVelocity, int32_t /*unused*/) {
    gdBallPredictData* const path = CorrectedPath();
    auto& ring = path->m_queue.m_ring;
    const float paddleSquared = Dot(*paddleVelocity, *paddleVelocity);
    const vec3& second = ring.At(1).m_velocity;
    if (paddleSquared < Dot(second, second))
        return;
    const float paddleSpeed = paddleSquared * InverseLength(paddleSquared);
    float lastTime = ring.At(1).m_time;
    for (int32_t i = 2; i < path->m_queue.m_ring.m_count; ++i) {
        const float share = ClampToRange(static_cast<float>(i - 2) * 0.06666667f, 0.0f, 1.0f);
        float ease = 0.0f;
        if (share > 0.0f)
            ease = share < 1.0f ? static_cast<float>(sin(share * 1.5707964f)) : 1.0f;
        const pongLerpEntry& before = ring.At(i - 1);
        pongLerpEntry&       sample = ring.At(i);
        const float byPaddle = Length(AddScaled(sample.m_position, before.m_position, -1.0f)) / paddleSpeed;
        const float time     = sample.m_time;
        sample.m_time = before.m_time + ((time - lastTime - byPaddle) * ease + byPaddle);
        lastTime = time;
    }
}

/**
 * ballPredict_ProcessHit @ 0x82287B50 | size: 0x818
 *
 * Builds the whole path. A negative `time` is a hit by the player of this
 * machine: the sample that is just played stays the first one. `updatesBall`
 * moves the ball at once.
 */
void ballPredict_ProcessHit(pongBallHitData* hit, const vec3* velocity, const vec3* spin, float time,
                            bool /*unused*/, bool updatesBall) {
    const bool usesGivenTime = (io_Input_poll_9D68(g_pGameData) & 0xFF) != 0
                            || FieldAt<uint32_t>(g_replayStateData, 4) != 0;
    const float pace = hit->m_gamePace;
    util_6470(CorrectedPath()->m_hit + 0x10, &hit->m_quality);
    pongBallInstance* const ball = CastBall();
    if (!(Dot(*spin, *spin) < 1e6f))
        nop_8240E6D0("ballPredict::ProcessHit() - postHitAngVel is bad");
    ball->m_tableHitFrame[0] = 0;
    ball->m_tableHitFrame[1] = 0;

    alignas(16) pongLerpEntry first;
    first.Clear();
    const auto& oldRing = CorrectedPath()->m_queue.m_ring;
    if (oldRing.m_count > 1 && !usesGivenTime && !(time >= 0.0f)) {
        const pongLerpEntry& current = oldRing.At(0);
        first.m_time            = current.m_time;
        first.m_unk04           = current.m_time;
        first.m_position        = current.m_position;
        first.m_velocity        = current.m_velocity;
        first.m_angularVelocity = current.m_angularVelocity;
    } else {
        if (usesGivenTime)
            first.m_time = time >= 0.0f ? time : MatchTime();
        else
            first.m_time = hit->m_hitElapsedTime;
        first.m_unk04           = first.m_time;
        first.m_position        = hit->m_ballPos;
        first.m_velocity        = *velocity;
        first.m_angularVelocity = *spin;
    }
    game_3860(g_pBallPredictManager, 1, "ballPredict::ProcessHit");

    const float paceShare  = ClampToRange(pace, -1.0f, 1.0f);
    const float paceFactor = FieldAt<float>(g_pGameData, 0x104);
    const float timeFactor = paceShare <= 0.0f ? (paceFactor - 1.0f) * std::fabs(paceShare) + 1.0f
                                               : (1.0f / paceFactor - 1.0f) * paceShare + 1.0f;
    State()->m_sampleTime = 1.0f / FieldAt<float>(g_pShell, 0x208) * timeFactor;
    CorrectedPath()->PushSample(first);

    if (time < 0.0f && FieldAt<uint32_t>(GuestPtr<void>(g_pReplayMgr), kReplayIsPlaying) == 0 && first.m_time != MatchTime()) {
        pongReplayBuffers* const replay = GuestPtr<pongReplayBuffers>(g_pReplayMgr);
        if (hit->m_flags & pongBallHitData::kFlagServe)
            pongLerpPoint_RemoveAt(&replay->m_ballPoints, replay->m_ballPoints.m_count - 1);
        alignas(16) pongLerpPoint point;
        point.m_time    = first.m_time;
        point.m_unk04   = first.m_unk04;
        point.m_blended = first.m_position;
        point.m_stepped = first.m_angularVelocity;
        if (FieldAt<uint32_t>(GuestPtr<void>(g_pReplayMgr), kReplayIsPlaying) == 0)
            pongReplay_RecordBallPoint(replay, &point);
    }

    alignas(16) pongLerpEntry sample;
    sample.Clear();
    sample.m_time            = first.m_time;
    sample.m_unk04           = first.m_time;
    sample.m_position        = first.m_position;
    sample.m_velocity        = *velocity;
    sample.m_angularVelocity = *spin;
    CorrectedPath()->PushSample(sample);

    // Until the ball has bounced twice on a side or stays below the table's height.
    float   lastBounceZ = 0.0f;
    int32_t bounces     = 0;
    int32_t lowSamples  = 0;
    while (CorrectedPath()->m_queue.m_ring.m_count < kMaxSamples) {
        BallPath_Step(&sample, 1);
        gdBallPredictData* const path = CorrectedPath();
        auto& ring = path->m_queue.m_ring;
        if (sample.m_unk08) {
            const float z = sample.m_position.z;
            if (!ring.At(ring.m_count - 1).m_unk08) {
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
        if (pongLerpEntry* const slot = ring.PushSlot())
            slot->CopyFrom(sample);
        if (isDone) {
            path->m_unk2600 = 1;
            break;
        }
    }

    if (!usesGivenTime)
        BallPath_SlowStart(&hit->m_paddleVelocity, 1);
    BallPath_FindOutcome(1);
    CorrectedPath()->CollectBounces();
    {
        gdBallPredictData* const path = CorrectedPath();
        const auto& ring = path->m_queue.m_ring;
        if (ring.At(ring.m_count - 1).m_time <= MatchTime()) {
            nop_8240E6D0("******** ballPredict::ProcessHit() - buffer will be immediately consumed! ********");
            nop_8240E6D0("Num samples: %d", ring.m_count);
            path->LogBounces();
            nop_8240E6D0("First Sample:");
            nop_8240E6D0("Last Sample:");
            nop_8240E6D0("RallyElapsedTime: %f", MatchTime());
            nop_8240E6D0("ballPredict::ProcessHit() - buffer will be immediately consumed!");
        }
    }
    if (updatesBall)
        BallPath_UpdateBall();

    alignas(16) vec3 startVelocity, startSpin;
    CorrectedPath()->GetNextVelocity(&startVelocity, &startSpin);
    pongBallHitData::GetAngularVelocity(&hit->m_spinAxis, &startSpin, hit, false);
    gdBallPredictData* const path = CorrectedPath();
    if (!(Dot(startSpin, startSpin) < 1e6f))
        nop_8240E6D0("gdBallPredictData::SetInitialBallAngVelocity() - angVelocity is bad");
    path->m_initialAngularVelocity = startSpin;
    path->m_initialVelocity        = startVelocity;
    PostGameMessagef(34, 0x40, "i", 1);
}

// ── Outcome ─────────────────────────────────────────────────────────────────

/** BallPath_FindOutcome @ 0x82289A08 | size: 0x104 (was atSingleton_9A08_h) */
void BallPath_FindOutcome(int32_t /*unused*/) {
    gdBallPredictData* const path = CorrectedPath();
    for (int32_t i = 0; i < path->m_flagWordCount; ++i)
        GuestPtr<uint32_t>(path->m_pFlags)[i] = 0;
    path->m_outcomeTime = -1.0f;
    BallPath_FindFault(1);
    if (!(Outcome(path) & gdBallPredictData::kOutcomeKnown))
        BallPath_FindSecondBounce(1);
    if (!(Outcome(path) & gdBallPredictData::kOutcomeKnown)) {
        nop_8240E6D0("Ball prediction outcome unknown!");
        Outcome(path) |= gdBallPredictData::kOutcomeKnown;
        Outcome(path) |= gdBallPredictData::kOutcomeFault;
        path->m_outcomeTime = MatchTime();
    }
}

/**
 * BallPath_FindFault @ 0x82289B10 | size: 0x37C (was atSingleton_9B10)
 *
 * A serve must bounce on the server's side first, then every ball on the other
 * side. If it does, the samples after that bounce can be hit.
 */
void BallPath_FindFault(int32_t /*unused*/) {
    gdBallPredictData* const path = CorrectedPath();
    auto& ring = path->m_queue.m_ring;
    const int32_t count = ring.m_count;
    const bool isFromPositiveZ = ring.At(0).m_position.z > 0.0f;
    int32_t bounce = 0;
    if (CurrentShot()->m_hit.m_flags & pongBallHitData::kFlagServe) {
        const int32_t net = path->FindFirstUnk09(0);
        if (net >= 0) {
            Outcome(path) |= gdBallPredictData::kOutcomeKnown;
            Outcome(path) |= gdBallPredictData::kOutcomeFault;
            path->m_outcomeTime = ring.At(net).m_time;
            if (path->FindSideChange(net) < 0)
                Outcome(path) |= gdBallPredictData::kOutcomeNet;
            return;
        }
        FindMissingBounce(path, !isFromPositiveZ, 0, &bounce);
        if (bounce < 0)
            return;
    }
    const int32_t next = bounce + 1;
    if (FindMissingBounce(path, isFromPositiveZ, next, &bounce)) {
        const int32_t net = path->FindFirstUnk09(next);
        if (net > 0 && path->FindSideChange(net) < 0)
            Outcome(path) |= gdBallPredictData::kOutcomeNet;
    } else if (bounce >= 0) {
        BallPath_MarkHittable(State(), 1, bounce + 1, count, 1);
    }
}

/**
 * BallPath_FindSecondBounce @ 0x82289E90 | size: 0x654 (was atSingleton_9E90_h)
 *
 * For a ball without a fault so far: finds a second bounce, if need be by
 * flying further than the path goes.
 */
void BallPath_FindSecondBounce(int32_t /*unused*/) {
    gdBallPredictData* const path = CorrectedPath();
    auto& ring = path->m_queue.m_ring;
    const int32_t first = BallPath_FindFirstBounced(path);
    if (first > 0) {
        const int32_t second = BallPath_FindEndOfBounced(path, first + 1);
        if (second > 0) {
            Outcome(path) |= gdBallPredictData::kOutcomeKnown;
            Outcome(path) &= ~gdBallPredictData::kOutcomeFault;
            if (ring.At(second).m_unk08) {
                Outcome(path) |= gdBallPredictData::kOutcomeTwoBounces;
                path->m_outcomeTime = ring.At(second).m_time;
            } else {
                path->m_outcomeTime = MatchTime();
                BallPath_FindShortBall(1, &path->m_pFlags, first);
            }
            return;
        }
        if (!path->MayStillReachSide(ring.At(first).m_position.z < 0.0f)) {
            Outcome(path) |= gdBallPredictData::kOutcomeKnown;
            path->m_outcomeTime = MatchTime();
            BallPath_FindShortBall(1, &path->m_pFlags, first);
            return;
        }
        nop_8240E6D0("This used to be an \"outcome unknown)\" situation.");
        int32_t event = 0;
        alignas(16) pongLerpEntry sample;
        sample.CopyFrom(ring.At(ring.m_count - 1));
        BallPath_Extrapolate(&sample, &event);
        Outcome(path) |= gdBallPredictData::kOutcomeKnown;
        Outcome(path) &= ~gdBallPredictData::kOutcomeFault;
        path->m_outcomeTime = ring.At(first).m_time;
        switch (event) {
        case 0:
            nop_8240E6D0("This shot may end up being a double-table bounce or dinker, but we're not marking it as such.");
            break;
        case 1:
        case 2:
            Outcome(path) |= gdBallPredictData::kOutcomeTwoBounces;
            break;
        case 3:
            if (std::fabs(sample.m_position.x) < kShortWidth && std::fabs(sample.m_position.z) < kShortLength)
                Outcome(path) |= gdBallPredictData::kOutcomeShort;
            break;
        }
        return;
    }

    const bool isOtherSideNegative =
        FieldAt<uint8_t>(g_pGameData, 0x40 + (g_currentInputSlot == 0 ? 1 : 0)) == 0;
    if (!path->MayStillReachSide(isOtherSideNegative)) {
        Outcome(path) |= gdBallPredictData::kOutcomeKnown;
        Outcome(path) |= gdBallPredictData::kOutcomeFault;
        path->m_outcomeTime = ring.At(ring.m_count - 1).m_time;
        return;
    }
    nop_8240E6D0("This used to be an \"outcome unknown)\" situation.  Extrapolating an outcome...");
    nop_8240E6D0("(This shot may end up being a double-table bounce or dinker, but we're not marking it as such.)");
    int32_t event = 0;
    alignas(16) pongLerpEntry sample;
    sample.CopyFrom(ring.At(ring.m_count - 1));
    BallPath_Extrapolate(&sample, &event);
    if (event == 0)
        return;
    // Side 1 is the positive half of the table, side 2 the negative one.
    const bool isFault = event == 3 || (event == 1 && isOtherSideNegative) || (event == 2 && !isOtherSideNegative);
    Outcome(path) |= gdBallPredictData::kOutcomeKnown;
    if (isFault)
        Outcome(path) |= gdBallPredictData::kOutcomeFault;
    else
        Outcome(path) &= ~gdBallPredictData::kOutcomeFault;
    path->m_outcomeTime = sample.m_time;
}

/**
 * BallPath_FindShortBall @ 0x8228A4E8 | size: 0x1A0 (was atSingleton_A4E8_2h)
 *
 * Marks a ball that comes down to the table's height close to the table and
 * can still be hit there.
 */
void BallPath_FindShortBall(int32_t /*unused*/, uint32_t* outcome, int32_t first) {
    const auto& ring   = CorrectedPath()->m_queue.m_ring;
    const float height = TableDims()->m_surfaceY + BallRadius();
    int32_t i = first;
    while (i < ring.m_count && !(ring.At(i).m_position.y <= height))
        ++i;
    if (i >= ring.m_count || i <= 0 || first + 2 >= i)
        return;
    const pongLerpEntry& sample = ring.At(i);
    if (sample.IsHittable() && std::fabs(sample.m_position.x) < kShortWidth
        && std::fabs(sample.m_position.z) < kShortLength)
        *GuestPtr<uint32_t>(*outcome) |= gdBallPredictData::kOutcomeShort;
}

/** BallPath_Extrapolate @ 0x8228A688 | size: 0x14C (was atSingleton_A688_h) */
void BallPath_Extrapolate(pongLerpEntry* sample, int32_t* outEvent) {
    *outEvent = 0;
    const float floor = TableDims()->m_surfaceY - BallRadius();
    int32_t steps = 0;
    while (true) {
        if (!IsFiniteVector(&sample->m_position) || !IsFiniteVector(&sample->m_velocity)) {
            nop_8240E6D0("Invalid sample found while extrapolating next event.  See output for details.");
            break;
        }
        if (sample->m_unk08)
            *outEvent = sample->m_position.z < 0.0f ? 2 : 1;
        if (sample->m_position.y < floor && sample->m_velocity.y < 0.0f) {
            *outEvent = 3;
            break;
        }
        if (*outEvent != 0)
            break;
        BallPath_Step(sample, 1);
        ++steps;
        if (*outEvent != 0 || steps >= kMaxSamples)
            break;
    }
    if (steps >= kMaxSamples)
        nop_8240E6D0("Could not extrapolate a ball event after computing %d extra samples!", kMaxSamples);
}

// ── Every frame ─────────────────────────────────────────────────────────────

/** BallPath_Sample @ 0x821D3C60 | size: 0x1B0 (was pongLerpQueue_3C60_g) */
void BallPath_Sample(pongLerpCorrection* state, float time, pongLerpEntry* outSample) {
    if (!pongLerpQueue_CheckTimeWindow(state)) {
        GuestPtr<gdBallPredictData>(state->m_pCorrected)->m_queue.SampleTo(time, outSample);
        return;
    }
    alignas(16) pongLerpEntry corrected, target;
    corrected.CopyFrom(*GuestPtr<gdBallPredictData>(state->m_pCorrected)->m_queue.Sample(time));
    target.CopyFrom(*GuestPtr<gdBallPredictData>(state->m_pTarget)->m_queue.Sample(time));
    outSample->BlendKeepHeight(ClampToRange((time - state->m_startTime) * state->m_rate, 0.0f, 1.0f),
                               corrected, target);
}

/**
 * BallPath_Advance @ 0x82287930 | size: 0x220 (was gdBallPredictData_7930_g)
 *
 * When the path is used up the ball is given to the physics.
 */
void BallPath_Advance(int32_t queue, bool record) {
    gdBallPredictData* path = Path(queue);
    const int32_t removed = path->RemoveExpiredSamples(record);
    if (removed > 0) {
        path = Path(queue);
        auto& ring = path->m_queue.m_ring;
        const pongLerpEntry& last = ring.At(ring.m_count - 1);
        if (path->m_fudgeTime == last.m_time) {
            gdBallPredictData* const corrected = CorrectedPath();
            if (corrected->m_queue.m_ring.m_count != kMaxSamples)
                corrected->AppendRest();
        } else if (!path->m_unk2600) {
            alignas(16) pongLerpEntry sample;
            sample.CopyFrom(last);
            for (int32_t i = removed; i > 0; --i) {
                BallPath_Step(&sample, queue);
                Path(queue)->PushSample(sample);
            }
        }
    }
    path = Path(queue);
    if (path->m_queue.m_ring.m_count < 2) {
        pongBallInstance* const ball = CastBall();
        nop_8240E6D0("Hit end of buffer -- activating ball");
        ball->ActivateBall(nullptr);
        return;
    }
    path->CollectNewBounces(removed);
}

/**
 * BallPath_UpdateBall @ 0x822870C8 | size: 0x868 (was pg_70C8_g)
 *
 * Moves the ball along its path and tells the game what it passes: bounces,
 * the net, the highest point, the edges of the table, the players, the floor.
 */
void BallPath_UpdateBall() {
    pongLerpCorrection* const state = State();
    gdBallPredictData* const path = CorrectedPath();
    auto& ring = path->m_queue.m_ring;
    int32_t serverSide, otherSide;
    path->CountExpiredBounces(&serverSide, &otherSide);
    const bool isServerSideBounce = serverSide > state->m_serverSideBounces;
    const bool isBounce = isServerSideBounce || otherSide > state->m_otherSideBounces;
    const bool hitsNet  = path->HasHitSinceLastFrame();

    bool isHighest = false, fallsBelowTable = false, leavesTableEnd = false, hitsFloor = false, passesPlayer = false;
    int32_t slot = -1;
    if (ring.m_count > 1 && ring.At(0).m_time < FieldAt<float>(g_pongMatchTiming, 0x34)) {
        const vec3  extents = FieldAt<vec3>(TableDims(), 0x10);
        const float tableEnd    = extents.z * 0.5f + BallRadius();
        const float tableHeight = extents.y - BallRadius();
        alignas(16) pongLerpEntry before, now;
        before.Clear();
        path->m_queue.SampleTo(FieldAt<float>(g_pongMatchTiming, 0x34), &before);
        now.CopyFrom(ring.At(ring.m_count - 1));
        if (ring.At(ring.m_count - 1).m_time >= MatchTime())
            path->m_queue.SampleTo(MatchTime(), &now);

        const vec3& from = before.m_position;
        const vec3& to   = now.m_position;
        isHighest       = before.m_velocity.y > 0.0f && now.m_velocity.y <= 0.0f;
        fallsBelowTable = std::fabs(from.y) >= tableHeight && std::fabs(to.y) < tableHeight;
        leavesTableEnd  = std::fabs(from.z) < tableEnd && std::fabs(to.z) >= tableEnd;
        hitsFloor       = from.y > BallRadius() && to.y <= BallRadius();
        slot = (to.z > 0.0f ? 1 : 0) != FieldAt<uint8_t>(g_pGameData, 0x40) ? 1 : 0;
        void* const player = ReadGuestPtr<void>(g_pGameData, 0x44 + slot * 4);
        const float behindPlayer = std::fabs(FieldAt<float>(player, 0x38)) + 1.0f;
        passesPlayer = std::fabs(from.z) < behindPlayer && std::fabs(to.z) >= behindPlayer;
    }

    if (ring.m_count > 1) {
        if (pongLerpQueue_CheckTimeWindow(State())) {
            BallPath_Advance(1, true);
            BallPath_Advance(0, false);
        } else {
            BallPath_Advance(1, true);
        }
    }

    pongBallInstance* const ball = CastBall();
    if (ring.m_count > 1) {
        alignas(16) pongLerpEntry sample;
        sample.Clear();
        BallPath_Sample(State(), MatchTime(), &sample);
        ball->m_lastAngularVelocity = ball->m_angularVelocity;
        ball->m_angularVelocity     = sample.m_angularVelocity;
        alignas(16) const vec3 spin = sample.m_angularVelocity;
        alignas(16) vec3 matrix[4] = { ball->m_matrix[0], ball->m_matrix[1], ball->m_matrix[2], sample.m_position };
        GuestPtr<gmBallNode>(g_activeBallNodePtr)->SpinMatrix(g_cm_frameTime, &spin, matrix);
        for (int i = 0; i < 3; ++i) {
            ball->m_lastMatrix[i] = ball->m_matrix[i];
            ball->m_matrix[i]     = matrix[i];
        }
        ball->m_lastMatrix[3] = ball->m_position;
        ball->m_position      = matrix[3];
        CallVirtual(GuestPtr<void>(g_playerManagerPtr), 11, static_cast<uint32_t>(ball->m_levelIndex), matrix);
        if (ring.m_count > 1)
            game_1B98_h(g_phSimulatorPtr, ball->m_levelIndex);
    }

    alignas(16) vec3 velocity;
    velocity.x = velocity.y = velocity.z = 0.0f;
    CallVirtual(ball, 4, &velocity);
    const auto playImpact = [&](int collision) {
        const float speed   = std::fabs(velocity.y);
        const float impulse = CallVirtual<float>(GuestPtr<void>(ball->m_pArchetype), 7) * speed * 2.0f;
        game_AD58(GuestPtr<void>(ball->m_pAudio), impulse * impulse, collision, &ball->m_position, 0);
    };
    if (isHighest)
        PostGameMessage(11, 0x40, 0, nullptr);
    if (isBounce) {
        nop_8240E6D0("Sending msgBall::kBounceTable%s now(%f)", isServerSideBounce ? "A" : "B", MatchTime());
        PostGameMessage(isServerSideBounce ? 1 : 2, 0x40, 0, nullptr);
        playImpact(2);
    }
    if (hitsNet) {
        PostGameMessage(7, 0x40, 0, nullptr);
        playImpact(3);
    }
    if (leavesTableEnd)
        PostGameMessage(13, 0x40, 0, nullptr);
    if (fallsBelowTable)
        PostGameMessage(12, 0x40, 0, nullptr);
    if (hitsFloor) {
        PostGameMessage(10, 0x40, 0, nullptr);
        PostGameMessage(44, 0x40, 0, nullptr);
    }
    if (passesPlayer)
        PostGameMessage(14, SlotMask(slot) | 0x40, 0, nullptr);
}
