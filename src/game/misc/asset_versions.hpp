/**
 * asset_versions.hpp — Asset version records read from the game's XML data
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <stdint.h>

#include "game/data/xml_data_node.hpp"

/**
 * assetVersions [vtable @ 0x8204E6FC]
 *
 * One version number per kind of asset. The comments give the XML name each
 * field is registered under.
 */
struct assetVersions : rage::xmlNodeStruct {
    static constexpr uint32_t kTypeId = 0x825C5864;  // address of the static that identifies the class

    uint32_t m_level = 0;                // +0x10  "Level"
    uint32_t m_lvlAmbient = 0;         // +0x14  "LvlAmbient"
    uint32_t m_charAmbient = 0;          // +0x18  "CharAmbient"
    uint32_t m_frontEnd = 0;             // +0x1C  "FrontEnd"
    uint32_t m_pauseMenu = 0;            // +0x20  "PauseMenu"
    uint32_t m_dialogMenu = 0;           // +0x24  "DialogMenu"
    uint32_t m_hud = 0;                  // +0x28  "HUD"
    uint32_t m_loadingScreen = 0;        // +0x2C  "LoadingScreen"
    uint32_t m_creditsScreen = 0;        // +0x30  "CreditsScreen"
    uint32_t m_leaderboard = 0;          // +0x34  "Leaderboard"
    uint32_t m_bootScreen = 0;           // +0x38  "BootScreen"
    uint32_t m_legalScreen = 0;          // +0x3C  "LegalScreen"
    uint32_t m_propPaddle = 0;           // +0x40  "PropPaddle"
    uint32_t m_crowdAmbient = 0;         // +0x44  "CrowdAmbient"
    uint32_t m_instCrowdAmbient = 0;     // +0x48  "InstCrowdAmbient"
    uint32_t m_charViewMenu = 0;         // +0x4C  "CharViewMenu"
    uint32_t m_trainingPopUp = 0;        // +0x50  "TrainingPopUp"
    uint32_t m_trainingHud = 0;          // +0x54  "TrainingHUD"
    uint32_t m_subTitleHud = 0;          // +0x58  "SubTitleHUD"
    uint32_t m_listHud = 0;              // +0x5C  "ListHUD"
    uint32_t m_shellHud = 0;             // +0x60  "ShellHUD"
    uint32_t m_controllerHud = 0;        // +0x64  "ControllerHUD"
    uint32_t m_unlocksHud = 0;           // +0x68  "UnlocksHUD"

    ~assetVersions() override;  // [0]  @ 0x82227FE8
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x82228048
    void AddValues() override;  // [21] @ 0x82227D30
    const char* GetTypeName() const override;  // [22] @ 0x82228090
};

/** Reads versions.xml and versions_char.xml into the numbers below. @ 0x822284A8 */
void LoadAssetVersions();

// Added to the first version of each kind of file.
extern "C" {
extern int32_t g_levelVersion;  // @ 0x826064F8
extern int32_t g_ambientVersion;            // @ 0x826064FC  in fx_ambient_mgr.cpp
extern int32_t g_ambientCharVersion;        // @ 0x82606500  in asset_versions_load.cpp; nothing uses it
extern int32_t g_crowdVersion;              // @ 0x82606504  in fx_ambient_mgr.cpp
extern int32_t g_instCrowdVersion;          // @ 0x82606508  in asset_versions_load.cpp; nothing uses it
extern int32_t g_frontEndVersion;  // @ 0x8260650C  numbers of the movies in versions.xml
extern int32_t g_pauseMenuVersion;  // @ 0x82606510  "PauseMenu" in versions.xml
extern int32_t g_dialogMenuVersion;  // @ 0x82606514  "DialogMenu" in versions.xml
extern int32_t g_matchHudVersion;  // @ 0x82606518  "HUD" in versions.xml
extern int32_t g_loadingScreenVersion;  // @ 0x8260651C  "LoadingScreen" in versions.xml
extern int32_t g_creditsScreenVersion;  // @ 0x82606520  "CreditsScreen" in versions.xml
extern int32_t g_leaderboardVersion;  // @ 0x82606524
extern int32_t g_bootScreenVersion;  // @ 0x82606528  "BootScreen" in versions.xml
extern int32_t g_legalScreenVersion;  // @ 0x8260652C  "LegalScreen" in versions.xml
extern int32_t g_paddleVersion;             // @ 0x82606530  in asset_versions_load.cpp
extern int32_t g_charViewScreenVersion;  // @ 0x82606534  "CharViewScreen" in versions.xml
extern int32_t g_trainingPopUpVersion;  // @ 0x82606538  "TrainingPopUp" in versions.xml
extern int32_t g_trainingHudVersion;  // @ 0x8260653C
extern int32_t g_subTitleHudVersion;        // @ 0x82606540  in asset_versions_load.cpp; nothing uses it
extern int32_t g_listHudVersion;  // @ 0x82606544
extern int32_t g_shellHudVersion;  // @ 0x8260654C  "ShellHUD" in versions.xml
extern int32_t g_controllerHudVersion;  // @ 0x82606550  "ControllerHUD"
extern int32_t g_unlocksHudVersion;  // @ 0x82606554  "UnlocksHUD"
}

/** assetVersionsChar [vtable @ 0x8204E764] — version shared by all characters. */
struct assetVersionsChar : rage::xmlNodeStruct {
    static constexpr uint32_t kTypeId = 0x825C5868;  // address of the static that identifies the class

    uint32_t m_character = 0;            // +0x10  "Character"

    ~assetVersionsChar() override;  // [0]  @ 0x82228198
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x822281F8
    void AddValues() override;  // [21] @ 0x82228178
    const char* GetTypeName() const override;  // [22] @ 0x82228240
};

/** assetVersionsCharSpecific [vtable @ 0x8204E7CC] — versions for one named character. */
struct assetVersionsCharSpecific : rage::xmlNodeStruct {
    static constexpr uint32_t kTypeId = 0x825C586C;  // address of the static that identifies the class

    char* m_pName = nullptr;          // +0x10  "Name"; owned
    uint32_t m_version = 0;              // +0x14  "Version"
    uint32_t m_lowResVer = 0;        // +0x18  "LowResVer"

    ~assetVersionsCharSpecific() override;  // [0]  @ 0x82228360
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x822283C8
    void AddValues() override;  // [21] @ 0x822282D0
    const char* GetTypeName() const override;  // [22] @ 0x82228410
};

/** The versions of the characters, filled when the versions are loaded at 0x822284A8. */
enum { kMaxCharacterVersions = 15, kCharacterVersionNameSize = 0x20 };
extern char    g_characterVersionNames[kMaxCharacterVersions][kCharacterVersionNameSize];   // @ 0x825F35D0
extern int32_t g_characterVersions[kMaxCharacterVersions][2];                               // @ 0x825F37B0  by level of detail
extern int32_t g_characterVersionCount;                                                     // @ 0x82606558

/** The version of the resource of a character's model. @ 0x822288C8 */
int32_t assetVersions_GetCharacterVersion(const char* modelName, int32_t levelOfDetail);
