/**
 * gd_clip_data.hpp — the graphs of cameras in tune/camera/clips.xml
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A gdCameraDef is a graph. Its nodes, gdCameraInst, show a shot or another
 * graph; their gdCameraDest are the ways out, each with the event that takes
 * it. pongCamGovernor walks the graphs. Offsets and slot numbers are those of
 * the original.
 */
#pragma once

#include <cstdint>

#include "rage/data/dat_base.hpp"
#include "xml_node_types.hpp"

struct gdCameraDef;
struct gdCameraInst;
struct gdShotData;

/** gdEnvelope — how the speed of a replay changes while a graph runs.  [vtable @ 0x82049734] */
struct gdEnvelope final : public rage::xmlNodeStruct {
    static constexpr uint32_t kTypeId = 0x825C5EB4;

    // destructor                                   // [0]  @ 0x8220BB20, made by the compiler
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8220CA08
    void AddValues() override;                 // [21] @ 0x8220CB08
    const char* GetTypeName() const override;       // [22] @ 0x8220CA50

    float m_attack = -1.0f;                         // +0x10  "Attack", negative: use default values
    float m_decay = -1.0f;                          // +0x14  "Decay"
    float m_sustain = -1.0f;                        // +0x18  "Sustain"
    float m_release = -1.0f;                        // +0x1C  "Release"
    float m_aps = -1.0f;                            // +0x20  "APS"
    float m_timeWarp = 1.0f;                        // +0x24  "Timewarp"
    bool  m_animSpeedFactorCompensate = false;           // +0x28  "AnimSpeedFactorCompensate"
};

/** gdCameraDest — a way from one node to another.  [vtable @ 0x8204979C] */
struct gdCameraDest final : public rage::xmlNodeStruct {
    static constexpr uint32_t kTypeId = 0x825C5EA8;
    static constexpr float kNoTimeBias = 99999.0f;  // @ 0x82079B4C

    ~gdCameraDest() override;                       // [0]  @ 0x8220BBE8, body 0x8220BB80
    void PostLoadProperties() override;             // [2]  @ 0x8220BE70
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8220BC38
    void AddValues() override;                 // [21] @ 0x8220BD48
    const char* GetTypeName() const override;       // [22] @ 0x8220BC80

    /** Looks up the node it leads to, and reports nodes that cannot be left. @ 0x8220BEC8 */
    void Bind();

    char*         m_pCameraInstanceName = nullptr;        // +0x10  "CameraInstanceName"
    char*         m_pCondition = nullptr;           // +0x14  "Condition", a pattern; none: at the end of the shot
    char*         m_pAndCondition = nullptr;        // +0x18  "AndCondition"
    char*         m_pOrCondition = nullptr;         // +0x1C  "OrCondition"
    float         m_conditionTimeBias = kNoTimeBias;    // +0x20  "ConditionTimeBias"
    float         m_conditionParamU = 0.0f;         // +0x24  "ConditionParamU"
    float         m_conditionParamV = 0.0f;         // +0x28  "ConditionParamV"
    bool          m_dontCare = false;               // +0x2C  "Dontcare", the side of the table may stay the same
    char*         m_pAction = nullptr;              // +0x30  "Action"
    gdCameraInst* m_pTarget = nullptr;              // +0x34
    int32_t       m_reservedAfterTarget = 0;        // +0x38  only cleared, purpose unknown
};

/** gdCameraInst — a node.  [vtable @ 0x820496CC] */
struct gdCameraInst final : public rage::xmlNodeStruct {
    static constexpr uint32_t kTypeId = 0x825C5EAC;

    ~gdCameraInst() override;                       // [0]  @ 0x8220C068, body 0x8220C0B8
    void PostLoadProperties() override;             // [2]  @ 0x8220C2C0
    void PostLoadChildren() override;               // [3]  @ 0x8220C338
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8220C138
    void AddValues() override;                 // [21] @ 0x8220C230
    const char* GetTypeName() const override;       // [22] @ 0x8220C180

    /** Whether it is left when its shot is over: for a shot, what its graph says. @ 0x8220C450 */
    bool IsOneshot() const;

    int32_t                 m_index = -1;           // +0x10  position in the graph
    char*                   m_pName = nullptr;      // +0x14  "Name"
    char*                   m_pDefinitionName = nullptr;    // +0x18  "DefinitionName"
    bool                    m_shotDef = false;       // +0x1C  "ShotDef"
    xmlArray<gdCameraDest*> m_dests;                // +0x20
    union {                                         // +0x28  what "DefinitionName" refers to
        gdCameraDef* m_pDef = nullptr;
        gdShotData*  m_pShot;                       // if m_shotDef is set
    };
};

/** gdCameraDef — a graph.  [vtable @ 0x82049664] */
struct gdCameraDef final : public rage::xmlNodeStruct {
    static constexpr uint32_t kTypeId = 0x825C5EB0;
    static constexpr int kMaxPickOneOf = 22;

    ~gdCameraDef() override;                        // [0]  @ 0x8220C508, body 0x8220C558
    void PostLoadProperties() override;             // [2]  @ 0x8220C7A8
    void PostLoadChildren() override;               // [3]  @ 0x8220C838
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8220C5D0
    void AddValues() override;                 // [21] @ 0x8220C6D8
    const char* GetTypeName() const override;       // [22] @ 0x8220C618

    int32_t                 m_index = -1;           // +0x10  position in gdLogicalClipDataMgr::m_defs
    char*                   m_pName = nullptr;      // +0x14  "Name"
    bool                    m_isOneshot = false;    // +0x18  "Oneshot"
    int32_t                 m_pickOneOf = 0;        // +0x1C  "PickOneOf", above 0: how many nodes to choose from
    int32_t                 m_playerSide = -1;      // +0x20  "PlayerSide", -1 to 1
    char*                   m_pEntryCondition = nullptr;    // +0x24  "EntryCondition", a pattern
    int32_t                 m_unlockablePlayType = 0;       // +0x28  "UnlockablePlayType"
    gdEnvelope*             m_pEnvelope = nullptr;  // +0x2C
    xmlArray<gdCameraInst*> m_insts;                // +0x30
};

/** gdLogicalClipDataMgr — all of clips.xml. The object is at *0x8271A380.  [vtable @ 0x82049800] */
struct gdLogicalClipDataMgr : rage::datBase {
    ~gdLogicalClipDataMgr() override;               // [0] @ 0x8220CC08, body 0x8220CC58; of atSingleton @ 0x821CA898

    void AddNodeTypes();                            // @ 0x8220CCD0
    void Load();                                    // @ 0x8220CDF0

    /** The graph with this name, or null. @ 0x8220D0E0 */
    gdCameraDef* FindDef(const char* pName) const;

    XmlTree                m_tree;                    // +0x04
    xmlArray<gdCameraDef*> m_defs;                  // +0x14
};

extern gdLogicalClipDataMgr* g_pLogicalClipDataMgr;  // @ 0x8271A380  gdLogicalClipDataMgr: graphs of cameras
