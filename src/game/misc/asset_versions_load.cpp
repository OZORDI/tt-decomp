/**
 * asset_versions_load.cpp — reads the versions of the resource files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "asset_versions.hpp"

#include <cstring>

#include "game/data/xml_tree.hpp"
#include "rage/fiAssetManager.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);      // @ 0x8240E6D0, prints in a debug build
extern "C" int snprintf(char* text, size_t size, const char* format, ...);

// The address of its type information identifies a class, as in asset_versions.cpp.
static const uint32_t kAssetVersionsTypeId = 0x825C5864;
static const uint32_t kAssetVersionsCharTypeId = 0x825C5868;
static const uint32_t kAssetVersionsCharSpecificTypeId = 0x825C586C;

int32_t g_ambientCharVersion = 0;       // @ 0x82606500  "CharAmbient"
int32_t g_instCrowdVersion = 0;         // @ 0x82606508  "InstCrowdAmbient"
int32_t g_paddleVersion = 0;            // @ 0x82606530  "PropPaddle"
int32_t g_subTitleHudVersion = 0;       // @ 0x82606540  "SubTitleHUD"

extern int32_t g_sharedCharacterVersion;   // @ 0x82606548  "Character" in versions_char.xml, for all of them

namespace {

void UseAssetVersions(const assetVersions& versions) {
    g_levelVersion = versions.m_level;
    g_ambientVersion = versions.m_levelAmbient;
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
    // The original prints all of them: "got asset version numbers: ..."
}

void UseCharacterVersions(const assetVersionsChar& versions) {
    g_sharedCharacterVersion = versions.m_character;
    for (const xmlNode* node = versions.m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(kAssetVersionsCharSpecificTypeId)) {
            continue;
        }
        const auto* const character = static_cast<const assetVersionsCharSpecific*>(node);
        // As in the original there is no check for more than kMaxCharacterVersions.
        snprintf(g_characterVersionNames[g_characterVersionCount], kCharacterVersionNameSize, "%s", character->m_pName);
        g_characterVersions[g_characterVersionCount][0] = character->m_version;
        g_characterVersions[g_characterVersionCount][1] = character->m_lowResVersion;
        ++g_characterVersionCount;
    }
    nop_8240E6D0("got character asset version numbers:");
    nop_8240E6D0("%16s: %d", "Base", g_sharedCharacterVersion);
    for (int i = 0; i < g_characterVersionCount; ++i) {
        nop_8240E6D0("%16s: %d(hi) %d(lo)", g_characterVersionNames[i], g_characterVersions[i][0], g_characterVersions[i][1]);
    }
}

}  // namespace

/**
 * LoadAssetVersions @ 0x822284A8 | size: 0x420 (was rage_84A8)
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
    if (versions.m_pRoot->IsType(kAssetVersionsTypeId)) {
        UseAssetVersions(*static_cast<const assetVersions*>(versions.m_pRoot));
    }
    g_characterVersionCount = 0;
    std::memset(g_characterVersions, 0, sizeof(g_characterVersions));
    for (auto& name : g_characterVersionNames) {
        name[0] = '\0';
    }
    if (characterVersions.m_pRoot->IsType(kAssetVersionsCharTypeId)) {
        UseCharacterVersions(*static_cast<const assetVersionsChar*>(characterVersions.m_pRoot));
    }
    --g_assetManager.m_folderDepth;
}
