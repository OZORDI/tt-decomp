/**
 * drill_config.hpp — settings of the training drills, read from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Field names are the XML attribute names the classes register. Every initial
 * value is the one the original constructor (inlined in the factories) stores.
 */
#pragma once

#include <cstdint>

#include "game/data/xml_data_node.hpp"

// Type ids, see xml_data_node.hpp.
enum : uint32_t {
    TYPE_TRAINING_DRILLS         = 0x825C6294,
    TYPE_TRAINING_DRILL_DATA     = 0x825C65A4,
    TYPE_DRILL_MOVEMENT_DATA     = 0x825C6BC4,
    TYPE_DRILL_SERVE_METER_DATA  = 0x825C6ED4,
    TYPE_DRILL_SERVING_DATA      = 0x825C71E4,
    TYPE_DRILL_RETURN_DATA       = 0x825C74F4,
    TYPE_DRILL_PLACEMENT_DATA    = 0x825C74F8,
    TYPE_DRILL_SOFT_SHOT_DATA    = 0x825C74FC,
    TYPE_DRILL_CHARGING_DATA     = 0x825C7500,
    TYPE_DRILL_SPIN_DATA         = 0x825C7504,
    TYPE_DRILL_FOCUS_SHOT_DATA   = 0x825C7508,
    TYPE_DRILL_COUNTER_SPIN_DATA = 0x825C750C,
    TYPE_DRILL_SMASH_DATA        = 0x825C7510,
};

/** The root element of training_drills.xml; its children are the settings of the drills. [vtable 0x82040F24] */
struct gdTrainingDrills : public xmlDataNode {
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DE200
    void RegisterFields() override {}               // [21]
    const char* GetTypeName() const override;       // [22] @ 0x821DE248
};

struct drillTarget {
    float x = 0.0f;     // -1..1 across the table
    float y = 0.0f;
};

/** Settings every drill has. [vtable 0x82040F8C], 0x60 bytes. The constructor is 0x821DE330. */
struct gdTrainingDrillData : public xmlDataNode {
    static constexpr int kRobotTargetCount = 3;

    int32_t     m_totalNumTries = 10;       // +0x10
    int32_t     m_minNumSuccesses = 5;      // +0x14
    float       m_minBallSpeed = 0.0f;      // +0x18
    float       m_maxBallSpeed = 0.0f;      // +0x1C
    float       m_minBallSpin = 0.0f;       // +0x20
    float       m_maxBallSpin = 0.0f;       // +0x24
    int32_t     m_kickPitchOffset = 0;      // +0x28
    int32_t     m_tableTargetSetId = -1;    // +0x2C  negative: no targets on the table
    bool        m_enableReticle = true;     // +0x30
    float       m_aimDelay = 1.0f;          // +0x34
    float       m_postPointDelay = 1.0f;    // +0x38
    int32_t     m_numEasyShots = 0;         // +0x3C
    float       m_probSameShot = 0.0f;      // +0x40
    char*       m_pUnlockDrillName = nullptr;  // +0x44  owned
    drillTarget m_robotTargets[kRobotTargetCount];  // +0x48

    ~gdTrainingDrillData() override;                // [0]  @ 0x821DFD90
    void PostLoadProperties() override;             // [2]  @ 0x821DE5C8 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DE2D8
    void RegisterFields() override;                 // [21] @ 0x821DE3C0
    const char* GetTypeName() const override;       // [22] @ 0x821DE320 (was GetKey)
};

/** [vtable 0x82040FF4], 0x7C bytes */
struct gdDrillMovementData : public gdTrainingDrillData {
    float m_targetRadius = 0.4f;        // +0x60
    float m_detectRadius = 0.3f;        // +0x64
    float m_verticalOffset = 0.02f;     // +0x68
    float m_drillTime = 90.0f;          // +0x6C
    float m_highestRankTime = 30.0f;    // +0x70
    float m_urgentTime = 10.0f;         // +0x74
    float m_targetHitTime = 0.7f;       // +0x78

    void PostLoadProperties() override;             // [2]  @ 0x821DEAC8 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DE898
    void RegisterFields() override;                 // [21] @ 0x821DE9C8
    const char* GetTypeName() const override;       // [22] @ 0x821DE8F0 (was GetKey)
};

/**
 * What the two serve classes share. The original has the same two functions in
 * both vtables, which the linker may also have merged; whether such a base
 * class existed is not known.
 */
struct gdDrillServeDataBase : public gdTrainingDrillData {
    float m_tryTime = 1.5f;             // +0x60

    void PostLoadProperties() override;             // [2]  @ 0x821DEE20 (was OnFieldsLoaded)
    void RegisterFields() override;                 // [21] @ 0x821DECE8
};

/** [vtable 0x8204105C], 0x64 bytes */
struct gdDrillServeMeterData : public gdDrillServeDataBase {
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DEC00
    const char* GetTypeName() const override;       // [22] @ 0x821DEC58 (was GetKey)
};

/** [vtable 0x820410C4], 0x64 bytes */
struct gdDrillServingData : public gdDrillServeDataBase {
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DED38
    const char* GetTypeName() const override;       // [22] @ 0x821DED90 (was GetKey)
};

/** [vtable 0x8204112C], 0x60 bytes */
struct gdDrillReturnData : public gdTrainingDrillData {
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DEE70
    const char* GetTypeName() const override;       // [22] @ 0x821DEEC8 (was GetKey)
};

/** [vtable 0x82041194], 0x60 bytes */
struct gdDrillPlacementData : public gdTrainingDrillData {
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DEF48
    const char* GetTypeName() const override;       // [22] @ 0x821DEFA0 (was GetKey)
};

/** [vtable 0x820411FC], 0x74 bytes */
struct gdDrillSoftShotData : public gdTrainingDrillData {
    int32_t m_numSpinShots = 5;                 // +0x60
    int32_t m_maxSameShotInARow = 3;            // +0x64
    float   m_minPrimarySpin = 0.9f;            // +0x68
    float   m_maxSecondaryTopBackSpin = 0.1f;   // +0x6C
    float   m_maxSecondaryLeftRightSpin = 0.0f; // +0x70

    void PostLoadProperties() override;             // [2]  @ 0x821DF200 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DF020
    void RegisterFields() override;                 // [21] @ 0x821DF130
    const char* GetTypeName() const override;       // [22] @ 0x821DF078 (was GetKey)
};

/** [vtable 0x82041264], 0x78 bytes */
struct gdDrillChargingData : public gdTrainingDrillData {
    float   m_drillTime = 90.0f;            // +0x60
    float   m_chargePerFrame = 1.0f;        // +0x64  percent
    int32_t m_minNumFullCharges = 5;        // +0x68
    int32_t m_hiRankNumFullCharges = 10;    // +0x6C
    float   m_urgentTime = 10.0f;           // +0x70
    bool    m_chargeValCarriesOver = true;  // +0x74

    void PostLoadProperties() override;             // [2]  @ 0x821DF520 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DF330
    void RegisterFields() override;                 // [21] @ 0x821DF448
    const char* GetTypeName() const override;       // [22] @ 0x821DF388 (was GetKey)
};

/** Fields of the spin and focus shot drills; the note at gdDrillServeDataBase applies. */
struct gdDrillSpinDataBase : public gdTrainingDrillData {
    float m_minSpin = 0.5f;             // +0x60
    float m_probSameSpin = 0.1f;        // +0x64

    void RegisterFields() override;                 // [21] @ 0x821DF898
};

/** [vtable 0x820412CC], 0x68 bytes */
struct gdDrillSpinData : public gdDrillSpinDataBase {
    void PostLoadProperties() override;             // [2]  @ 0x821DF700 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DF610
    const char* GetTypeName() const override;       // [22] @ 0x821DF668 (was GetKey)
};

/** [vtable 0x82041334], 0x68 bytes */
struct gdDrillFocusShotData : public gdDrillSpinDataBase {
    void PostLoadProperties() override;             // [2]  @ 0x821DF910 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DF7A8
    const char* GetTypeName() const override;       // [22] @ 0x821DF800 (was GetKey)
};

/** [vtable 0x8204139C], 0x74 bytes */
struct gdDrillCounterSpinData : public gdTrainingDrillData {
    float m_minSpin = 0.4f;                     // +0x60
    float m_probSameSpin = 0.1f;                // +0x64
    float m_minPrimarySpin = 0.9f;              // +0x68
    float m_maxSecondaryTopBackSpin = 0.1f;     // +0x6C
    float m_maxSecondaryLeftRightSpin = 0.0f;   // +0x70

    void PostLoadProperties() override;             // [2]  @ 0x821DFB90 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DF9B8
    void RegisterFields() override;                 // [21] @ 0x821DFAC8
    const char* GetTypeName() const override;       // [22] @ 0x821DFA10 (was GetKey)
};

/** [vtable 0x82041404], 0x60 bytes */
struct gdDrillSmashData : public gdTrainingDrillData {
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DFCB8
    const char* GetTypeName() const override;       // [22] @ 0x821DFD10 (was GetKey)
};
