/**
 * inline_camera_internal.hpp — what the sources of the inline cinematics share
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cmath>

#include "game/data/gd_game_data.hpp"
#include "../data/player_slots.hpp"
#include "../player/pong_player_internal.hpp"
#include "../pong_shell.hpp"
#include "inline_cinematics.hpp"
#include "match_camera.hpp"
#include "pong_camera.hpp"

extern void* g_pCameraMgr;                   // @ 0x8260641C  pongCameraMgr
extern void* g_pMatchConfig;                 // @ 0x8271A32C  ActiveCamera
extern void* g_pPlayerMgr;                   // @ 0x82606430  its PlayerManagerView part
extern void* g_pInlineCinematics;            // @ 0x82606424  pongInlineCinematics
extern void* g_pIntensityMgr;                // @ 0x8271A308
extern "C" void nop_8240E6D0(const char* format, ...);    // debug text, compiled out

int32_t ActiveCamera_GetShot(void* pActiveCamera);       // @ 0x821E7D90  the shot in the set of shots in use

namespace inlineCinematicParts {

using pongGuest::FieldAt;
using pongGuest::ReadGuestPtr;
using rage::cmVec4;

inline float NotNegative(float value) {
    return -value >= 0.0f ? 0.0f : value;
}

/** Part of the object at *0x8271A308. */
struct IntensityView {
    uint8_t m_unk00[0x67];
    bool    m_unk67;                         // +0x67
    uint8_t m_unk68[2];
    bool    m_isEmoteWanted;                 // +0x6A  the point deserves an emotion
    bool    m_isMiniEmoteWanted;             // +0x6B
    uint8_t m_unk6C[0x31];
    bool    m_isBallInPlay;                  // +0x9D
};

inline const IntensityView& GetIntensity() {
    return *static_cast<const IntensityView*>(g_pIntensityMgr);
}

inline pongInlineCinematics* GetInlineCinematics() {
    return static_cast<pongInlineCinematics*>(g_pInlineCinematics);
}

inline CMtoCSAdapter* GetMatchCamera() {
    return static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pMatchCamera;
}

inline const pongShell& GetShell() {
    return *static_cast<const pongShell*>(g_pShell);
}

/** Of the picture, in frames per second. */
inline float GetFrameRate() {
    return GetShell().m_fRefreshRate;
}

inline bool IsCameraPosZ() {
    return GetMatchCamera()->m_isCameraPosZ;
}

/** The player at the end of the table with the camera, or the other one. */
inline int GetPlayerByDistance(bool isNear) {
    const int playerPosZ = g_pGameData->m_unk40[0] == 0;
    return IsCameraPosZ() == isNear ? playerPosZ : playerPosZ == 0;
}

inline const PlayerView* GetPlayer(int slot) {
    const PlayerManagerView* const pPlayers = static_cast<const PlayerManagerView*>(g_pPlayerMgr);
    return pPlayers->m_pPlayers[pPlayers->m_slotPlayers[slot]];
}

/** The two places that the game keeps for a player. */
inline const cmVec4& GetPlayerPosition(int slot) {
    return FieldAt<cmVec4>(GetPlayer(slot), 0x70);
}
inline const cmVec4& GetCreaturePosition(int slot) {
    return FieldAt<cmVec4>(GetPlayer(slot)->m_pUnk30, 0x50);
}

inline const pongTableDims& GetTable() {
    return *static_cast<const pongTableDims*>(g_pGlobalClock);
}

/** Both have the last of the three stages of "on fire". */
inline bool AreBothPlayersOnFire() {
    return g_pGameData->m_unkAC[0][2].m_isSet && g_pGameData->m_unkAC[1][2].m_isSet;
}

/** 0 up to but not including 1, from one of the generators of the game: value and carry. */
inline float NextRandomFraction(uint32_t* pState) {
    constexpr float kRandomScale = 1.0f / 8388608.0f;        // @ 0x82079E68
    const uint64_t product = static_cast<uint64_t>(pState[0]) * 0x5CDCFAA7u + pState[1];
    pState[0] = static_cast<uint32_t>(product);
    pState[1] = static_cast<uint32_t>(product >> 32);
    return static_cast<float>(pState[0] & 0x7FFFFF) * kRandomScale;
}

}  // namespace inlineCinematicParts
