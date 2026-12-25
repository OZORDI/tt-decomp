/**
 * gd_shot_data.hpp — camera shots, as read from tune/camera/shots.xml
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A shot joins a camera and a view. Shot sets list the shots to choose from.
 * Offsets and slot numbers are those of the original.
 */
#pragma once

#include <cstdint>

#include "game/data/xml_enum_types.hpp"
#include "rage/data/dat_base.hpp"
#include "xml_node_types.hpp"

namespace rage {
struct crAnimation;
}
using rage::crAnimation;

/** In which levels something may be shown. Only the name of 0 is in the image. */
enum unlockablePlayType : int32_t {
    UL_PLAY_ALWAYS = 0,
    UL_PLAY_UNLOCKABLE_LEVEL = 1,   // only in a level with "IsUnlockable" set
    UL_PLAY_STANDARD_LEVEL = 2,     // only in the other levels
};

/** What the depth of field is focused on. Only the name of 0 is in the image. */
enum dofTrackingType : int32_t {
    DOF_TRACK_NONE = 0,     // a fixed distance
    DOF_TRACK_BALL = 1,
    DOF_TRACK_PLAYER_B = 2, // the creature of the second player slot
    DOF_TRACK_PLAYER_A = 3,
};

/** gdCamData — a camera.  [vtable @ 0x8204C1A4] */
struct gdCamData final : public rage::xmlNodeStruct {
    class xmlNodeStructCamType;
    class xmlNodeStructSubCamType;

    static constexpr uint32_t kTypeId = 0x825C5BDC;

    // Values of m_camType. Their names are in xml_enum_types.cpp.
    enum CamType : int32_t {
        CAM_SWING = 0,
        CAM_ANIMATED = 14,
        CAM_ANIMATED_BALL_TRACKER = 15,
        CAM_ANIMATED_POSZ_TRACKER = 16,
        CAM_ANIMATED_NEGZ_TRACKER = 17,
        CAM_REPLAY = 18,
        CAM_TYPE_COUNT = 19,
    };
    static constexpr int kAnimTypeCount = 5;        // 0 is ANIM_STRAIGHT
    static constexpr int kTrackingTypeCount = 10;   // 0 is TRACK_NONE

    ~gdCamData() override;                          // [0]  @ 0x82217858
    void PostLoadProperties() override;             // [2]  @ 0x82217BA0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x822178D0
    void AddValues() override;                 // [21] @ 0x822179F8
    const char* GetTypeName() const override;       // [22] @ 0x82217918

    char*        m_pCamName = nullptr;                 // +0x10  "CamName"
    int32_t      m_camType = -1;                    // +0x14  "CamType"
    int32_t      m_subCamType = -1;                 // +0x18  "SubCamType"
    char*        m_pAnimName = nullptr;             // +0x1C  "AnimName"
    crAnimation* m_pAnimation = nullptr;            // +0x20
    int32_t      m_animType = 0;                    // +0x24  "AnimType"
    int32_t      m_trackingType = 0;                // +0x28  "TrackingType"
    int32_t      m_dofTrackingType = DOF_TRACK_NONE;    // +0x2C  "DOFTrackingType"
    float        m_dofFocalPlaneDist = 9.0f;    // +0x30  "DOFFocalPlaneDist"
    float        m_dofFalloffRange = 10.0f;         // +0x34  "DOFFalloffRange", negative: no depth of field
    float        m_dofBlurMax = 0.7f;               // +0x38  "DOFBlurMax"
    int32_t      m_unlockablePlayType = UL_PLAY_ALWAYS; // +0x3C  "UnlockablePlayType"
    bool         m_sideNegZ = false;              // +0x40  "SideNegZ"
    char*        m_pTuningFileName = nullptr;       // +0x44  "TuningFileName"
};
XML_ENUM_FIELD_TYPE(gdCamData::xmlNodeStructCamType, g_camTypeFieldType, 19);  // @ 0x825CB660, vtable @ 0x8204C208
XML_ENUM_FIELD_TYPE(gdCamData::xmlNodeStructSubCamType, g_subCamTypeFieldType, 14);  // @ 0x825CB664, vtable @ 0x8204C230

/** gdViewData — a view.  [vtable @ 0x8204C29C] */
struct gdViewData final : public rage::xmlNodeStruct {
    static constexpr uint32_t kTypeId = 0x825C5B54;

    ~gdViewData() override;                         // [0]  @ 0x82217D60
    void PostLoadProperties() override;             // [2]  @ 0x82217F68
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82217DC8
    void AddValues() override;                 // [21] @ 0x82217EB8
    const char* GetTypeName() const override;       // [22] @ 0x82217E10

    char* m_pViewName = nullptr;                        // +0x10  "ViewName"
    bool  m_onSidePosZ = true;                    // +0x14  "OnSidePosZ"
    float m_nearAlpha = 1.0f;                       // +0x18  "NearAlpha"
    float m_farAlpha = 1.0f;                        // +0x1C  "FarAlpha"
};

/** gdShotData — a shot.  [vtable @ 0x8203F4E4] */
struct gdShotData final : public rage::xmlNodeStruct {
    static constexpr uint32_t kTypeId = 0x825C7514;

    ~gdShotData() override;                         // [0]  @ 0x821DCAC8
    void PostLoadProperties() override;             // [2]  @ 0x821DCCB0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DCB40
    void AddValues() override;                 // [21] @ 0x821DCC28
    const char* GetTypeName() const override;       // [22] @ 0x821DCB88

    char*       m_pName = nullptr;                  // +0x10  "Name"
    char*       m_pCamName = nullptr;               // +0x14  "CamName"
    char*       m_pViewName = nullptr;              // +0x18  "ViewName"
    int32_t     m_camIndex;                         // +0x1C  set by gdShotDataMgr::Load, like the rest
    int32_t     m_viewIndex;                        // +0x20
    gdCamData*  m_pCam = nullptr;                   // +0x24
    gdViewData* m_pView = nullptr;                  // +0x28
};

/** gdShotName — names one shot of the set it is in.  [vtable @ 0x8203F54C] */
struct gdShotName final : public rage::xmlNodeStruct {
    static constexpr uint32_t kTypeId = 0x825C7518;

    ~gdShotName() override;                         // [0]  @ 0x821DCD20
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DCD88
    void AddValues() override;                 // [21] @ 0x821DCE60
    const char* GetTypeName() const override;       // [22] @ 0x821DCDD0

    char* m_pName = nullptr;                        // +0x10  "Name"
};

/** gdShotSet — a list of shots, with the one in use.  [vtable @ 0x8203F5B4] */
struct gdShotSet : public rage::xmlNodeStruct {
    static constexpr uint32_t kTypeId = 0x825C751C;

    ~gdShotSet() override;                          // [0]  @ 0x821DCE80 (body 0x821DCED0)
    void PostLoadChildren() override;               // [3]  @ 0x821DD0A0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DCF40
    void AddValues() override;                 // [21] @ 0x821DD038
    const char* GetTypeName() const override;       // [22] @ 0x821DCF88
    virtual int32_t GetShotCount() const;           // [23] @ 0x821DD1D8
    virtual gdShotData* GetShot(int32_t position) const;            // [24] @ 0x821DD1E0
    virtual int32_t GetShotIndex(int32_t position) const;           // [25] @ 0x821DD218
    virtual const char* GetShotName(int32_t position) const;        // [26] @ 0x821DD228
    virtual int32_t GetCurrentShotIndex() const;    // [27] @ 0x821DD268
    virtual const char* GetCurrentShotName() const; // [28] @ 0x821DD280
    virtual void SetCurrent(int32_t position);      // [29] @ 0x821DD318
    virtual void FindShots();                       // [30] @ 0x821DD320
    virtual bool SelectNext();                      // [31] @ 0x821DD3C8

    /** The position of the shot with this name in the set, or -1. @ 0x821DD298 */
    int32_t FindPosition(const char* pShotName) const;

    ConstString           m_name;                   // +0x10  "Name"
    bool                  m_canUserCycle = false;   // +0x14  "CanUserCycle"
    xmlArray<gdShotName*> m_shotNames;              // +0x18  the children that are gdShotName nodes
    xmlArray<int32_t>     m_shotIndices;            // +0x20  indices into the shot list, -1: no such shot
    int32_t               m_current = 0;            // +0x28
};

/** gdShotMultiSet — a set of shot sets that change shots together.  [vtable @ 0x8203F45C] */
struct gdShotMultiSet final : public gdShotSet {
    static constexpr uint32_t kTypeId = 0x825C7520;

    ~gdShotMultiSet() override = default;           // [0]  @ 0x821DD428
    void PostLoadChildren() override;               // [3]  @ 0x821DD5C0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DD4A0
    const char* GetTypeName() const override;       // [22] @ 0x821DD4F8
    int32_t GetShotCount() const override { return m_shotCount; }   // [23] @ 0x82488838, shared code
    gdShotData* GetShot(int32_t position) const override;           // [24] @ 0x821DD750
    int32_t GetShotIndex(int32_t position) const override;          // [25] @ 0x821DD770
    const char* GetShotName(int32_t position) const override;       // [26] @ 0x821DD790
    int32_t GetCurrentShotIndex() const override;   // [27] @ 0x821DD7B0
    const char* GetCurrentShotName() const override;    // [28] @ 0x821DD7D0
    void SetCurrent(int32_t position) override;     // [29] @ 0x821DD7F0
    void FindShots() override;                      // [30] @ 0x821DD850
    bool SelectNext() override;                     // [31] @ 0x821DD8A0

    int32_t              m_shotCount = -1;          // +0x2C  that of the smallest set
    int32_t              m_currentSet = -1;         // +0x30
    xmlArray<gdShotSet*> m_sets;                    // +0x34
};

/** gdShotDataMgr — all of shots.xml. The object is at *0x8271A314.  [vtable @ 0x8203F63C] */
struct gdShotDataMgr : rage::datBase {
    ~gdShotDataMgr() override;                      // [0] @ 0x821DD908, body 0x821DD958; of atSingleton @ 0x821CA838

    void AddNodeTypes();                            // @ 0x821DDBF0
    void Load();                                    // @ 0x821DDD90

    // The index of the entry with this name, or -1.
    int32_t FindCam(const char* pName) const;       // @ 0x821DD9F0
    int32_t FindView(const char* pName) const;      // @ 0x821DDA70
    int32_t FindShot(const char* pName) const;      // @ 0x821DDAF0
    int32_t FindShotSet(const char* pName) const;   // @ 0x821DDB70

    XmlTree               m_tree;                    // +0x04
    xmlArray<gdCamData*>  m_cams;                   // +0x14
    xmlArray<gdViewData*> m_views;                  // +0x1C
    xmlArray<gdShotData*> m_shots;                  // +0x24
    xmlArray<gdShotSet*>  m_shotSets;               // +0x2C
};

extern gdShotDataMgr* g_pShotDataMgr;  // @ 0x8271A314  gdShotDataMgr: cameras, views, shots and shot sets
