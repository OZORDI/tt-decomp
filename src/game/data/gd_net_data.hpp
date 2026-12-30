/**
 * gd_net_data.hpp — the nets of the tables and the props of the players
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/data/xml_enum_types.hpp"
#include "game/player/pong_player.hpp"
#include "platform/layout.h"
#include "gd_asset_data.hpp"

/** How the net of a table moves; m_pAssetName is the name of the table.  [vtable @ 0x820424CC], 0x90 bytes */
struct alignas(16) gdNetData : public gdAssetData {
    uint8_t m_paddingBeforeNetConstraints[4];          // +0x1C
    TT_HOST_ALIGNAS(16) float m_netConstraints[4] = {0.0f, 0.001f, 0.0f, 0.01f};   // +0x20  "NetConstraints": low X, low Y, high X, high Y
    vec3 m_netUpperLeft;                               // +0x30  "NetUpperLeft"
    vec3 m_netLowerRight;                              // +0x40  "NetLowerRight"
    vec3 m_netInitialDampVector;                       // +0x50  "NetInitialDampVector"
    float m_netLooseSize[2] = {1.0f, 1.0f};            // +0x60  "NetLooseSize"
    float m_netImpactTowardsCenterRate = 0.1f;         // +0x68  "NetImpactTowardsCenterRate"
    float m_netInitialImpact = 0.7f;                   // +0x6C  "NetInitialImpact"
    float m_netSwingFrequency = 15.0f;                 // +0x70  "NetSwingFrequency"
    float m_netDampening = 0.6f;                       // +0x74  "NetDampening"
    float m_netBallFriction = 0.2f;                    // +0x78  "NetBallFriction"
    float m_netBallElasticity = 0.25f;                 // +0x7C  "NetBallElasticity"
    float m_clearance = 0.05f;                      // +0x80  not in the file
    float m_bigBallClearance = 0.2f;                // +0x84  not in the file

    gdNetData();                                    //      @ 0x821EFEC8
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821EFFC8
    void AddValues() override;                 // [21] @ 0x821F0098
    const char* GetTypeName() const override;       // [22] @ 0x821F0020
};

/** [vtable @ 0x8204255C], 0x2C bytes */
class gdNetDataFile : public gdAssetDataFile {
public:
    ~gdNetDataFile() override {}                    // [0] @ 0x821F0200
    void AddNodeTypes() override;                   // [1] @ 0x821F0260
    void OnLoaded() override;                       // [3] @ 0x821F02D8
};

/** rage::atSingleton<gdNetDataMgr>, object at *0x8271A7D4  [vtable @ 0x82042534] */
class gdNetDataMgr : public gdAssetDataMgr {
public:
    gdNetDataMgr() : gdAssetDataMgr("gdNetDataMgr") {}
    ~gdNetDataMgr() override {}                     // [0] @ 0x821CA660
    void Init() override;                           // [3] @ 0x821F0370
    void Shutdown() override;                       // [4] @ 0x821F0400
    gdAssetDataFile* CreateFile() override;         // [5] @ 0x821F04C8

    /** Gives the table the net of the current level. @ 0x821F0410 */
    void SelectNet() const;
};

/** Something that the players hold.  [vtable @ 0x8204A364], 0x20 bytes */
struct gdPropData : public gdAssetData {
    class xmlNodeStructPropType;

    enum PropType : int32_t { PROP_NONE = -1, PROP_PADDLE = 0, PROP_BALL = 1 };

    int32_t m_propType = PROP_NONE;                 // +0x1C  "PropType"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82211380
    void AddValues() override;                 // [21] @ 0x82211478
    const char* GetTypeName() const override;       // [22] @ 0x822113D8
};
XML_ENUM_FIELD_TYPE(gdPropData::xmlNodeStructPropType, g_propTypeFieldType, 2);  // @ 0x825CB5BC, vtable @ 0x8204A3CC

/** [vtable @ 0x8204A3F4], 0x2C bytes */
class gdPropDataFile : public gdAssetDataFile {
public:
    ~gdPropDataFile() override {}                   // [0] @ 0x822114C8
    void AddNodeTypes() override;                   // [1] @ 0x82211528
    void OnLoaded() override;                       // [3] @ 0x822115A0
};

/** rage::atSingleton<gdPropDataMgr>, object at *0x8271A7D0  [vtable @ 0x8203CED4] */
class gdPropDataMgr : public gdAssetDataMgr {
public:
    gdPropDataMgr() : gdAssetDataMgr("gdPropDataMgr") {}
    ~gdPropDataMgr() override {}                        // of atSingleton @ 0x821CA600
    void Init() override;                           // [3] @ 0x82211638
    void Shutdown() override;                       // [4] @ 0x821F0400, shared code
    gdAssetDataFile* CreateFile() override;         // [5] @ 0x822116B0
};

extern gdNetDataMgr* g_pNetDataMgr;  // @ 0x8271A7D4  a gdNetDataMgr
extern gdPropDataMgr* g_pPropDataMgr;  // @ 0x8271A7D0  a gdPropDataMgr
