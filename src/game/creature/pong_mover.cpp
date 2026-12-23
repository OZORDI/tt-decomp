/**
 * pong_mover.cpp - pongMover, the root motion state of a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_mover.hpp"
#include "creature_internal.hpp"
#include "creature_slots.hpp"

#include "globals.h"

extern "C" float g_hitVectorFlip[4];                    // @ 0x82606750, zero; a vector is flipped as g_hitVectorFlip - v
extern void* g_pPlayerMgr;      // @ 0x82606430  MatchPlayerTable

/** Record of the character a player uses. */
struct CharacterRecord;
extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00 (was pg_9C00_g)
/** Two corners of a player's half of the court. */
extern "C" void gdGameData_GetPlayerArea(void* slots, int playerIndex, void* lower, void* upper);  // @ 0x821C9CD0 (was pongPlayer_9CD0_g)

extern uint8_t g_useDebugRestMatrix;    // @ 0x82606327, 0; the original name is not known
extern float g_debugRestMatrix[16];     // @ 0x82606910

struct CharacterRestInfo {
    uint8_t m_pad00[0xFC];    // +0x00
    float   m_rootHeight;     // +0xFC
    uint8_t m_pad100[4];      // +0x100
    uint8_t m_facesFarSide;   // +0x104  turned round when this differs from the court side
};

struct CharacterRecord {
    uint8_t                  m_pad00[0x2C];  // +0x00
    const CharacterRestInfo* m_restInfo;     // +0x2C
};

namespace {

constexpr uint32_t kMoverVtable = 0x820280DC;
constexpr float    kServeOffset = 0.25f;  // @ 0x825C8080, negated @ 0x8207A080

const CharacterRestInfo& RestInfo(uint32_t playerIndex) {
    return *((const CharacterRecord*)plrPlayerMgr_GetCharData(g_pGameData, playerIndex))->m_restInfo;
}

/** Half turn about the up axis: negates the x and z rows. */
void TurnRound(float* matrix) {
    for (int lane = 0; lane < 4; lane++) {
        matrix[lane] = g_hitVectorFlip[lane] - matrix[lane];
        matrix[8 + lane] = g_hitVectorFlip[lane] - matrix[8 + lane];
    }
}

}  // namespace

/** pongMover::InitFromResource @ 0x820CB5F0 | size: 0x90 (the resource constructor) */
void pongMover::InitFromResource(const uint32_t* relocation) {
    SetVtable(this, kMoverVtable);
    m_posX = 0.0f;
    m_posZ = 0.0f;
    for (float& value : m_unk18) {
        value = 0.0f;
    }
    m_inputX = 0.0f;
    m_inputZ = 0.0f;
    m_velocityX = 0.0f;
    m_velocityZ = 0.0f;
    m_flags = 1;
    m_unkE0 = 0;
    m_unkE4 = 0;

    if (m_creature) {
        const uint32_t address = (uint32_t)(uintptr_t)m_creature;
        m_creature = (pongCreature*)(uintptr_t)RelocateAddress(address, relocation);
    }
}

/** pongMover::Destroy @ 0x820C9EF8 | size: 0x48 [vtable slot 0] */
pongMover* pongMover::Destroy(int flags) {
    SetVtable(this, kMoverVtable);
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** pongMover::Reset @ 0x820C9F40 | size: 0x13C */
void pongMover::Reset(bool isLocalPlayer) {
    float rest[16];
    CalcInitMatrix(rest, this, isLocalPlayer);

    if (!m_creature) {
        nop_8240E6D0("WTF");
    } else if (((const MatchPlayerTable*)g_pPlayerMgr)->GetPlayer(m_playerIndex)) {
        pongCreature_7CE8_g(m_creature, "pongMover::Reset", rest, false, true, false);
    }

    m_posX = rest[12];
    m_posZ = rest[14];
    std::memset(m_unk18, 0, sizeof(m_unk18));
    m_inputX = 0.0f;
    m_inputZ = 0.0f;
    m_velocityX = 0.0f;
    m_velocityZ = 0.0f;
    m_flags &= 0xF9;
    std::memset(m_unk48, 0, sizeof(m_unk48));
    std::memset(m_unk60, 0, sizeof(m_unk60));
    m_unk74 = 1;
    m_unk78 = 0.0f;
    m_unk7C = 0.0f;
    m_unk84 = 0;
    m_unk85 = 0;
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
    std::memcpy(matrix, g_identityMatrixRef, 16 * sizeof(float));

    const CreatureSlots* slots = (const CreatureSlots*)g_pGameData;
    const uint32_t player = mover->m_playerIndex;

    if ((mover->m_flags & kUseRemoteRestMatrix) && !game_3C70(mover->m_remoteRestMatrix)) {
        const float* remote = mover->m_remoteRestMatrix;
        nop_8240E6D0("pongMover::CalcInitMatrix() - setting rest mtx to remote rest mtx [%f,%f,%f]",
                     (double)remote[12], (double)remote[13], (double)remote[14]);
        std::memcpy(matrix, remote, 16 * sizeof(float));
        if (RestInfo(player).m_facesFarSide != slots->m_courtSide[player]) {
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
    gdGameData_GetPlayerArea(g_pGameData, (int)player, lower, upper);

    matrix[13] = RestInfo(player).m_rootHeight;
    const uint8_t courtSide = slots->m_courtSide[player];
    matrix[14] = courtSide ? lower[2] : upper[2];
    if (isLocalPlayer) {
        matrix[12] = courtSide ? -kServeOffset : kServeOffset;
    }
    if (RestInfo(player).m_facesFarSide != courtSide) {
        TurnRound(matrix);
    }
}

/** game_3C70 @ 0x820C3C70 | size: 0xD4 */
uint8_t game_3C70(const float* matrix) {
    for (int row = 0; row < 4; row++) {
        for (int lane = 0; lane < 3; lane++) {
            if (!(matrix[4 * row + lane] == g_identityMatrixRef[4 * row + lane])) {
                return 0;
            }
        }
    }
    return 1;
}
