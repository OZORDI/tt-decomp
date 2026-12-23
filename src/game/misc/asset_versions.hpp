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
struct assetVersions : xmlDataNode {
    uint32_t m_level;                // +0x10  "Level"
    uint32_t m_levelAmbient;         // +0x14  "LvlAmbient"
    uint32_t m_charAmbient;          // +0x18  "CharAmbient"
    uint32_t m_frontEnd;             // +0x1C  "FrontEnd"
    uint32_t m_pauseMenu;            // +0x20  "PauseMenu"
    uint32_t m_dialogMenu;           // +0x24  "DialogMenu"
    uint32_t m_hud;                  // +0x28  "HUD"
    uint32_t m_loadingScreen;        // +0x2C  "LoadingScreen"
    uint32_t m_creditsScreen;        // +0x30  "CreditsScreen"
    uint32_t m_leaderboard;          // +0x34  "Leaderboard"
    uint32_t m_bootScreen;           // +0x38  "BootScreen"
    uint32_t m_legalScreen;          // +0x3C  "LegalScreen"
    uint32_t m_propPaddle;           // +0x40  "PropPaddle"
    uint32_t m_crowdAmbient;         // +0x44  "CrowdAmbient"
    uint32_t m_instCrowdAmbient;     // +0x48  "InstCrowdAmbient"
    uint32_t m_charViewMenu;         // +0x4C  "CharViewMenu"
    uint32_t m_trainingPopUp;        // +0x50  "TrainingPopUp"
    uint32_t m_trainingHud;          // +0x54  "TrainingHUD"
    uint32_t m_subTitleHud;          // +0x58  "SubTitleHUD"
    uint32_t m_listHud;              // +0x5C  "ListHUD"
    uint32_t m_shellHud;             // +0x60  "ShellHUD"
    uint32_t m_controllerHud;        // +0x64  "ControllerHUD"
    uint32_t m_unlocksHud;           // +0x68  "UnlocksHUD"

    ~assetVersions() override;  // [0]  @ 0x82227FE8
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x82228048
    void RegisterFields() override;  // [21] @ 0x82227D30
    const char* GetTypeName() const override;  // [22] @ 0x82228090
};

/** assetVersionsChar [vtable @ 0x8204E764] — version shared by all characters. */
struct assetVersionsChar : xmlDataNode {
    uint32_t m_character;            // +0x10  "Character"

    ~assetVersionsChar() override;  // [0]  @ 0x82228198
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x822281F8
    void RegisterFields() override;  // [21] @ 0x82228178
    const char* GetTypeName() const override;  // [22] @ 0x82228240
};

/** assetVersionsCharSpecific [vtable @ 0x8204E7CC] — versions for one named character. */
struct assetVersionsCharSpecific : xmlDataNode {
    char* m_pName;                   // +0x10  "Name"; owned
    uint32_t m_version;              // +0x14  "Version"
    uint32_t m_lowResVersion;        // +0x18  "LowResVer"

    ~assetVersionsCharSpecific() override;  // [0]  @ 0x82228360
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x822283C8
    void RegisterFields() override;  // [21] @ 0x822282D0
    const char* GetTypeName() const override;  // [22] @ 0x82228410
};

/** The versions of the characters, filled when the versions are loaded at 0x822284A8. */
enum { kMaxCharacterVersions = 15, kCharacterVersionNameSize = 0x20 };
extern char    g_characterVersionNames[kMaxCharacterVersions][kCharacterVersionNameSize];   // @ 0x825F35D0
extern int32_t g_characterVersions[kMaxCharacterVersions][2];                               // @ 0x825F37B0  by level of detail
extern int32_t g_characterVersionCount;                                                     // @ 0x82606558

/** The version of the resource of a character's model. @ 0x822288C8 */
int32_t assetVersions_GetCharacterVersion(const char* modelName, int32_t levelOfDetail);
