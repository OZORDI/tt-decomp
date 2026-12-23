/**
 * pong_ball.cpp — The ball's physics instance and what happens when it hits
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See also pong_ball_physics.cpp (colliders, impact list, simulator),
 * pong_ball_hit_data.cpp, pong_ball_node.cpp and gm_ball_robot.cpp.
 */

#include "pong_ball_internal.hpp"

#include "game/pong_lerp_queue.hpp"

#include <cmath>
#include <cstring>

using namespace pongGuest;

namespace {

constexpr uint32_t kBallVtable          = 0x8205700C;
constexpr uint32_t kBallVtableB         = 0x82057094;
constexpr uint32_t kBaseVtableB         = 0x82027B34;
constexpr uint32_t kDatBaseVtable       = 0x820276C4;
constexpr uint32_t kPongSurfaceMaterial = 2;

}  // namespace

extern void* g_pBallPredictManager;       // @ 0x8271A2F8  pongLerpCorrection; its corrected queue predicts the ball
extern void* g_pLevelMgr;                 // @ 0x82606564  holds the net object at +0x44
extern "C" float g_cm_frameRate;              // @ 0x825CAEC4  60, 1 / g_cm_frameTime
extern uint32_t g_unk825CAEE0;            // @ 0x825CAEE0  compared as a frame number
extern vec3 g_unk82619D00;                // @ 0x82619D00  velocity of the last hit on the net
extern float g_blendCurveOffset;          // @ 0x825C8078  0.01 once initialised

extern "C" void rage_free(void* memory);                                     // @ 0x820C00C0
extern "C" void pongCreatureInst_Cleanup(void* instance);                // @ 0x822C8FD0  phInst destructor
extern void game_3860(void* gameState, int unused, const char* caller);  // @ 0x821D3860  clears the ball prediction
extern void game_4B60(void* simulator, uint32_t levelIndex);             // @ 0x822C4B60  takes an instance out of the active ones
extern void game_D248(void* cameraData, const float* sample);            // @ 0x821CD248  appends to the camera data's 900-entry ring

namespace {

pongRing<pongLerpEntry, 120>& Prediction() {
    const pongLerpCorrection* state = static_cast<const pongLerpCorrection*>(g_pBallPredictManager);
    return GuestPtr<gdBallPredictData>(state->m_pCorrected)->m_queue.m_ring;
}

bool IsOnSideOf(int slot, float z) {
    return MatchSlots()->m_side[slot] == (z > 0.0f ? 1 : 0);
}

// 0 for NaN.
float Clamp01(float value) {
    if (!(value >= 0.0f))
        return 0.0f;
    return value <= 1.0f ? value : 1.0f;
}

}  // namespace

/** pongBallInstance::DeletingDestructor @ 0x8227F990 | size: 0x98 */
pongBallInstance* pongBallInstance::DeletingDestructor(int flags) {
    m_pVtable  = kBallVtable;
    m_pVtableB = kBallVtableB;
    if (m_pAudio != 0)
        CallVirtual(GuestPtr<void>(m_pAudio), 0, 1);

    m_pVtableB = kBaseVtableB;
    pongCreatureInst_Cleanup(this);
    if (flags & 1)
        rage_free(this);
    return this;
}

/** pongBallInstance::DestructorThunk @ 0x82280890 | size: 0x8 — entry for the base at +0x50 */
pongBallInstance* pongBallInstance::DestructorThunk(void* baseB, int flags) {
    return reinterpret_cast<pongBallInstance*>(static_cast<uint8_t*>(baseB) - 0x50)
        ->DeletingDestructor(flags);
}

/** pongBallInstance::GetLastMatrix @ 0x82280028 | size: 0x8 */
vec3* pongBallInstance::GetLastMatrix() {
    return m_lastMatrix;
}

/** pongBallInstance::SetLastMatrix @ 0x82280030 | size: 0x40 */
void pongBallInstance::SetLastMatrix(const vec3* matrix) {
    for (int row = 0; row < 4; ++row)
        m_lastMatrix[row] = matrix[row];
}

/**
 * pongBallInstance::GetVelocity @ 0x8227FF38 | size: 0x78
 *
 * Velocity of the oldest predicted snapshot, zero without a prediction.
 */
void pongBallInstance::GetVelocity(vec3* outVelocity) {
    auto& prediction = Prediction();
    *outVelocity = prediction.m_count > 0 ? prediction.At(0).m_velocity : vec3{};
}

/** pongBallInstance::GetAngularVelocity @ 0x8227FFB0 | size: 0x78 — see GetVelocity */
void pongBallInstance::GetAngularVelocity(vec3* outVelocity) {
    auto& prediction = Prediction();
    *outVelocity = prediction.m_count > 0 ? prediction.At(0).m_angularVelocity : vec3{};
}

/** pongBallInstance::OnEnter @ 0x822C90D0 | size: 0x10 — calls slot 16, which is empty for the ball */
void pongBallInstance::OnEnter() {
    CallVirtual(this, 16);
}

/**
 * pongBallInstance::PrepareForActivation @ 0x8227FA28 | size: 0x20
 *
 * The simulator asks this before it activates the instance. Returns null, which
 * refuses, unless the last three arguments are all zero. They come from the
 * caller of pongBallInstance_4980_g; the first is the context of the hit.
 */
pongBallInstance* pongBallInstance::PrepareForActivation(void* /*outCollider*/, uint32_t unk1,
                                                         uint32_t unk2, uint32_t unk3) {
    return unk1 == 0 && unk2 == 0 && unk3 == 0 ? this : nullptr;
}

/**
 * pongBallInstance::ClassifyCollision @ 0x82280070 | size: 0x144
 *
 * otherTypeFlags: bit 0 paddle, bit 2 table and net, bit 3 player. The table
 * object's part 1 is the net; any other part counts as the table only if the
 * direction points up by more than 0.1.
 */
pongBallCollision pongBallInstance::ClassifyCollision(uint32_t otherTypeFlags, int32_t otherPart,
                                                      const vec3* direction) {
    pongBallCollision collision = BALL_HIT_UNKNOWN;
    const char* message = nullptr;
    if (otherTypeFlags & 1) {
        if (IsOnSideOf(0, m_position.z)) {
            collision = BALL_HIT_PADDLE_A;
            message   = "Ball collided with Paddle A";
        } else {
            collision = BALL_HIT_PADDLE_B;
            message   = "Ball collided with Paddle B";
        }
    } else if (otherTypeFlags & 4) {
        if (otherPart == 1) {
            collision = BALL_HIT_NET;
            message   = "Ball collided with net";
        } else if (direction->y > 0.1f) {  // @ 0x8202CFE8
            collision = BALL_HIT_TABLE;
            message   = "Ball collided with table";
        } else {
            message = "Ball collided with unknown";
        }
    } else if (otherTypeFlags & 8) {
        collision = BALL_HIT_PLAYER;
        message   = "Ball collided with player";
    }

    if (message && m_bLogCollisions)
        nop_8240E6D0(message);
    return collision;
}

/**
 * pongBallInstance::ProcessCollision @ 0x8227FA48 | size: 0x364
 *
 * Slot 24, called with the contacts of a hit. An unexpected collision (player
 * or unknown) hands the ball over to the physics. Table hits send message 1 or
 * 2, for the side of player 0 or 1, unless that side was hit within the last
 * five frames; player hits send 8 or 9 and other hits 10. The impact sound is
 * played for everything but the paddles, and like the net's reaction and the
 * table messages only without a prediction.
 */
void pongBallInstance::ProcessCollision(pongImpactList* impacts) {
    const pongImpact& impact = impacts->m_impacts[0];
    const pongImpact& last   = impacts->m_impacts[impacts->m_count - 1];
    const auto instanceOf = [&](int index) {
        return impacts->m_pInstance[index] ? impacts->m_pInstance[index] : last.m_pInstance[index];
    };

    // The other object is the first one, unless that is the ball itself.
    uint32_t other = instanceOf(0);
    int32_t part   = impact.m_part[0];
    void* material = impacts->GetMaterial(0, true);
    if (GuestPtr<void>(other) == this) {
        other    = instanceOf(1);
        part     = impact.m_part[1];
        material = impacts->GetMaterial(0, false);
    }

    const vec3 direction = {
        g_hitVectorFlip.x - impact.m_normal.x,
        g_hitVectorFlip.y - impact.m_normal.y,
        g_hitVectorFlip.z - impact.m_normal.z,
        g_hitVectorFlip._pad - impact.m_normal._pad,
    };
    const void* archetype = GuestPtr<void>(GuestPtr<pongPhysInst>(other)->m_pArchetype);
    const pongBallCollision collision =
        ClassifyCollision(FieldAt<uint32_t>(archetype, 0x10) & 0xD, part, &direction);

    if (collision > BALL_HIT_NET && m_bAllowActivation)
        ActivateBall(impacts);

    const vec3& impulse = impact.m_impulse;
    const float impactSquared =
        impulse.x * impulse.x + impulse.y * impulse.y + impulse.z * impulse.z;
    const float contactZ = impact.m_contactPoint[0].z;

    switch (collision) {
    case BALL_HIT_NET:
        if (Prediction().m_count == 0)
            HandleNetCollision();
        break;

    case BALL_HIT_PLAYER: {
        const float threshold = GuestPtr<pongBallAudio>(m_pAudio)->m_playerImpact * 0.0001f;  // @ 0x82079B18
        const int target      = IsOnSideOf(1, contactZ) ? 1 : 0;
        PostGameMessage(impactSquared > threshold ? 9 : 8, 1 << target, 0, nullptr);
        break;
    }

    case BALL_HIT_TABLE:
        if (Prediction().m_count == 0) {
            const int slot = IsOnSideOf(0, contactZ) ? 0 : 1;
            if (g_unk825CAEE0 - m_tableHitFrame[slot] > 5)
                PostGameMessage(slot == 0 ? 1 : 2, 0x80, 0, nullptr);
            m_tableHitFrame[slot] = g_unk825CAEE0;
        }
        break;

    default:
        PostGameMessage(10, 0x80, 0, nullptr);
        if (collision != BALL_HIT_UNKNOWN)
            return;
        break;
    }

    if (Prediction().m_count != 0)
        return;

    int soundIndex = 0;
    if (collision == BALL_HIT_UNKNOWN) {
        const char* name = ReadGuestPtr<const char>(material, 0x08);
        if (FieldAt<uint32_t>(material, 0x04) == kPongSurfaceMaterial) {
            soundIndex = FieldAt<int16_t>(material, 0x36);
            if (soundIndex < 0) {
                nop_8240E6D0("[pongBallInstance] got a material with a bad sound index: %s", name);
                soundIndex = 0;
            }
        } else {
            nop_8240E6D0("got a material that isn't a pongSurface::PONG_MATERIAL material: %s", name);
        }
    }
    GuestPtr<pongBallAudio>(m_pAudio)->PreImpact(impactSquared, collision, &m_position, soundIndex);
}

/**
 * pongNet_36E8 @ 0x822436E8 | size: 0x37C
 *
 * Starts the net's reaction to a hit at `position`. The velocity is scaled per
 * axis and by how close the position is to the middle of the net; it fades to
 * zero at the edges. Two samples (time, strength, fraction) are appended to the
 * ring at +0xE920 of the camera data, if the word at +0x68CF0 there is zero.
 * Does nothing while an earlier reaction is stronger than a quarter of the
 * full strength. The object type is only known from its use.
 */
void pongNet_36E8(void* net, float timeUntilHit, const vec3* position, const vec3* velocity) {
    struct Settings {
        uint8_t _pad00[0x20];      // +0x00
        float   m_margin[4];       // +0x20  low X, low Y, high X, high Y
        vec3    m_corner;          // +0x30
        vec3    m_oppositeCorner;  // +0x40
        float   m_velocityScale[3];  // +0x50
        uint8_t _pad5C[4];         // +0x5C
        float   m_edgeFade[2];     // +0x60  X, Y
        uint8_t _pad68[4];         // +0x68
        float   m_strength;        // +0x6C
    };
    static_assert(offsetof(Settings, m_strength) == 0x6C, "layout");

    constexpr float kShortestTime = 0.0002f;  // @ 0x82079B70, negated @ 0x82079F98
    if (timeUntilHit < kShortestTime && timeUntilHit > -kShortestTime)
        timeUntilHit = timeUntilHit < 0.0f ? -kShortestTime : kShortestTime;

    const Settings& settings = *ReadGuestPtr<Settings>(g_pGlobalClock, 0);
    float& strength = FieldAt<float>(net, 0xA0);
    if (strength > settings.m_strength * 0.25f)  // @ 0x825C8080
        return;

    vec3& hitPosition = FieldAt<vec3>(net, 0x80);
    vec3& hitVelocity = FieldAt<vec3>(net, 0x90);
    g_unk82619D00 = *velocity;
    hitPosition   = *position;
    hitVelocity   = *velocity;
    hitVelocity.x *= settings.m_velocityScale[0];
    hitVelocity.y *= settings.m_velocityScale[1];
    hitVelocity.z *= settings.m_velocityScale[2];

    // Everything below is relative to the middle of the net.
    const vec3& high = settings.m_corner;
    const vec3& low  = settings.m_oppositeCorner;
    const float middleX = (low.x + high.x) * 0.5f;
    const float middleY = (high.y + low.y) * 0.5f;
    const float highX = high.x - middleX, highY = high.y - middleY;
    const float lowX  = low.x - middleX,  lowY  = low.y - middleY;
    const float x = position->x - middleX, y = position->y - middleY;

    const float slopeX = std::fabs(settings.m_edgeFade[0] / ((highX - lowX) * 0.5f));
    const float slopeY = std::fabs(settings.m_edgeFade[1] / ((highY - lowY) * 0.5f));
    float fade = Clamp01((settings.m_margin[0] + highX - x) * slopeX);
    fade *= Clamp01(-((lowX - settings.m_margin[2] - x) * slopeX));
    fade *= Clamp01((settings.m_margin[1] + highY - y) * slopeY);
    fade *= Clamp01(-((lowY - settings.m_margin[3] - y) * slopeY));
    hitVelocity = { hitVelocity.x * fade, hitVelocity.y * fade, hitVelocity.z * fade,
                    hitVelocity._pad * fade };

    void* cameraData  = GuestPtr<void>(g_pReplayMgr);
    const float hitTime = FieldAt<float>(g_pongMatchTiming, 0x34) + timeUntilHit;
    const float before  = -__builtin_fmaf(timeUntilHit, g_blendCurveOffset, -hitTime);
    float& unkA4 = FieldAt<float>(net, 0xA4);
    unkA4 = 0.0f;
    const float firstSample[3] = { before, strength, 0.0f };
    if (FieldAt<uint32_t>(cameraData, 0x68CF0) == 0)
        game_D248(cameraData, firstSample);

    strength = settings.m_strength;
    const float secondSample[3] = {
        __builtin_fmaf(timeUntilHit, 0.005f, before), strength, unkA4,  // @ 0x8202D17C
    };
    if (FieldAt<uint32_t>(cameraData, 0x68CF0) == 0)
        game_D248(cameraData, secondSample);

    FieldAt<float>(net, 0xD4)   = 0.0f;
    FieldAt<uint8_t>(net, 0xD8) = 1;
}

/**
 * pongBallInstance::HandleNetCollision @ 0x8227FDB0 | size: 0x184
 *
 * Lets the net react to the ball with 1.5 times its velocity, unless byte
 * +0x240 of the game loop is set. The time passed along is the frame time
 * scaled by z / (z + velocity z), with z taken from the last matrix.
 */
void pongBallInstance::HandleNetCollision() {
    vec3 velocity = { 0.0f, 0.0f, 0.0f, 0.0f };
    const float frameTime = g_cm_frameTime;
    void* level = ReadGuestPtr<void>(g_phSimulatorPtr, 0x04);
    if (const pongPhysCollider* collider = ActiveCollider(level, m_levelIndex))
        velocity = collider->m_velocity;
    else
        CallVirtual(this, 4, &velocity);

    const float sum = CallVirtual<vec3*>(this, 2)[3].z + velocity.z;
    if (!(std::fabs(sum) > 1e-12f))  // @ 0x82079C58
        return;

    const float time = std::fabs(CallVirtual<vec3*>(this, 2)[3].z / sum) * frameTime;
    if (FieldAt<uint8_t>(g_pShell, 0x240))
        return;
    void* net = ReadGuestPtr<void>(g_pLevelMgr, 0x44);
    if (!net)
        return;

    constexpr float kVelocityScale = 1.5f;  // @ 0x825C9C8C
    velocity = { velocity.x * kVelocityScale, velocity.y * kVelocityScale,
                 velocity.z * kVelocityScale, velocity._pad * kVelocityScale };
    pongNet_36E8(net, time, &m_position, &velocity);
}

/**
 * pongBallInstance::HandleMessage @ 0x822803F0 | size: 0x4A0 (was pongBallInstance_rtti_7094_1)
 *
 * Slot 1 of the vtable at +0x50. Many messages only set what the ball can hit:
 * the bits are the values of pongBallCollision.
 */
void pongBallInstance::HandleMessage(void* baseB, const uint16_t* message) {
    auto* const ball = reinterpret_cast<pongBallInstance*>(static_cast<uint8_t*>(baseB) - 0x50);
    uint32_t& hitFlags = FieldAt<uint32_t>(GuestPtr<void>(ball->m_pArchetype), 0x14);
    const auto isInactive = [ball] {
        return (ReadGuestPtr<uint8_t>(GuestPtr<void>(g_playerManagerPtr), 0x1C)[ball->m_levelIndex] & 7) == 0;
    };
    const auto takeFromPhysics = [&](uint32_t flags) {
        if (isInactive())
            game_4B60(g_phSimulatorPtr, ball->m_levelIndex);
        hitFlags = flags;
    };
    switch (*message) {
    case 7:
        ball->HandleNetCollision();
        ball->m_netHitFrame = g_unk825CAEE0;
        break;
    case 1:
        ball->m_tableHitFrame[0] = g_unk825CAEE0;
        break;
    case 2:
        ball->m_tableHitFrame[1] = g_unk825CAEE0;
        break;
    case 17:
        hitFlags &= ~4u;
        break;
    case 18:
        hitFlags |= 4u;
        break;
    case 19:
        hitFlags &= ~1u;
        break;
    case 20:
        hitFlags |= 1u;
        break;
    case 15:
    case 0x849:
    case 0x2801:
        takeFromPhysics(0);
        break;
    case 0x83B:
    case 0x83C:
        takeFromPhysics(4);
        break;
    case 0x838:
        takeFromPhysics(0xFFFFFFFF);
        break;
    case 0x84B:
    case 0x2802:
    case 0x2803:
    case 0x86B:
        if (FieldAt<uint8_t>(g_pShell, 0x242)) {
            if (!isInactive())
                pongBallInstance_4980_g(g_phSimulatorPtr, ball->m_levelIndex, 0, 0, 0, 0);
            hitFlags = 0xFFFFFFFF;
        }
        break;
    case 16:
        hitFlags = 28;
        break;
    case 42:
        ball->m_bAllowActivation = 0;
        break;
    case 43:
    case 0x381F:
        ball->m_bAllowActivation = 1;
        break;
    case 0x3849:
        if (!ball->m_bAllowActivation) {
            ball->m_bAllowActivation = 1;
            ball->ActivateBall(nullptr);
        }
        break;
    default:
        break;
    }
}

/**
 * pongBallInstance::ActivateBall @ 0x822801B8 | size: 0x1A0
 *
 * Ends the prediction and hands the ball over to the physics with the velocity
 * of its last step. If called for a hit, the hit's list then refers to the new
 * collider. Sends message 0x25. Does nothing without a prediction.
 */
void pongBallInstance::ActivateBall(pongImpactList* impacts) {
    if (!m_bAllowActivation)
        nop_8240E6D0("Ball Activation Disabled");
    if (Prediction().m_count <= 0)
        return;

    if (LevelState(GuestPtr<void>(g_playerManagerPtr), m_levelIndex) != PH_STATE_ACTIVE)
        pongBallInstance_4980_g(g_phSimulatorPtr, m_levelIndex, 0, 0, 0, 0);

    // The original does not expect a null collider here.
    void* level = ReadGuestPtr<void>(g_phSimulatorPtr, 0x04);
    pongPhysCollider* collider = ActiveCollider(level, m_levelIndex);
    collider->SyncWithInstance();

    const vec3 position = m_position;
    const vec3& last    = CallVirtual<vec3*>(this, 2)[3];
    const vec3 velocity = {
        (position.x - last.x) * g_cm_frameRate,
        (position.y - last.y) * g_cm_frameRate,
        (position.z - last.z) * g_cm_frameRate,
        (position._pad - last._pad) * g_cm_frameRate,
    };
    CallVirtual(collider, 40, &velocity);

    if (impacts) {
        impacts->ReplaceWithCollider(collider, this);
        impacts->ComputeMaterialsAndVelocities();
    }

    game_3860(g_pBallPredictManager, 1, "pongBallInstance::ActivateBall");
    PostGameMessage(0x25, 0x40, 0, nullptr);
}

// ── pongBallAudio, pongBallHit ───────────────────────────────────────────

extern void audControl_Destructor(void* control);  // @ 0x82161568
namespace rage {
void ReleaseSingleton(void* object);               // @ 0x821A9420  rage::xmlNode destructor body
}

/**
 * pongBallAudio::Destruct @ 0x8228AC30 | size: 0x124
 *
 * Frees the items and their array and destroys the five sounds, last first.
 */
void pongBallAudio::Destruct() {
    constexpr uint32_t kBallAudioVtable = 0x82057CDC;
    constexpr uint32_t kSoundVtable     = 0x82035594;

    m_pVtable = kBallAudioVtable;
    if (m_pItems != 0) {
        const uint32_t* items = GuestPtr<uint32_t>(m_pItems);
        for (int32_t i = 0; i < m_itemCount; ++i)
            rage_free(GuestPtr<void>(items[i]));
        rage_free(GuestPtr<void>(m_pItems));
    }

    FieldAt<uint32_t>(m_spinSound, 0) = kSoundVtable;
    audControl_Destructor(m_spinSound);
    FieldAt<uint32_t>(m_rollSound, 0) = kSoundVtable;
    audControl_Destructor(m_rollSound);
    audControl_Destructor(m_focusSound);  // the original leaves this vtable alone
    FieldAt<uint32_t>(m_paddleSound, 0) = kSoundVtable;
    audControl_Destructor(m_paddleSound);
    FieldAt<uint32_t>(m_impactSound, 0) = kSoundVtable;
    audControl_Destructor(m_impactSound);
    m_pVtable = kDatBaseVtable;
}

/** pongBallAudio::ScalarDtor @ 0x8228ABE0 | size: 0x50 */
pongBallAudio* pongBallAudio::ScalarDtor(int flags) {
    Destruct();
    if (flags & 1)
        rage_free(this);
    return this;
}

/** pongBallHit::DeletingDestructor @ 0x822824A8 | size: 0x60 */
pongBallHit* pongBallHit::DeletingDestructor(int flags) {
    rage::ReleaseSingleton(m_node);
    m_pVtable = kDatBaseVtable;
    if (flags & 1)
        rage_free(this);
    return this;
}
