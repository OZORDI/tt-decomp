/**
 * gd_itz_data.hpp — how fast the players get "in the zone" (ITZ): itzdata.xml
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/data/dat_base.hpp"
#include "xml_data_node.hpp"
#include "xml_tree.hpp"

/** Changes of the focus meter.  [vtable @ 0x8204A934], 0x24 bytes */
struct gdITZData : public rage::xmlNodeStruct {
    float m_baseHitDelta = 0.0f;                    // +0x10  "BaseHitDelta"
    float m_baseLosePointDelta = 0.0f;              // +0x14  "BaseLosePointDelta"
    float m_baseITZSwingCost = 0.0f;                   // +0x18  "BaseITZSwingCost"
    float m_partialITZMultiplier = 1.0f;               // +0x1C  "PartialITZMultiplier"
    float m_baseMaxITZSwingCost = -1000.0f;            // +0x20  "BaseMaxITZSwingCost"

    static constexpr uint32_t kTypeId = 0x825C5C60;

    ~gdITZData() override {}                        // [0]  @ 0x822131A8 (deleting)
    void PostLoadProperties() override;             // [2]  @ 0x822133C8
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82213208
    void AddValues() override;                 // [21] @ 0x82213308
    const char* GetTypeName() const override { return "gdITZData"; }    // [22] @ 0x82213250
};

/** rage::atSingleton<gdITZDataMgr>, object at *0x8271A39C  [vtable @ 0x8203CEA0], 0x18 bytes */
class gdITZDataMgr : public rage::datBase {
public:
    ~gdITZDataMgr() override {}                     // [0] @ 0x821CA958 (deleting)

    void Load();                                    // expanded inline in gdGameData::Load

    XmlTree m_tree;                                 // +0x04
    gdITZData* m_pData = nullptr;                   // +0x14  the root of the document
};

extern gdITZDataMgr* g_pITZDataMgr;                 // @ 0x8271A39C
