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

    uint8_t       m_pad04[0x0C];          // +0x04
    float         m_posX;                 // +0x10
    float         m_posZ;                 // +0x14
    float         m_unk18[6];             // +0x18  zeroed by Reset
    float         m_inputX;               // +0x30  wanted movement, seen by the player
    float         m_inputZ;               // +0x34
    float         m_velocityX;            // +0x38  the same for the movement of the creature
    float         m_velocityZ;            // +0x3C
    uint8_t       m_flags;                // +0x40
    uint8_t       m_pad41[3];             // +0x41
    uint32_t      m_playerIndex;          // +0x44
    float         m_unk48[4];             // +0x48  zeroed by Reset; [3] is the squared distance from m_posX and
                                          //        m_posZ at which the creature has arrived
    uint8_t       m_pad58[8];             // +0x58
    float         m_unk60[4];             // +0x60  zeroed by Reset
    pongCreature* m_creature;             // +0x70
    uint8_t       m_unk74;                // +0x74  set by Reset
    uint8_t       m_pad75[3];             // +0x75
    float         m_unk78;                // +0x78  zeroed by Reset
    float         m_unk7C;                // +0x7C  zeroed by Reset
    uint8_t       m_pad80[4];             // +0x80
    uint8_t       m_unk84;                // +0x84  zeroed by Reset
    uint8_t       m_unk85;                // +0x85  zeroed by Reset
    uint8_t       m_unk86;                // +0x86  zeroed by Reset
    uint8_t       m_pad87[9];             // +0x87
    float         m_remoteRestMatrix[16];  // +0x90
    float         m_unkD0[4];             // +0xD0  zeroed by Reset
    uint32_t      m_unkE0;                // +0xE0
    uint32_t      m_unkE4;                // +0xE4

    /** Returns the creature to its rest position and clears the motion state. @ 0x820C9F40 */
    void Reset(bool isLocalPlayer);

    /** Works out where the creature waits before play. @ 0x820CAC78 */
    static void CalcInitMatrix(float* matrix, const pongMover* mover, bool isLocalPlayer);
};

static_assert(sizeof(void*) != 4 || (offsetof(pongMover, m_posX) == 0x10 && offsetof(pongMover, m_unkE4) == 0xE4),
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
