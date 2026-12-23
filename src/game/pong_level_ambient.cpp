/**
 * pong_level_ambient.cpp - the ambient light of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/grc_effect.hpp"
#include "pong_level_view.hpp"

FXLHANDLE g_ambientSideVars[pongAmbientCube::kSideCount];    // @ 0x82606380
FXLHANDLE g_ambientFalloffVar;                               // @ 0x82606398

namespace {

constexpr int32_t kLoopStateWithoutLevel = 8;    // of g_pShell

void LookupVars() {
    static const char* const kSideNames[pongAmbientCube::kSideCount] = {
        "ambXPos", "ambXNeg", "ambYPos", "ambYNeg", "ambZPos", "ambZNeg",
    };
    for (int side = 0; side < pongAmbientCube::kSideCount; ++side) {
        g_ambientSideVars[side] = grcEffect::LookupGlobalVar(kSideNames[side], true);
    }
    g_ambientFalloffVar = grcEffect::LookupGlobalVar("ambYFalloff", true);
}

}  // namespace

/** pongLevel_SetAmbientCube @ 0x820FFF78 | size: 0x6C4 (was game_FF78) */
void pongLevel_SetAmbientCube(int group) {
    const pongLevelView* level = nullptr;
    if (*reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(g_pShell) + 0xC) != kLoopStateWithoutLevel) {
        level = pongGetCurrentLevel();
    }
    if (g_ambientSideVars[0] == 0) {
        LookupVars();
    }
    if (level == nullptr) {
        return;
    }

    for (int side = 0; side < pongAmbientCube::kSideCount; ++side) {
        if (g_ambientSideVars[side] == 0) {
            continue;
        }
        const float scale = level->m_unk1660[group] * level->m_ambientScale + 1.0f;
        FXLConstant color = level->m_ambient[group].m_colors[side];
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
