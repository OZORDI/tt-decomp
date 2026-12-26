/**
 * asset_versions_load.cpp — reads the versions of the resource files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "asset_versions.hpp"

#include <cstring>

#include "game/data/xml_tree.hpp"
#include "rage/debug_log.h"
#include "rage/fiAssetManager.hpp"

extern "C" int snprintf(char* text, size_t size, const char* format, ...);

int32_t g_ambientCharVersion = 0;       // @ 0x82606500  "CharAmbient"
int32_t g_instCrowdVersion = 0;         // @ 0x82606508  "InstCrowdAmbient"
int32_t g_paddleVersion = 0;            // @ 0x82606530  "PropPaddle"
int32_t g_subTitleHudVersion = 0;       // @ 0x82606540  "SubTitleHUD"

extern int32_t g_sharedCharacterVersion;   // @ 0x82606548  "Character" in versions_char.xml, for all of them

namespace {

void UseAssetVersions(const assetVersions& versions) {
    g_levelVersion = versions.m_level;
    g_ambientVersion = versions.m_lvlAmbient;
    g_ambientCharVersion = versions.m_charAmbient;
    g_frontEndVersion = versions.m_frontEnd;
    g_pauseMenuVersion = versions.m_pauseMenu;
    g_dialogMenuVersion = versions.m_dialogMenu;
    g_matchHudVersion = versions.m_hud;
    g_loadingScreenVersion = versions.m_loadingScreen;
    g_creditsScreenVersion = versions.m_creditsScreen;
    g_leaderboardVersion = versions.m_leaderboard;
    g_bootScreenVersion = versions.m_bootScreen;
    g_legalScreenVersion = versions.m_legalScreen;
    g_paddleVersion = versions.m_propPaddle;
    g_crowdVersion = versions.m_crowdAmbient;
    g_instCrowdVersion = versions.m_instCrowdAmbient;
    g_charViewScreenVersion = versions.m_charViewMenu;
    g_trainingPopUpVersion = versions.m_trainingPopUp;
    g_trainingHudVersion = versions.m_trainingHud;
    g_subTitleHudVersion = versions.m_subTitleHud;
    g_listHudVersion = versions.m_listHud;
    g_shellHudVersion = versions.m_shellHud;
    g_controllerHudVersion = versions.m_controllerHud;
    g_unlocksHudVersion = versions.m_unlocksHud;
    // The comma in front of the last line makes that line the first argument, so that every number is shown one line
    // too low.
    rage_DebugLog("got asset version numbers:\n"
                  "          levels: %d\n"
                  "  level ambients: %d\n"
                  "   char ambients: %d\n"
                  "        frontend: %d\n"
                  "      pause menu: %d\n"
                  "     dialog menu: %d\n"
                  "             hud: %d\n"
                  "  loading screen: %d\n"
                  "   credit screen: %d\n"
                  "     leaderboard: %d\n"
                  "     boot screen: %d\n"
                  "    legal screen: %d\n"
                  "          paddle: %d\n"
                  "  crowd ambients: %d\n"
                  "  instance crowd: %d\n"
                  "     char viewer: %d\n"
                  "  training popup: %d\n"
                  "    training hud: %d\n"
                  "   sub title hud: %d\n"
                  "        list hud: %d\n"
                  "       shell hud: %d\n"
                  "  controller hud: %d\n",
                  "     unlocks hud: %d\n",
                  versions.m_level, versions.m_lvlAmbient, versions.m_charAmbient, versions.m_frontEnd,
                  versions.m_pauseMenu, versions.m_dialogMenu, versions.m_hud, versions.m_loadingScreen,
                  versions.m_creditsScreen, versions.m_leaderboard, versions.m_bootScreen, versions.m_legalScreen,
                  versions.m_propPaddle, versions.m_crowdAmbient, versions.m_instCrowdAmbient, versions.m_charViewMenu,
                  versions.m_trainingPopUp, versions.m_trainingHud, versions.m_subTitleHud, versions.m_listHud,
                  versions.m_shellHud, versions.m_controllerHud, versions.m_unlocksHud);
}

void UseCharacterVersions(const assetVersionsChar& versions) {
    g_sharedCharacterVersion = versions.m_character;
    for (const xmlNode* node = versions.m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(assetVersionsCharSpecific::kTypeId)) {
            continue;
        }
        const auto* const character = static_cast<const assetVersionsCharSpecific*>(node);
        // As in the original there is no check for more than kMaxCharacterVersions.
        // The name itself is the format, as in the original.
        snprintf(g_characterVersionNames[g_characterVersionCount], kCharacterVersionNameSize, character->m_pName);
        g_characterVersions[g_characterVersionCount][0] = character->m_version;
        g_characterVersions[g_characterVersionCount][1] = character->m_lowResVer;
        ++g_characterVersionCount;
    }
    rage_DebugLog("got character asset version numbers:");
    rage_DebugLog("%16s: %d", "Base", g_sharedCharacterVersion);
    for (int i = 0; i < g_characterVersionCount; ++i) {
        rage_DebugLog("%16s: %d(hi) %d(lo)", g_characterVersionNames[i], g_characterVersions[i][0], g_characterVersions[i][1]);
    }
}

}  // namespace

/**
 * LoadAssetVersions @ 0x822284A8 | size: 0x420
 *
 * The functions that create the nodes are 0x822280A0, 0x82228250 and 0x82228420, copies of CreateXmlNode.
 */
void LoadAssetVersions() {
    fiAssetManager_PushFolder(&g_assetManager, "$/");

    XmlTree versions;
    versions.AddNodeType<assetVersions>("assetVersions");
    versions.Load("versions.xml", 0, 1);
    XmlTree characterVersions;
    characterVersions.AddNodeType<assetVersionsChar>("assetVersionsChar");
    characterVersions.AddNodeType<assetVersionsCharSpecific>("assetVersionsCharSpecific");
    characterVersions.Load("versions_char.xml", 0, 1);

    // The original does not check that the files were there.
    if (versions.m_pRoot->IsType(assetVersions::kTypeId)) {
        UseAssetVersions(*static_cast<const assetVersions*>(versions.m_pRoot));
    }
    g_characterVersionCount = 0;
    std::memset(g_characterVersions, 0, sizeof(g_characterVersions));
    for (auto& name : g_characterVersionNames) {
        name[0] = '\0';
    }
    if (characterVersions.m_pRoot->IsType(assetVersionsChar::kTypeId)) {
        UseCharacterVersions(*static_cast<const assetVersionsChar*>(characterVersions.m_pRoot));
    }
    --g_assetManager.m_folderDepth;
}
