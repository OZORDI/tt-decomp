/**
 * gd_hit_tuning.hpp — how far the game bends a hit: ballfudge.xml and motionrange.xml
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/data/dat_base.hpp"
#include "xml_data_node.hpp"
#include "xml_tree.hpp"

/** How far the path of the ball may be moved to meet the racket.  [vtable @ 0x8203E8FC] */
struct gdBallFudgeData : public rage::xmlNodeStruct {
    float m_minFudgeDist = 0.1f;                    // +0x10  "MinFudgeDist"
    float m_maxFudgeDist = 0.3f;                    // +0x14  "MaxFudgeDist"
    float m_distPerSecond = 0.15f;                  // +0x18  "DistPerSecond"

    static constexpr uint32_t kTypeId = 0x825C7550;

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821D9CC0
    void AddValues() override;                 // [21] @ 0x821D9D08
    const char* GetTypeName() const override { return "gdBallFudgeData"; }    // [22] @ 0x821D9C10
};

/** gdBallFudgeMgr  [vtable @ 0x8203E960] — at g_ballTuning */
class gdBallFudgeMgr : public rage::datBase {
public:
    static constexpr int kHitZoneCount = 19;

    XmlTree m_tree;                                 // +0x04
    gdBallFudgeData* m_pByHitZone[kHitZoneCount] = {};  // +0x14

    ~gdBallFudgeMgr() override {}                   // [0] @ 0x821CA450 (deleting)

    void Load();                                    // @ 0x821D9D90
};

/**
 * A rounded rectangle on the ground for the motion of a player: an area to stay in or an obstacle to stay
 * out of. All its children must agree as well.  [vtable @ 0x8203E9BC]
 */
struct gdMotionRange : public rage::xmlNodeStruct {
    bool m_passIfInside = true;                     // +0x10  "PassIfInside", false for an obstacle
    float m_radius = 0.0f;                          // +0x14  "Radius"
    float m_posX = 0.0f;                            // +0x18  "PosX"
    float m_posZ = 0.0f;                            // +0x1C  "PosZ"
    float m_sizeX = 0.0f;                           // +0x20  "SizeX"
    float m_sizeZ = 0.0f;                           // +0x24  "SizeZ"

    static constexpr uint32_t kTypeId = 0x825C754C;

    ~gdMotionRange() override {}                    // [0]  @ 0x821DA008 (deleting)
    void PostLoadProperties() override;             // [2]  @ 0x821DA240
    void PostLoadChildren() override;               // [3]  @ 0x821DA280
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DA118
    void AddValues() override;                 // [21] @ 0x821DA160
    const char* GetTypeName() const override { return "gdMotionRange"; }      // [22] @ 0x821DA068

    /** True if a point is allowed by this range and everything below it. @ 0x821DA2A0 */
    bool IsPointAllowed(float x, float z) const;
    /** True if a point is at least m_radius away from the rectangle. @ 0x821DA3C8 */
    bool IsPointClear(float x, float z) const;
};

/** rage::atSingleton<gdMotionRangeMgr>, object at *0x8271A30C  [vtable @ 0x8203CF80], 0x18 bytes */
class gdMotionRangeMgr : public rage::datBase {
public:
    ~gdMotionRangeMgr() override {}                 // [0] @ 0x821CA4C0 (deleting)

    void Load();                                    // expanded inline in gdGameData::Load

    XmlTree m_tree;                                 // +0x04
    gdMotionRange* m_pFirst = nullptr;              // +0x14  the others are its siblings
};

extern gdMotionRangeMgr* g_pMotionRangeMgr;  // @ 0x8271A30C
extern gdBallFudgeMgr* g_ballTuning;  // @ 0x8271A300  gdBallFudgeMgr
