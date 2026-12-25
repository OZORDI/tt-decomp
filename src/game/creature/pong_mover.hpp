/**
 * pong_mover.hpp - pongMover, the root motion state of a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "rage/data/resource_map.hpp"

struct pongCreature;
struct vec3;

/** Vtable @ 0x820280DC. The field names after +0x44 are not confirmed by the original. */
struct pongMover {
    enum Flags : uint8_t {
        kUseRemoteRestMatrix = 1 << 4,
        kHasTarget           = 1 << 5,  // the creature is on its way to m_posX and m_posZ
    };

    /** For a mover that was loaded as a resource. @ 0x820CB5F0 */
    explicit pongMover(const rage::ResourceMap& map);
    virtual ~pongMover();                 // [0] @ 0x820C9EF8

    uint8_t       m_reservedAtStart[0x0C];  // +0x04  purpose unknown
    float         m_posX;                 // +0x10
    float         m_posZ;                 // +0x14
    float         m_timeLeft;             // +0x18  seconds to reach m_posX and m_posZ
    float         m_targetShare;          // +0x1C  share of the target in the movement, 0 or 1; the stick has the rest
    float         m_stickX;               // +0x20
    float         m_stickZ;               // +0x24
    float         m_lastStickX;           // +0x28  the last ones that were not 0
    float         m_lastStickZ;           // +0x2C
    float         m_inputX;               // +0x30  wanted movement, seen by the player
    float         m_inputZ;               // +0x34
    float         m_velocityX;            // +0x38  the same for the movement of the creature
    float         m_velocityZ;            // +0x3C
    uint8_t       m_flags;                // +0x40
    uint32_t      m_playerIndex;          // +0x44
    float         m_topSpeed;             // +0x48  on the way to m_posX and m_posZ
    float         m_topSpeedSquared;      // +0x4C
    float         m_arrivalRadius;        // +0x50  distance from m_posX and m_posZ at which the creature has arrived
    float         m_arrivalRadiusSquared; // +0x54
    uint8_t       m_paddingAfterArrivalRadius[8];  // +0x58
    float         m_previousPosition[4];  // +0x60  zeroed by Reset
    pongCreature* m_creature;             // +0x70
    uint8_t       m_isSpeedingUp;         // +0x74  set by Reset
    float         m_speedUpTime;          // +0x78  zeroed by Reset
    float         m_standingTime;         // +0x7C  zeroed by Reset
    float         m_stickIgnoredTime;     // +0x80  seconds without movement while m_isStickIgnored is set
    uint8_t       m_usesSpeedUpAcceleration;  // +0x84  zeroed by Reset
    uint8_t       m_isStickIgnored;       // +0x85  zeroed by Reset
    uint8_t       m_isStickForgotten;     // +0x86  see pongPlayer_ForgetStick; named by its use
    uint8_t       m_paddingAfterFlags[9];  // +0x87
    float         m_remoteRestMatrix[16];  // +0x90
    float         m_reservedVector[4];    // +0xD0  only cleared, together with m_isStickForgotten; purpose unknown
    uint32_t      m_steeringObject;       // +0xE0
    uint32_t      m_steeringCallback;     // +0xE4

    /** Returns the creature to its rest position and clears the motion state. @ 0x820C9F40 */
    void Reset(bool isServer);

    /** Works out where the creature waits before play. @ 0x820CAC78 */
    static void CalcInitMatrix(float* matrix, const pongMover* mover, bool isServer);
};

static_assert(sizeof(void*) != 4 || (offsetof(pongMover, m_posX) == 0x10 && offsetof(pongMover, m_steeringCallback) == 0xE4),
              "pongMover layout");

/** The velocity that leads to the target, see pong_mover_steering.cpp. @ 0x820CA640 */
vec3* pongMover_GetTargetVelocity(vec3* out, pongMover* mover);
/** The one that reaches it in the next step, or that of a callback. @ 0x820CA790 */
vec3* pongMover_GetDirectTargetVelocity(vec3* out, pongMover* mover);
/** @ 0x820CA390 */
void pongMover_UpdateSpeedUp(pongMover* mover);
/** Slows down before the edges of the area. @ 0x820CA488 */
void pongMover_LimitAtAreaEdge(const pongMover* mover, float* velocityX, float* velocityZ);

/** Compares the xyz part of all four rows with the identity matrix. @ 0x820C3C70 */
uint8_t Matrix_IsIdentity(const float* matrix);

extern uint8_t g_useDebugRestMatrix;  // @ 0x82606327  0; the original name is not known
extern float g_debugRestMatrix[16];  // @ 0x82606910

float pongMover_GetMaxSpeed(const pongMover* mover);                  // @ 0x820CB4D0
float pongMover_GetMaxAcceleration(const pongMover* mover);           // @ 0x820CB368
float pongMover_GetTargetShare(const pongMover* mover);               // @ 0x820CB598
void pongMover_UpdateVelocity(void* mover);                           // @ 0x820CA080
