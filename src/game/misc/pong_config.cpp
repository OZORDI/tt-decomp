/**
 * pong_config.cpp — region, language and product code of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_config.hpp"

#include <cstring>

#include "rage/sys_param.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, empty in this build

pongConfig* g_pConfig = nullptr;                            // @ 0x8271A7C4

static sysParam s_regionOption("region");                   // @ 0x825D1C58
static sysParam s_languageOption("lang");                   // @ 0x825D1C6C

namespace {

/** Appends as much as fits. The original gives strncat the full size, which is enough for its texts. */
template <size_t SIZE>
void Append(char (&text)[SIZE], const char* more) {
    strncat(text, more, SIZE - 1 - strlen(text));
}

}  // namespace

/** pongConfig::Create @ 0x822BFE88 | size: 0x108 */
void pongConfig::Create() {
    g_pConfig = new pongConfig;
}

/** pongConfig::Init @ 0x82412A90 | size: 0x188 */
void pongConfig::Init() {
    int region = 0;
    if (s_regionOption.Get(region) && (region < 0 || region >= REGION_COUNT)) {
        region = 0;
    }
    m_region = region;
    rage_DebugLog("current region: %d", region);

    int language = 0;
    if (s_languageOption.Get(language) && (language < 0 || language >= LANGUAGE_COUNT)) {
        language = 0;
    }
    m_language = language;
    rage_DebugLog("current language: %d", language);

    Append(m_productCode, m_companyCodes[m_region]);
    Append(m_productCode, m_mediaCodes[m_region]);
    Append(m_productCode, "-");
    Append(m_productCode, m_gameCodes[m_region]);
    Append(m_productCode, m_versionCodes[m_region]);
    rage_DebugLog("current product code: %s", m_productCode);

    Append(m_saveFileName, "TableTennis.sav");
    rage_DebugLog("base save file name: %s", m_saveFileName);
}
