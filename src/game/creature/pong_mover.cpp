/**
 * pong_mover.cpp - pongMover, the root motion state of a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_mover.hpp"
#include "creature_internal.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/player/player_char_data.hpp"
#include "rage/misc/rage_cm_types.hpp"

extern void* g_pPlayerMgr;      // @ 0x82606430

extern uint8_t g_useDebugRestMatrix;    // @ 0x82606327, 0; the original name is not known
extern float g_debugRestMatrix[16];     // @ 0x82606910

namespace {

constexpr float kServeOffset = 0.25f;  // @ 0x825C8080, negated @ 0x8207A080

/** Half turn about the up axis: negates the x and z rows. */
void TurnRound(float* matrix) {
    const float* const flip = &g_hitVectorFlip.x;  // a vector is flipped as g_hitVectorFlip - v
    for (int lane = 0; lane < 4; lane++) {
        matrix[lane] = flip[lane] - matrix[lane];
        matrix[8 + lane] = flip[lane] - matrix[8 + lane];
    }
}

}  // namespace

/** pongMover::pongMover @ 0x820CB5F0 | size: 0x90 */
pongMover::pongMover(const rage::ResourceMap& map) {
    m_posX = 0.0f;
    m_posZ = 0.0f;
    for (float* value : {&m_timeLeft, &m_targetShare, &m_stickX, &m_stickZ, &m_lastStickX, &m_lastStickZ}) {
        *value = 0.0f;
    }
    m_inputX = 0.0f;
    m_inputZ = 0.0f;
    m_velocityX = 0.0f;
    m_velocityZ = 0.0f;
    m_flags = 1;
    m_steeringObject = 0;
    m_steeringCallback = 0;

    rage::Relocate(m_creature, map);
}

/** pongMover::~pongMover @ 0x820C9EF8 | size: 0x48 [vtable slot 0] */
pongMover::~pongMover() {}

/** pongMover::Reset @ 0x820C9F40 | size: 0x13C */
void pongMover::Reset(bool isLocalPlayer) {
    float rest[16];
    CalcInitMatrix(rest, this, isLocalPlayer);

    if (!m_creature) {
        rage_DebugLog("WTF");
    } else if (GetMatchPlayer(m_playerIndex)) {
        pongCreature_RequestTeleport(m_creature, "pongMover::Reset", rest, false, true, false);
    }

    m_posX = rest[12];
    m_posZ = rest[14];
    for (float* value : {&m_timeLeft, &m_targetShare, &m_stickX, &m_stickZ, &m_lastStickX, &m_lastStickZ}) {
        *value = 0.0f;
    }
    m_inputX = 0.0f;
    m_inputZ = 0.0f;
    m_velocityX = 0.0f;
    m_velocityZ = 0.0f;
    m_flags &= 0xF9;
    for (float* value : {&m_topSpeed, &m_topSpeedSquared, &m_arrivalRadius, &m_arrivalRadiusSquared}) {
        *value = 0.0f;
    }
    std::memset(m_previousPosition, 0, sizeof(m_previousPosition));
    m_isSpeedingUp = 1;
    m_speedUpTime = 0.0f;
    m_standingTime = 0.0f;
    m_usesSpeedUpAcceleration = 0;
    m_isStickIgnored = 0;
    m_unk86 = 0;
    std::memset(m_unkD0, 0, sizeof(m_unkD0));
}

/**
 * pongMover::CalcInitMatrix @ 0x820CAC78 | size: 0x29C
 *
 * In a network game the other machine may have sent a rest matrix; otherwise
 * the creature waits at the back of its half, and the local player's stands a
 * little to one side.
 */
void pongMover::CalcInitMatrix(float* matrix, const pongMover* mover, bool isLocalPlayer) {
    std::memcpy(matrix, &g_identityMatrix, sizeof(g_identityMatrix));

    const gdGameData* slots = g_pGameData;
    const uint32_t player = mover->m_playerIndex;

    if ((mover->m_flags & kUseRemoteRestMatrix) && !Matrix_IsIdentity(mover->m_remoteRestMatrix)) {
        const float* remote = mover->m_remoteRestMatrix;
        rage_DebugLog("pongMover::CalcInitMatrix() - setting rest mtx to remote rest mtx [%f,%f,%f]",
                      (double)remote[12], (double)remote[13], (double)remote[14]);
        std::memcpy(matrix, remote, 16 * sizeof(float));
        if (GetPlayerCharData(player).m_pCreature->m_bFacingDownNegZ != slots->m_bFarSide[player]) {
            TurnRound(matrix);
        }
        return;
    }

    if (isLocalPlayer && g_useDebugRestMatrix) {
        std::memcpy(matrix, g_debugRestMatrix, 16 * sizeof(float));
        return;
    }

    alignas(16) float lower[4];
    alignas(16) float upper[4];
    g_pGameData->GetPlayerArea((int)player, lower, upper);

    matrix[13] = GetPlayerCharData(player).m_pCreature->m_rootPosY;
    const uint8_t courtSide = slots->m_bFarSide[player];
    matrix[14] = courtSide ? lower[2] : upper[2];
    if (isLocalPlayer) {
        matrix[12] = courtSide ? -kServeOffset : kServeOffset;
    }
    if (GetPlayerCharData(player).m_pCreature->m_bFacingDownNegZ != courtSide) {
        TurnRound(matrix);
    }
}

/** Matrix_IsIdentity @ 0x820C3C70 (was game_3C70) | size: 0xD4 */
uint8_t Matrix_IsIdentity(const float* matrix) {
    for (int row = 0; row < 4; row++) {
        const float* const identityRow = &g_identityMatrix.m_aRows[row].x;
        for (int lane = 0; lane < 3; lane++) {
            if (!(matrix[4 * row + lane] == identityRow[lane])) {
                return 0;
            }
        }
    }
    return 1;
}
