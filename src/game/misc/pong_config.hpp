/**
 * pong_config.hpp — region, language and product code of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/data/dat_base.hpp"

/** rage::atSingleton<pongConfig>, object at *0x8271A7C4  [vtable @ 0x820591F0], 0x50 bytes */
class pongConfig : public rage::datBase {
public:
    static constexpr int REGION_COUNT = 1;
    static constexpr int LANGUAGE_COUNT = 10;

    /** Makes the object. @ 0x822BFE88 */
    static void Create();
    /** Reads the options "region" and "lang" and puts the texts together. @ 0x82412A90 */
    void Init();

    const char* GetSaveFileName() const { return m_saveFileName; }

private:
    int32_t m_region = -1;                  // +0x04
    int32_t m_language = -1;                // +0x08
    // The parts of the product code; one of each for a region.
    const char* m_companyCodes[REGION_COUNT] = {"BA"};      // +0x0C
    const char* m_mediaCodes[REGION_COUNT] = {"SLUS"};      // +0x10
    const char* m_gameCodes[REGION_COUNT] = {"543"};        // +0x14
    const char* m_versionCodes[REGION_COUNT] = {"21"};      // +0x18
    const char* m_titles[REGION_COUNT] = {"PONG"};          // +0x1C  not used by Init
    char m_productCode[13] = {};            // +0x20  "BASLUS-54321"
    char m_saveFileName[33] = {};           // +0x2D
};

extern pongConfig* g_pConfig;               // @ 0x8271A7C4
