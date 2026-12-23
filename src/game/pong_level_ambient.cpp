/**
 * pong_level_ambient.cpp - the ambient light of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/level/lvl_level_mgr.hpp"
#include "game/pong_shell.hpp"
#include "graphics/grc_effect.hpp"
#include "pong_level_view.hpp"

static constexpr int kSideCount = 6;    // of the cube of ambient light: +x, -x, +y, -y, +z, -z

FXLHANDLE g_ambientSideVars[kSideCount];    // @ 0x82606380
FXLHANDLE g_ambientFalloffVar;                               // @ 0x82606398

namespace {

constexpr int32_t kLoopStateWithoutLevel = 8;    // of g_pShell

void LookupVars() {
    static const char* const kSideNames[kSideCount] = {
        "ambXPos", "ambXNeg", "ambYPos", "ambYNeg", "ambZPos", "ambZNeg",
    };
    for (int side = 0; side < kSideCount; ++side) {
        g_ambientSideVars[side] = grcEffect::LookupGlobalVar(kSideNames[side], true);
    }
    g_ambientFalloffVar = grcEffect::LookupGlobalVar("ambYFalloff", true);
}

}  // namespace

bool pongShowsFrontEndLevel() {
    return static_cast<const pongShell*>(g_pShell)->m_bClearColor;
}

int32_t pongGetCurrentLevelIndex() {
    return pongShowsFrontEndLevel() ? g_pLevelDataManager->m_frontEndLevel
                                    : static_cast<const lvlLevelMgr*>(g_pLevelMgr)->m_currentLevel;
}

/** pongLevel_SetAmbientCube @ 0x820FFF78 | size: 0x6C4 (was game_FF78) */
void pongLevel_SetAmbientCube(int group) {
    const gdLevelData* level = nullptr;
    if (static_cast<const pongShell*>(g_pShell)->m_currentState != kLoopStateWithoutLevel) {
        level = pongGetCurrentLevel();
    }
    if (g_ambientSideVars[0] == 0) {
        LookupVars();
    }
    if (level == nullptr) {
        return;
    }

    const gdLevelData::LightSettings& settings = level->m_lightSettings[group];
    const FXLConstant* const colors[kSideCount] = {
        &settings.m_ambientPosX, &settings.m_ambientNegX, &settings.m_ambientPosY,
        &settings.m_ambientNegY, &settings.m_ambientPosZ, &settings.m_ambientNegZ,
    };
    for (int side = 0; side < kSideCount; ++side) {
        if (g_ambientSideVars[side] == 0) {
            continue;
        }
        const float scale = level->m_onFireAmounts[group] * level->m_onFireAmbIncrease + 1.0f;
        FXLConstant color = *colors[side];
        color.f[0] *= scale;
        color.f[1] *= scale;
        color.f[2] *= scale;
        grcEffect::SetGlobalVar(g_ambientSideVars[side], color);
    }
    if (g_ambientFalloffVar != 0) {
        // The other two components are not set in the original either.
        const FXLConstant falloff = {{2.0f, 0.2f}};
        grcEffect::SetGlobalVar(g_ambientFalloffVar, falloff);
    }
}
