/**
 * pong_level_view.hpp — What drawing reads from the data of the current level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "graphics/grc_state.hpp"

/** Light from six directions. What the shaders get for each is the color times the strength of the level. */
struct pongAmbientCube {
    enum Side { kPositiveX, kNegativeX, kPositiveY, kNegativeY, kPositiveZ, kNegativeZ, kSideCount };

    uint8_t     m_unk00[0xC0];           // +0x00
    FXLConstant m_colors[kSideCount];    // +0xC0
};

/** One level of g_pLevelDataManager. Offsets are those of the original. */
struct pongLevelView {
    static constexpr int kLightGroupCount = 4;

    uint8_t       m_unk0000[0x80];
    float         m_fogColor[3];                       // +0x0080
    uint32_t      m_unk008C;
    float         m_fogStart;                          // +0x0090
    float         m_fogEnd;                            // +0x0094
    float         m_fogColorW;                         // +0x0098
    float         m_fogParamW;                         // +0x009C
    int32_t       m_floorBlurCount;                    // +0x00A0  of the reflection in the floor, see pongReflections
    float         m_floorFogHeight;                    // +0x00A4
    float         m_floorBrightness;                   // +0x00A8
    int32_t       m_tableBlurCount;                    // +0x00AC  the same for the table
    float         m_tableFogHeight;                    // +0x00B0
    float         m_tableBrightness;                   // +0x00B4
    uint8_t       m_unk00B8[0x18];
    grcLightGroup m_lights[kLightGroupCount];          // +0x00D0
    pongAmbientCube m_ambient[kLightGroupCount];       // +0x0950  see pongLevel_SetAmbientCube
    uint8_t       m_unk0DD0[0x10];
    grcLightGroup m_otherLights[kLightGroupCount];     // +0x0DE0  used instead where m_unk1660 is positive
    float         m_unk1660[kLightGroupCount];         // +0x1660
    float         m_unk1670;
    float         m_ambientScale;                      // +0x1674  times m_unk1660
    uint8_t       m_unk1678[0xC];
    float         m_exposure;                          // +0x1684
    float         m_brightPassThreshold;               // +0x1688
    float         m_brightPassOffset;                  // +0x168C
    float         m_middleGray;                        // +0x1690
    float         m_adaptationTime;                    // +0x1694
    float         m_bloomIntensity;                    // +0x1698
    uint32_t      m_unk169C;
    FXLConstant   m_colorCorrect;                      // +0x16A0
    FXLConstant   m_constAdd;                          // +0x16B0
    float         m_saturation;                        // +0x16C0
    uint32_t      m_unk16C4[3];
    FXLConstant   m_radialBlurScale;                   // +0x16D0
    float         m_gaussDeviation;                    // +0x16E0
    float         m_contrast;                          // +0x16E4
    uint8_t       m_unk16E8[0x18];
    int32_t       m_toneMapMode;                       // +0x1700  pongPostEffects::Mode
    bool          m_bShowsTargets;                     // +0x1704
    bool          m_bAdaptsLuminance;                  // +0x1705

    const grcLightGroup& GetLights(int group) const {
        return m_unk1660[group] > 0.0f ? m_otherLights[group] : m_lights[group];
    }
};
static_assert(offsetof(pongLevelView, m_otherLights) == 0xDE0, "wrong pongLevelView layout");
static_assert(offsetof(pongLevelView, m_bAdaptsLuminance) == 0x1705, "wrong pongLevelView layout");

extern "C" void* xmlNodeStruct_GetChild(void* registry, uint32_t key);    // @ 0x821DC2A0  a level
extern class gdLevelDataManager* g_pLevelDataManager;    // @ 0x8271A310
extern void* g_pLevelMgr;            // @ 0x82606564
extern void* g_pShell;               // @ 0x825EAB30

/** Number of the level that is shown; negative = none. */
inline int32_t pongGetCurrentLevelIndex() {
    const auto field = [](void* pObject, size_t offset) { return static_cast<uint8_t*>(pObject) + offset; };
    const bool usesDataManager = *reinterpret_cast<bool*>(field(g_pShell, 0x240));
    return *reinterpret_cast<int32_t*>(usesDataManager ? field(g_pLevelDataManager, 0x20) : field(g_pLevelMgr, 0x14));
}

/** The level that is shown, or null. */
inline pongLevelView* pongGetCurrentLevel() {
    const int32_t level = pongGetCurrentLevelIndex();
    return level >= 0 ? static_cast<pongLevelView*>(xmlNodeStruct_GetChild(g_pLevelDataManager, level)) : nullptr;
}

/** Gives the ambient light of a light group to the shaders. @ 0x820FFF78 */
void pongLevel_SetAmbientCube(int group);
