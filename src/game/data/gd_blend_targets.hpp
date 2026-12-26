/**
 * gd_blend_targets.hpp - how the bones of a face drive its blend shapes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The file named by gdCrData::m_blendShapes: gdBlendTargets has a child for
 * each blend shape of the model, and that a child for each bone that moves the
 * shape. pongBlendShapeController turns the pose into weights.
 */
#pragma once

#include "game/data/xml_enum_types.hpp"
#include "xml_data_node.hpp"

struct AnimSkeleton;
namespace rage {
class rmcDrawable;
}
using rage::rmcDrawable;

enum BlendTargetTypeId : uint32_t {
    TYPE_BLEND_TARGETS     = 0x825C769C,
    TYPE_BLEND_TARGET_NAME = 0x825C76A0,
    TYPE_BTGT_BONE_NAME    = 0x825C76A8,
};

/** Value of an angle limit that the file leaves out. */
constexpr float kNoAngleLimit = -999.0f;

/** Smallest and largest value of an angle, in any order. */
struct gdAngleRange {
    float m_a = kNoAngleLimit;
    float m_b = kNoAngleLimit;
};

/** A bone that moves a blend shape (vtable @ 0x8203D854, 0x60 bytes). */
struct gdBTgtBoneName : rage::xmlNodeStruct {
    class xmlNodeStructInterpFcnType;
    class xmlNodeStructAvgFcnType;

    char*        m_name = nullptr;        // +0x10  XML Name
    gdAngleRange m_degrees[3];            // +0x14  XML MinMaxAngX, MinMaxAngY, MinMaxAngZ
    int32_t      m_axisWeights[3] = { 1, 1, 1 };  // +0x2C  XML WeightX, WeightY, WeightZ
    int32_t      m_weight = 1;            // +0x38  XML Weight
    int32_t      m_interpFcn = -1;   // +0x3C  XML InterpFcn, 0 = LINEAR
    int32_t      m_avgFcn = -1;  // +0x40  XML AvgFcn, 0 = AVERAGE
    gdAngleRange m_radians[3];            // +0x44
    int32_t      m_boneIndex = -1;        // +0x5C

    static rage::xmlNodeStruct* Create();                 // @ 0x821D4BB8

    ~gdBTgtBoneName() override;                   // [0]  @ 0x821D05D8, shared
    void PostLoadProperties() override;           // [2]  @ 0x821D4DF8
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x821D4B60
    void AddValues() override;               // [21] @ 0x821D4C98
    const char* GetTypeName() const override;     // [22] @ 0x821D4BA8
};
XML_ENUM_FIELD_TYPE(gdBTgtBoneName::xmlNodeStructInterpFcnType, g_interpFunctionFieldType, 1);  // @ 0x825CB3D8, vtable @ 0x8203E040
XML_ENUM_FIELD_TYPE(gdBTgtBoneName::xmlNodeStructAvgFcnType, g_averageFunctionFieldType, 1);  // @ 0x825CB3DC, vtable @ 0x8203E068

/** A blend shape (vtable @ 0x8203D7EC, 0x30 bytes). */
struct gdBlendTargetName : rage::xmlNodeStruct {
    class xmlNodeStructBlendFcnType;

    char*   m_name = nullptr;      // +0x10  XML Name
    int32_t m_blendFcn = -1;  // +0x14  XML BlendFcn, 0 = AVERAGE
    bool    m_enable = true;    // +0x18  XML Enable
    int32_t m_boneCount = 0;       // +0x1C
    int32_t m_totalWeight = 0;     // +0x20  sum of the weights of the bones
    // Place of the shape in the model.
    int32_t m_modelIndex = -1;     // +0x24
    int32_t m_geometryIndex = -1;  // +0x28
    int32_t m_targetIndex = -1;    // +0x2C

    static rage::xmlNodeStruct* Create();                 // @ 0x821D47B8

    ~gdBlendTargetName() override;                // [0]  @ 0x821D05D8, shared
    void PostLoadChildren() override;             // [3]  @ 0x821D48E8
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x821D4760
    void AddValues() override;               // [21] @ 0x821D4860
    const char* GetTypeName() const override;     // [22] @ 0x821D47A8

    /** Finds the shape and the bones by their names. @ 0x821D4988 */
    void ConnectToModel(const rmcDrawable* drawable, const AnimSkeleton* skeleton);
};
XML_ENUM_FIELD_TYPE(gdBlendTargetName::xmlNodeStructBlendFcnType, g_blendFunctionFieldType, 1);  // @ 0x825CB3D4, vtable @ 0x8203E018

/** All blend shapes of a model (vtable @ 0x8203D784, 0x14 bytes). */
struct gdBlendTargets : rage::xmlNodeStruct {
    int32_t m_targetCount = 0;  // +0x10

    static rage::xmlNodeStruct* Create();                 // @ 0x821D4650

    void PostLoadChildren() override;             // [3]  @ 0x821D46D0
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x821D45F8
    void AddValues() override {}             // [21]
    const char* GetTypeName() const override;     // [22] @ 0x821D4640
};
