/**
 * host_ball_test.cpp — lets the ball fall and fly without a match
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A match needs characters, and their files cannot be used yet. With TT_BALL_TEST=1 this
 * puts the ball of the scene over the top of the table in the menu, gives it a velocity and lets the physics of the game
 * run, 1/60 s after 1/60 s. The log tells the way, so that it can be compared with what a ball does. The table and the
 * ball have stand-in shapes without a material: how high the ball jumps says nothing about the real game.
 */

#include "platform/host_ball_test.hpp"

#include <cstdio>
#include <cstdlib>

#include "game/ball/pong_ball.hpp"
#include "game/ball/pong_ball_internal.hpp"
#include "game/player/pong_player_internal.hpp"
#include "physics/ph_archetype.hpp"
#include "physics/ph_collider.hpp"
#include "physics/ph_demo_world.hpp"
#include "physics/ph_field_access.hpp"
#include "physics/ph_world.hpp"

extern gmBallNode* g_activeBallNodePtr;             // @ 0x82606570
extern void* g_physicsSystem;                       // @ 0x82606568  the current phDemoWorld

namespace {

constexpr int kFirstFrame = 120;        // of the menu, when all has settled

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
        const phVec4& speed = collider->m_velocity;
        const bool hasBounced = lastFall < 0.0f && speed.y > 0.0f;
        if (hasBounced || step % stepsPerLine == 0) {
            std::fprintf(stderr, "[ball] %3d: %.4f %.4f %.4f, %.3f %.3f %.3f m/s%s\n", step, now.x, now.y, now.z, speed.x,
                         speed.y, speed.z, hasBounced ? ", bounced" : "");
        }
        lastFall = speed.y;
    }
    simulator->Deactivate(ball->m_levelIndex);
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
    std::fprintf(stderr, "[ball] end\n");
}
