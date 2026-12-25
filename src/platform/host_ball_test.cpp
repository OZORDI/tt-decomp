/**
 * host_ball_test.cpp — lets the ball fall and fly without a match
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A match needs characters, and their files cannot be used yet. With TT_BALL_TEST=1 this
 * puts the ball of the scene over the top of the table in the menu, gives it a velocity and lets the physics of the game
 * run, 1/60 s after 1/60 s. Then it asks the game for the path of a shot, which is what moves the ball in a match. The
 * log tells the way and every touch, so that it can be compared with what a ball does. The shapes, the material and the
 * elasticity of the shots are stand-ins: they say nothing about the values of the real game.
 */

#include "platform/host_ball_test.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game/ball/pong_ball.hpp"
#include "game/ball/pong_ball_internal.hpp"
#include "game/data/gd_net_data.hpp"
#include "game/pong_lerp_queue.hpp"
#include "game/table_dims.hpp"
#include "game/player/pong_player_internal.hpp"
#include "physics/ph_archetype.hpp"
#include "physics/ph_collider.hpp"
#include "physics/ph_contact_groups.hpp"
#include "physics/ph_demo_world.hpp"
#include "physics/ph_field_access.hpp"
#include "physics/ph_world.hpp"

extern gmBallNode* g_activeBallNodePtr;             // @ 0x82606570
extern void* g_physicsSystem;                       // @ 0x82606568  the current phDemoWorld

namespace {

constexpr int kFirstFrame = 120;        // of the menu, when all has settled
constexpr float kShotElasticity = 0.9f; // what most shots get, see pong_shot_speed.cpp

/** The exact numbers. A change of the last digit does not show in the lines for people. */
template <typename Vector>
void LogBits(const char* name, const char* what, const Vector& v) {
    const float lanes[3] = {v.x, v.y, v.z};
    uint32_t bits[3];
    std::memcpy(bits, lanes, sizeof(bits));
    std::fprintf(stderr, "[bits] %s: %s %08x %08x %08x\n", name, what, bits[0], bits[1], bits[2]);
}

const char* PartName(int32_t part) {
    return part == 0 ? "board" : part == 1 ? "net" : "other part";
}

/** Tells when the ball has run into something in the last step. Old contacts stay in the lists until there is a new one. */
void LogTouches(const rage::phSimulator* simulator, const pongBallInstance* ball, int step) {
    constexpr float kRest = 0.1f;       // m/s; a ball that lies still touches the table in every step
    static phVec4 s_lastSpeed = {};
    const rage::phContactGroups* const groups = simulator->Contacts();
    for (int32_t group = 0; group < groups->m_groupCount; ++group) {
        for (const rage::phContact* contact = phGuestPtr<rage::phContact>(groups->Groups()[group]); contact != nullptr;
             contact = contact->Next()) {
            const bool isFirst = phGuestPtr<const rage::phInst>(contact->m_pInst[0]) == ball;
            if (!isFirst && phGuestPtr<const rage::phInst>(contact->m_pInst[1]) != ball) {
                continue;
            }
            const phVec4& normal = contact->m_normal;
            const phVec4 speed = contact->m_relativeVelocity;
            const bool isNew = speed.x != s_lastSpeed.x || speed.y != s_lastSpeed.y || speed.z != s_lastSpeed.z;
            if (!isNew || std::fabs(phDot3(speed, normal)) < kRest) {
                continue;
            }
            s_lastSpeed = speed;
            std::fprintf(stderr, "[ball] %3d: touches the %s, normal %.3f %.3f %.3f, speed %.3f %.3f %.3f, depth %.4f, "
                         "friction %.3f, restitution %.3f\n", step, PartName(contact->m_part[isFirst ? 1 : 0]), normal.x,
                         normal.y, normal.z, speed.x, speed.y, speed.z, contact->m_depth, contact->m_friction,
                         contact->m_restitution);
        }
    }
}

void Fly(const char* name, const vec3& position, const vec3& velocity, int steps, int stepsPerLine) {
    auto* const world = static_cast<phDemoWorld*>(g_physicsSystem);
    auto* const ball = phGuestPtr<pongBallInstance>(g_activeBallNodePtr->m_pInstance);
    rage::phSimulator* const simulator = rage::phSimulator_Current();
    std::fprintf(stderr, "[ball] %s: from %.3f %.3f %.3f with %.2f %.2f %.2f m/s, step %.5f s\n", name, position.x, position.y,
                 position.z, velocity.x, velocity.y, velocity.z, g_cm_frameTime);

    rage::phInst_GetArchetype(ball)->m_includeFlags = 0xFFFFFFFF;
    ball->Position() = position;
    ball->SetLastMatrix(&ball->m_matrix);
    if (simulator->Level()->State(ball->m_levelIndex) != rage::PH_LEVEL_ACTIVE) {
        simulator->Activate(ball->m_levelIndex, 0, 0, 0, 0);
    }
    rage::phCollider* const collider = simulator->Level()->GetCollider(ball->m_levelIndex);
    if (collider == nullptr) {
        std::fprintf(stderr, "[ball] the simulator does not take the ball\n");
        return;
    }
    collider->ResetFromInstance();
    collider->SetVelocity(reinterpret_cast<const phVec4*>(&velocity));

    float lastFall = velocity.y;
    for (int step = 1; step <= steps; ++step) {
        world->BeginUpdate();
        world->Update();
        const vec3& now = ball->Position();
        if (simulator->Level()->State(ball->m_levelIndex) != rage::PH_LEVEL_ACTIVE) {
            std::fprintf(stderr, "[ball] %3d: %.4f %.4f %.4f, at rest\n", step, now.x, now.y, now.z);
            return;
        }
        LogTouches(simulator, ball, step);
        const phVec4& speed = collider->m_velocity;
        const bool hasBounced = lastFall < 0.0f && speed.y > 0.0f;
        if (hasBounced || step % stepsPerLine == 0) {
            std::fprintf(stderr, "[ball] %3d: %.4f %.4f %.4f, %.3f %.3f %.3f m/s%s\n", step, now.x, now.y, now.z, speed.x,
                         speed.y, speed.z, hasBounced ? ", bounced" : "");
        }
        lastFall = speed.y;
    }
    LogBits(name, "last position", ball->Position());
    LogBits(name, "last speed", collider->m_velocity);
    simulator->Deactivate(ball->m_levelIndex);
}

/** The path that the game computes after a hit. It does not use the simulator, only the shape of the table. */
void Predict(const char* name, const vec3& position, const vec3& velocity, const vec3& spin) {
    pongTableDims* const table = TableDims();
    gdBallPredictManager* const manager = g_pBallPredictManager;
    if (table == nullptr || manager == nullptr) {
        std::fprintf(stderr, "[path] %s: the table's data or the manager of the path is missing\n", name);
        return;
    }
    std::fprintf(stderr, "[path] %s: from %.3f %.3f %.3f with %.2f %.2f %.2f m/s, spin %.0f %.0f %.0f; table %.3f x %.3f at "
                 "%.3f\n", name, position.x, position.y, position.z, velocity.x, velocity.y, velocity.z, spin.x, spin.y,
                 spin.z, table->m_extentX, table->m_extentZ, table->m_surfaceY);

    if (table->m_pNet == nullptr) {
        // Only a match chooses the net of its level. This one has the values of the code.
        static const gdNetData* const s_pNet = new gdNetData;
        table->m_pNet = s_pNet;
    }
    if (table->m_friction == 0.0f) {
        table->m_friction = 1.0f;   // also from the level; this leaves the material's friction as it is
    }

    pongBallHitData& hit = g_playerShots[g_currentInputSlot].m_hit;
    hit.m_ballPos = position;
    hit.m_elasticity = kShotElasticity;
    hit.m_gamePace = 0.0f;
    hit.m_hitElapsedTime = 0.0f;
    hit.m_paddleVelocity = {};
    ballPredict::ProcessHit(&hit, &velocity, &spin, 0.0f, false, false);

    const auto& ring = manager->GetCorrectedPath()->m_queue.m_ring;
    for (int32_t i = 0; i < ring.m_count; ++i) {
        const gdBallPredictSample& sample = ring.At(i);
        if (i % 5 != 0 && !sample.m_isTableBounce && !sample.m_isNetHit && i != ring.m_count - 1) {
            continue;
        }
        std::fprintf(stderr, "[path] %3d: %.3f s, %.4f %.4f %.4f, %.3f %.3f %.3f m/s, spin %.0f %.0f %.0f%s%s\n", i,
                     sample.m_time, sample.m_position.x, sample.m_position.y, sample.m_position.z, sample.m_velocity.x,
                     sample.m_velocity.y, sample.m_velocity.z, sample.m_angularVelocity.x, sample.m_angularVelocity.y,
                     sample.m_angularVelocity.z, sample.m_isTableBounce ? ", touches the board" : "",
                     sample.m_isNetHit ? ", touches the net" : "");
    }
    if (ring.m_count > 0) {
        const gdBallPredictSample& last = ring.At(ring.m_count - 1);
        LogBits(name, "path, last position", last.m_position);
        LogBits(name, "path, last speed", last.m_velocity);
        LogBits(name, "path, last spin", last.m_angularVelocity);
    }
}

/** The flight that the search for a shot tries out, with the notes that it makes on the way. */
void Try(const char* name, const vec3& position, const vec3& velocity, const vec3& spin) {
    if (TableDims() == nullptr || TableDims()->m_pNet == nullptr) {
        std::fprintf(stderr, "[ball] %s: the table's data or its net is missing\n", name);
        return;
    }
    alignas(16) const vec3 target = {};
    alignas(16) vec3 end = {};
    alignas(16) pongShotFlight flight = {};
    g_playerShots[g_currentInputSlot].Simulate(&position, &velocity, &spin, &target, false, &end, false, &flight);
    std::fprintf(stderr, "[ball] %s: from %.3f %.3f %.3f with %.2f %.2f %.2f m/s; under the table %d, last place beside it "
                 "%.4f %.4f %.4f\n", name, position.x, position.y, position.z, velocity.x, velocity.y, velocity.z,
                 flight.m_isUnderTable, flight.m_edgeEntry.x, flight.m_edgeEntry.y, flight.m_edgeEntry.z);
    LogBits(name, "last place beside the table", flight.m_edgeEntry);
}

}  // namespace

void hostBallTest_Update() {
    static const bool isWanted = std::getenv("TT_BALL_TEST") != nullptr;
    static int frame = 0;
    if (!isWanted || ++frame != kFirstFrame || g_activeBallNodePtr == nullptr) {
        return;
    }
    Fly("fall on the table", {0.0f, 1.08f, 0.8f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, 120, 5);
    Fly("flight over the net", {0.2f, 1.0f, 1.3f, 0.0f}, {0.0f, 1.0f, -5.0f, 0.0f}, 60, 5);
    Fly("flight into the net", {0.0f, 0.83f, 0.6f, 0.0f}, {0.0f, 0.5f, -4.0f, 0.0f}, 60, 5);
    Predict("flight over the net", {0.2f, 1.0f, 1.3f, 0.0f}, {0.0f, 1.0f, -5.0f, 0.0f}, {});
    Predict("the same with topspin", {0.2f, 1.0f, 1.3f, 0.0f}, {0.0f, 1.0f, -5.0f, 0.0f}, {-100.0f, 0.0f, 0.0f, 0.0f});
    Predict("flight into the net", {0.0f, 0.83f, 0.6f, 0.0f}, {0.0f, 0.5f, -4.0f, 0.0f}, {});
    Predict("flight with spin around all axes", {-0.3f, 1.0f, 1.3f, 0.0f}, {0.8f, 1.2f, -5.0f, 0.0f},
            {-60.0f, 40.0f, 25.0f, 0.0f});
    // It comes in under the end of the table in the first step. The original's code (0x82284078) then keeps the place where
    // it starts: 0.2 0.5 1.4, in bits 3e4ccccd 3f000000 3fb33333.
    alignas(16) const vec3 behindTable = {0.2f, 0.5f, 1.4f, 0.0f};
    alignas(16) const vec3 inwards     = {0.0f, 2.0f, -4.0f, 0.0f};
    alignas(16) const vec3 noSpin      = {};
    Try("shot in under the end of the table", behindTable, inwards, noSpin);
    std::fprintf(stderr, "[ball] end\n");
}
