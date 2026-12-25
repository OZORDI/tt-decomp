/**
 * pong_ball.cpp — The ball's physics instance and what happens when it hits
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See also pong_ball_physics.cpp (colliders, impact list, simulator),
 * pong_ball_hit_data.cpp, pong_ball_node.cpp and gm_ball_robot.cpp.
 */

#include "pong_ball_audio.hpp"
#include "pong_ball_internal.hpp"

#include "game/pong_shell.hpp"
#include "game/camera/replay_data.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/level/lvl_table.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/pong_lerp_queue.hpp"
#include "physics/ph_world.hpp"
#include "game/match/event_targets.hpp"
#include "game/ball/pong_ball.hpp"
#include "physics/ph_math.hpp"
#include "rage/math/dot_product.hpp"
#include "rage/time_manager.hpp"

#include <cmath>
#include <cstring>

using namespace pongGuest;

const float g_floatConstant4 = -11.85f;  // @ 0x825C7600
pongBallInstance** g_gameBallStatePtr = nullptr;  // @ 0x8271A2F4

constexpr uint32_t kDatBaseVtable = 0x820276C4;


extern void gdBallPredictManager_ResetPrediction(void* gameState, int unused, const char* caller);  // @ 0x821D3860  clears the ball prediction

namespace {

pongRing<gdBallPredictSample, 120>& Prediction() {
    return g_pBallPredictManager->GetCorrectedPath()->m_queue.m_ring;
}

bool IsOnSideOf(int slot, float z) {
    return MatchSlots()->m_bFarSide[slot] == (z > 0.0f ? 1 : 0);
}

}  // namespace

/** pongBallInstance::~pongBallInstance @ 0x8227F990 | size: 0x98. The entry of the message sink is 0x82280890. */
pongBallInstance::~pongBallInstance() {
    delete m_pAudio;
}

/**
 * pongBallInstance::GetVelocity @ 0x8227FF38 | size: 0x78
 *
 * Velocity of the oldest predicted snapshot, zero without a prediction.
 */
void pongBallInstance::GetVelocity(phVec4* out) {
    auto& prediction = Prediction();
    reinterpret_cast<vec3&>(*out) = prediction.m_count > 0 ? prediction.At(0).m_velocity : vec3{};
}

/** pongBallInstance::GetAngVelocity @ 0x8227FFB0 | size: 0x78 — see GetVelocity */
void pongBallInstance::GetAngVelocity(phVec4* out) {
    auto& prediction = Prediction();
    reinterpret_cast<vec3&>(*out) = prediction.m_count > 0 ? prediction.At(0).m_angularVelocity : vec3{};
}

/**
 * pongBallInstance::PrepareForActivation @ 0x8227FA28 | size: 0x20
 *
 * The simulator asks this before it activates the instance. Returns null, which
 * refuses, if something has hit the ball.
 */
rage::phInst* pongBallInstance::PrepareForActivation(uint32_t* /*outCollider*/, const rage::phImpactList* impacts,
                                                     const rage::phImpact* impact,
                                                     const rage::phContact* contacts) {
    return impacts == nullptr && impact == nullptr && contacts == nullptr ? this : nullptr;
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
        if (IsOnSideOf(0, Position().z)) {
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
        rage_DebugLog(message);
    return collision;
}

/**
 * pongBallInstance::OnImpacts @ 0x8227FA48 | size: 0x364
 *
 * Slot 24, called with the contacts of a hit. An unexpected collision (player
 * or unknown) hands the ball over to the physics. Table hits send message 1 or
 * 2, for the side of player 0 or 1, unless that side was hit within the last
 * five frames; player hits send 8 or 9 and other hits 10. The impact sound is
 * played for everything but the paddles, and like the net's reaction and the
 * table messages only without a prediction.
 */
void pongBallInstance::OnImpacts(rage::phImpactList* impactList, rage::phInst* /*other*/) {
    auto* const impacts = reinterpret_cast<pongImpactList*>(impactList);
    const pongImpact& impact = impacts->m_impacts[0];
    const pongImpact& last   = impacts->m_impacts[impacts->m_count - 1];
    const auto instanceOf = [&](int index) {
        return impacts->m_pInstance[index] ? impacts->m_pInstance[index] : last.m_pInstance[index];
    };

    // The other object is the first one, unless that is the ball itself.
    uint32_t other = instanceOf(0);
    int32_t part   = impact.m_part[0];
    const rage::phMaterial* material = impacts->GetMaterial(0, true);
    if (GuestPtr<rage::phInst>(other) == this) {
        other    = instanceOf(1);
        part     = impact.m_part[1];
        material = impacts->GetMaterial(0, false);
    }

    const vec3 direction = {
        g_zeroVector.x - impact.m_normal.x,
        g_zeroVector.y - impact.m_normal.y,
        g_zeroVector.z - impact.m_normal.z,
        g_zeroVector.w - impact.m_normal.w,
    };
    const rage::phArchetype* archetype = rage::phInst_GetArchetype(GuestPtr<void>(other));
    const pongBallCollision collision =
        ClassifyCollision(archetype->m_typeFlags & 0xD, part, &direction);

    if (collision > BALL_HIT_NET && m_bAllowActivation)
        ActivateBall(impacts);

    const vec3& impulse = impact.m_impulse;
    const float impactSquared =
        rage::DotProduct3(impulse, impulse);
    const float contactZ = impact.m_contactPoint[0].z;

    switch (collision) {
    case BALL_HIT_NET:
        if (Prediction().m_count == 0)
            HandleNetCollision();
        break;

    case BALL_HIT_PLAYER: {
        const float threshold = m_pAudio->m_playerImpact * 0.0001f;  // @ 0x82079B18
        const int target      = IsOnSideOf(1, contactZ) ? 1 : 0;
        PostGameMessage(impactSquared > threshold ? 9 : 8, 1 << target, 0, nullptr);
        break;
    }

    case BALL_HIT_TABLE:
        if (Prediction().m_count == 0) {
            const int slot = IsOnSideOf(0, contactZ) ? 0 : 1;
            if (g_timeManager.m_frame - m_tableHitFrame[slot] > 5)
                PostGameMessage(slot == 0 ? 1 : 2, kEventToEveryone, 0, nullptr);
            m_tableHitFrame[slot] = g_timeManager.m_frame;
        }
        break;

    default:
        PostGameMessage(10, kEventToEveryone, 0, nullptr);
        if (collision != BALL_HIT_UNKNOWN)
            return;
        break;
    }

    if (Prediction().m_count != 0)
        return;

    int soundIndex = 0;
    if (collision == BALL_HIT_UNKNOWN) {
        const char* name = material->m_pName;
        if (material->m_type == pongSurface::PONG_MATERIAL) {
            soundIndex = static_cast<const pongSurface*>(material)->m_sndFx;
            if (soundIndex < 0) {
                rage_DebugLog("[pongBallInstance] got a material with a bad sound index: %s", name);
                soundIndex = 0;
            }
        } else {
            rage_DebugLog("got a material that isn't a pongSurface::PONG_MATERIAL material: %s", name);
        }
    }
    m_pAudio->PreImpact(impactSquared, collision, &Position(), soundIndex);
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
    const float frameTime = g_timeManager.m_frameTime;
    if (const rage::phCollider* collider = ActiveCollider(m_levelIndex))
        velocity = AsVec3(collider->m_velocity);
    else
        GetVelocity(reinterpret_cast<phVec4*>(&velocity));

    const float sum = GetLastMatrix()->row[3].z + velocity.z;
    if (!(std::fabs(sum) > 1e-12f))  // @ 0x82079C58
        return;

    const float time = std::fabs(GetLastMatrix()->row[3].z / sum) * frameTime;
    if (g_pShell->m_bClearColor)
        return;
    lvlTable* const table = g_pLevelMgr->m_pTable;
    if (!table)
        return;

    constexpr float kVelocityScale = 1.5f;  // @ 0x825C9C8C
    velocity = { velocity.x * kVelocityScale, velocity.y * kVelocityScale,
                 velocity.z * kVelocityScale, velocity.w * kVelocityScale };
    table->HitNet(time, Position(), velocity);
}

/**
 * pongBallInstance::Process @ 0x822803F0 | size: 0x4A0
 *
 * Slot 1 of the vtable at +0x50. Many messages only set what the ball can hit:
 * the bits are the values of pongBallCollision.
 */
void pongBallInstance::Process(const pongMessage* message) {
    uint32_t& hitFlags = Archetype()->m_includeFlags;
    const auto isInactive = [this] {
        return LevelState(m_levelIndex) == rage::PH_LEVEL_ACTIVE;
    };
    const auto takeFromPhysics = [&](uint32_t flags) {
        if (isInactive())
            rage::phSimulator_Current()->Deactivate(m_levelIndex);
        hitFlags = flags;
    };
    switch (message->m_id) {
    case 7:
        HandleNetCollision();
        m_netHitFrame = g_timeManager.m_frame;
        break;
    case 1:
        m_tableHitFrame[0] = g_timeManager.m_frame;
        break;
    case 2:
        m_tableHitFrame[1] = g_timeManager.m_frame;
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
    case msgGame::kEnterReplay:
    case msgCS::kSceneStart:
        takeFromPhysics(0);
        break;
    case msgGame::kEnterSwPInit:
    case msgGame::kEnterSwPAim:
        takeFromPhysics(4);
        break;
    case msgGame::kEnterSTAim:
        takeFromPhysics(0xFFFFFFFF);
        break;
    case msgGame::kExitReplay:
    case msgCS::kSceneEnd:
    case msgCS::kSceneBypass:
    case msgGame::kEnterSpectatorMode:
        if (g_pShell->m_bClearStencil) {
            if (!isInactive())
                rage::phSimulator_Current()->Activate(m_levelIndex, 0, 0, 0, 0);
            hitFlags = 0xFFFFFFFF;
        }
        break;
    case 16:
        hitFlags = 28;
        break;
    case 42:
        m_bAllowActivation = 0;
        break;
    case 43:
    case msgNet::kPointDeclaredReceived:
        m_bAllowActivation = 1;
        break;
    case msgNet::kTerminateRally:
        if (!m_bAllowActivation) {
            m_bAllowActivation = 1;
            ActivateBall(nullptr);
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
        rage_DebugLog("Ball Activation Disabled");
    if (Prediction().m_count <= 0)
        return;

    if (LevelState(m_levelIndex) != rage::PH_LEVEL_ACTIVE)
        rage::phSimulator_Current()->Activate(m_levelIndex, 0, 0, 0, 0);

    // The original does not expect a null collider here.
    rage::phCollider* collider = ActiveCollider(m_levelIndex);
    collider->TakeInstanceMotion();

    const vec3 position = Position();
    const vec3& last    = reinterpret_cast<const vec3&>(GetLastMatrix()->row[3]);
    const vec3 velocity = {
        (position.x - last.x) * g_timeManager.m_frameRate,
        (position.y - last.y) * g_timeManager.m_frameRate,
        (position.z - last.z) * g_timeManager.m_frameRate,
        (position.w - last.w) * g_timeManager.m_frameRate,
    };
    collider->SetVelocity(reinterpret_cast<const phVec4*>(&velocity));

    if (impacts) {
        impacts->ReplaceWithCollider(collider, this);
        impacts->ComputeMaterialsAndVelocities();
    }

    gdBallPredictManager_ResetPrediction(g_pBallPredictManager, 1, "pongBallInstance::ActivateBall");
    PostGameMessage(msgBall::kBecomesPhysical, kEventSendNow, 0, nullptr);
}

// ── pongBallHit ───────────────────────────────────────────

namespace rage {
void ReleaseSingleton(void* object);               // @ 0x821A9420  rage::xmlNode destructor body
}

/** pongBallHit::DeletingDestructor @ 0x822824A8 | size: 0x60 */
pongBallHit* pongBallHit::DeletingDestructor(int flags) {
    rage::ReleaseSingleton(m_node);
    m_pVtable = kDatBaseVtable;
    if (flags & 1)
        rage_free(this);
    return this;
}
