/**
 * gm_ball_robot.hpp — The robot that serves balls in practice and training
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/match/pong_context.hpp"
#include "physics/ph_bound_layout.hpp"
#include "pong_ball.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/audio/aud_control.hpp"
#include "rage/data/dat_base.hpp"

class fxAmbient;

/** gmBallRobot — vtables @ 0x82032338 and, as pongMessageSink, 0x82032344. 0x250 bytes. */
class gmBallRobot : public rage::datBase, public pongMessageSink {
public:
    gmBallRobot();                                          // @ 0x82111F50
    ~gmBallRobot() override;                                // [0] @ 0x821120A8, as pongMessageSink 0x821129C8
    /** Finds the model of the robot once the level is there. */
    void OnMessage(const pongMessage* pMessage) override;   // pongMessageSink [1] @ 0x82112160

    /** Sets the shot that the robot plays without further settings. */
    void Reset();                                           // @ 0x82112370
    /** Holds the ball in the launcher and copies the shot to the one of player 1. */
    void Update();                                          // @ 0x82112508
    /** Starts to turn to the target of the shot. */
    void AimAtTarget();                                     // @ 0x821125F0
    /** Hits the ball, and starts to turn back. */
    void Launch();                                          // @ 0x82112710
    /** Gives the shot to player 1, whose shot the ball follows. */
    void ApplyShot() const;                                 // @ 0x821127F0
    /** Whether the last turn is over. */
    bool HasTurned() const;

    /** pongBallHitData has no constructor and destructor of its own yet. */
    struct Shot : pongBallHitData {
        Shot() { Construct(); }
        ~Shot();
    };

    alignas(16) Shot m_shot;                                // +0x010
    alignas(16) rage::audControl3d m_motorSound;            // +0x180
    bool m_isActive = true;                                 // +0x220

private:
    void UpdateAnimation();                                 // @ 0x82112870

    fxAmbient*        m_pCharacter = nullptr;               // +0x224  the one with the name "robot"
    AnimSkeleton*     m_pSkeleton = nullptr;                // +0x228
    AnimClip*         m_pReloadClip = nullptr;              // +0x22C
    AnimFrame*        m_pFrame = nullptr;                   // +0x230
    float             m_reloadTime = 0.0f;                  // +0x234  place in the clip
    bool              m_isReloading = false;                // +0x238
    AnimLocalBone*    m_pLauncherBone = nullptr;            // +0x23C  the bone "launcher00"
    const phMat44*    m_pLauncherMatrix = nullptr;          // +0x240  its matrix in the world
    float             m_turnTime = 0.0f;                    // +0x244
    float             m_toAngle = 0.0f;                     // +0x248
    float             m_fromAngle = 0.0f;                   // +0x24C
};

extern gmBallRobot* g_pBallRobot;                           // @ 0x826063A4
