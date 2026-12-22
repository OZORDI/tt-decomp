/**
 * asset_versions.hpp — Asset version records read from the game's XML data
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <stdint.h>

/**
 * assetVersions [vtable @ 0x8204E6FC]
 *
 * One version number per kind of asset. The comments give the XML name each
 * field is registered under.
 */
struct assetVersions {
    uint8_t m_base[0xC];             // +0x04  data-node base class (vtable is +0x00)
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

    virtual ~assetVersions();                     // [0]  @ 0x82227FE8
    virtual bool IsType(uint32_t typeId) const;   // [20] @ 0x82228048
    virtual void RegisterFields();                // [21] @ 0x82227D30
    virtual const char* GetTypeName() const;      // [22] @ 0x82228090
};

/** assetVersionsChar [vtable @ 0x8204E764] — version shared by all characters. */
struct assetVersionsChar {
    uint8_t m_base[0xC];             // +0x04
    uint32_t m_character;            // +0x10  "Character"

    virtual ~assetVersionsChar();                 // [0]  @ 0x82228198
    virtual bool IsType(uint32_t typeId) const;   // [20] @ 0x822281F8
    virtual void RegisterFields();                // [21] @ 0x82228178
    virtual const char* GetTypeName() const;      // [22] @ 0x82228240
};

/** assetVersionsCharSpecific [vtable @ 0x8204E7CC] — versions for one named character. */
struct assetVersionsCharSpecific {
    uint8_t m_base[0xC];             // +0x04
    char* m_pName;                   // +0x10  "Name"; owned
    uint32_t m_version;              // +0x14  "Version"
    uint32_t m_lowResVersion;        // +0x18  "LowResVer"

    virtual ~assetVersionsCharSpecific();         // [0]  @ 0x82228360
    virtual bool IsType(uint32_t typeId) const;   // [20] @ 0x822283C8
    virtual void RegisterFields();                // [21] @ 0x822282D0
    virtual const char* GetTypeName() const;      // [22] @ 0x82228410
};
