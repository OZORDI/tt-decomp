/**
 * gd_level_data.hpp — the levels of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Read from levels.xml: a gdLevelDataRoot with one gdLevelData for each level.
 */
#pragma once

#include <cstdint>

#include "game/player/pong_player.hpp"
#include "graphics/grc_state.hpp"
#include "xml_node_types.hpp"

/** The root element.  [vtable @ 0x8203F18C, 0x10 bytes] */
struct gdLevelDataRoot : public xmlDataNode {
    ~gdLevelDataRoot() override;                    // [0]  @ 0x821DBE80
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DBEE0
    void RegisterFields() override {}               // [21]
    const char* GetTypeName() const override;       // [22] @ 0x821DBF28
};

/** How much the crowd of a level likes a character.  [vtable @ 0x8203F054, 0x18 bytes] */
struct gdLevelRegionalBias : public xmlDataNode {
    char* m_pCharacterName = nullptr;   // +0x10  "CharacterName"
    int32_t m_biasRating = 0;           // +0x14  "BiasRating"

    ~gdLevelRegionalBias() override;                // [0]  @ 0x821DA570
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DA5D8
    void RegisterFields() override;                 // [21] @ 0x821DA6B8
    const char* GetTypeName() const override;       // [22] @ 0x821DA620
};

/** A model of a level.  [vtable @ 0x8203F0BC, 0x20 bytes] */
struct gdLevelPieceData : public xmlDataNode {
    static constexpr int kViewCount = 32;

    char* m_pEntityName = nullptr;      // +0x10  "EntityName"
    bool m_bEnableFog = true;           // +0x14  "EnableFog"
    bool m_unk15 = false;               // +0x15
    xmlArray<bool> m_visibleFromViews;  // +0x18  "VisibleFromViews", one for each view

    gdLevelPieceData();                             //      expanded inline in the creator, 0x821DA7F8
    ~gdLevelPieceData() override;                   // [0]  @ 0x821DA720
    void PostLoadProperties() override;             // [2]  @ 0x821DA978
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DA7A0
    void RegisterFields() override;                 // [21] @ 0x821DA8B0
    const char* GetTypeName() const override;       // [22] @ 0x821DA7E8

    /** Whether the piece is drawn, for the view number of a camera. @ 0x821DC2F8 */
    bool IsVisible(int view, int bucket, bool unused, bool checksCinematic) const;
};

/** A level.  [vtable @ 0x8203F124, 0x1730 bytes] */
struct gdLevelData : public xmlDataNode {
    enum LightGroup {
        LIGHTS_NEAR_CHARACTER,
        LIGHTS_FAR_CHARACTER,
        LIGHTS_LEVEL,
        LIGHTS_CROWD,
        kLightGroupCount,
    };
    enum { kLightCount = 3 };

    /** One group of lights as it is in the file, where each name begins with that of the group. 0x120 bytes */
    struct LightSettings {
        vec3 m_positions[kLightCount];          // +0x00  "L0Pos"
        vec3 m_directions[kLightCount];         // +0x30  "L0Dir"
        vec3 m_colors[kLightCount];             // +0x60  "L0Color"
        float m_intensities[kLightCount];       // +0x90  "L0Intensity"
        float m_falloffs[kLightCount];          // +0x9C  "L0Falloff"
        bool m_bIsPoint[kLightCount];           // +0xA8  not in the file: always true
        bool m_isNegative[kLightCount];         // +0xAB  not in the file: grcLight::m_isNegative
        uint8_t m_padAE[2];                     // +0xAE  alignment
        FXLConstant m_ambient;                  // +0xB0  "Ambient"
        FXLConstant m_ambientPosX;              // +0xC0  "AmbPosX"
        FXLConstant m_ambientNegX;              // +0xD0  "AmbNegX"
        FXLConstant m_ambientPosY;              // +0xE0  "AmbPosY"
        FXLConstant m_ambientNegY;              // +0xF0  "AmbNegY"
        FXLConstant m_ambientPosZ;              // +0x100 "AmbPosZ"
        FXLConstant m_ambientNegZ;              // +0x110 "AmbNegZ"
    };

    char* m_pFriendlyName = nullptr;                    // +0x10  "FriendlyName"
    char* m_pName = nullptr;                            // +0x14  "LevelName"
    char* m_pTableName = nullptr;                       // +0x18  "TableName"
    char* m_pJudgeName = nullptr;                       // +0x1C  "JudgeName"
    bool m_bIsUnlockable = false;                       // +0x20  "IsUnlockable"
    bool m_bIsSelectable = false;                       // +0x21  "IsSelectable"
    bool m_bIsInterior = false;                         // +0x22  "IsInterior"
    bool m_bHasCrowd = false;                           // +0x23  "HasCrowd"
    bool m_bHasAmbientTuning = false;                   // +0x24  "HasAmbientTuning"
    char* m_pBallBankName = nullptr;                    // +0x28  "BallBankName"
    char* m_pCrowdBankName = nullptr;                   // +0x2C  "CrowdBankName"
    char* m_pIntroMusic = nullptr;                      // +0x30  "IntroMusic"
    float m_reverbLevel = 0.0f;                         // +0x34  "ReverbLevel"
    int32_t m_room = -10000;                            // +0x38  "Room"
    int32_t m_roomHF = 0;                               // +0x3C  "RoomHF"
    float m_roomRolloffFactor = 0.0f;                   // +0x40  "RoomRolloffFactor"
    float m_decayTime = 1.0f;                           // +0x44  "DecayTime"
    float m_decayHFRatio = 0.5f;                        // +0x48  "DecayHFRatio"
    int32_t m_reflections = -10000;                     // +0x4C  "Reflections"
    float m_reflectionsDelay = 0.02f;                   // +0x50  "ReflectionsDelay"
    int32_t m_reverb = -10000;                          // +0x54  "Reverb"
    float m_reverbDelay = 0.04f;                        // +0x58  "ReverbDelay"
    float m_diffusion = 100.0f;                         // +0x5C  "Diffusion"
    float m_density = 100.0f;                           // +0x60  "Density"
    float m_hfReference = 5000.0f;                      // +0x64  "HFReference"
    float m_calloutProbability = 0.0f;                  // +0x68  "CalloutProbability"
    float m_speechInnerRadius = 5.0f;                   // +0x6C  "SpeechInnerRadius"
    float m_speechOuterRadius = 15.0f;                  // +0x70  "SpeechOuterRadius"
    int32_t m_noizSpecialSamples = 0;                   // +0x74  "NoizSpecialSamples"
    int32_t m_noizSuperSamples = 0;                     // +0x78  "NoizSuperSamples"
    uint8_t m_pad7C[4];                                 // +0x7C  alignment
    vec3 m_fogColor = {1.0f, 1.0f, 1.0f};               // +0x80  "FogColor"
    float m_fogStartPos = 3.0f;                         // +0x90  "FogStartPos"
    float m_fogEndPos = 20.0f;                          // +0x94  "FogEndPos"
    float m_fogMaxColorDensity = 0.0f;                  // +0x98  "FogMaxColorDensity"
    float m_fogMaxDesatDensity = 0.3f;                  // +0x9C  "FogMaxDesatDensity"
    int32_t m_floorBlur = 2;                            // +0xA0  "FloorBlur"
    float m_floorFadeDist = 1.5f;                       // +0xA4  "FloorFadeDist"
    float m_floorReflectionBrightness = 1.0f;           // +0xA8  "FloorReflectionBrightness"
    int32_t m_tableBlur = 2;                            // +0xAC  "TableBlur"
    float m_tableFadeDist = 10.0f;                      // +0xB0  "TableFadeDist"
    float m_tableReflectionBrightness = 1.0f;           // +0xB4  "TableReflectionBrightness"
    float m_crowdScaleFactor = 1.0f;                    // +0xB8  "CrowdScaleFactor"
    int32_t m_biasCount = 0;                            // +0xBC
    gdLevelRegionalBias** m_ppBiases = nullptr;         // +0xC0  not freed
    uint8_t m_padC4[0xC];                               // +0xC4  alignment
    grcLightGroup m_lights[kLightGroupCount];           // +0xD0  by LightGroup
    /** What the lights are made from. */
    LightSettings m_lightSettings[kLightGroupCount];    // +0x950
    bool m_drawsLights = false;                         // +0xDD0
    uint8_t m_padDD1[0xF];                              // +0xDD1  alignment
    /** The lights with the brightness of m_onFireAmounts, used where that is not 0. */
    grcLightGroup m_onFireLights[kLightGroupCount];     // +0xDE0
    float m_onFireAmounts[kLightGroupCount];            // +0x1660  0 to 1
    float m_onFireLightIncrease = 0.4f;                 // +0x1670  "OnFireLightIncrease"
    float m_onFireAmbIncrease = 0.2f;                   // +0x1674  "OnFireAmbIncrease"
    float m_onFireLevelDimming = 0.7f;                  // +0x1678  "OnFireLevelDimming"
    uint32_t m_pieceCount = 0;                          // +0x167C
    gdLevelPieceData** m_ppPieces = nullptr;            // +0x1680  not freed
    float m_postExposure = 1.0f;                        // +0x1684  "PostExposure"
    float m_postBrightPassThreshold = 0.3f;             // +0x1688  "PostBrightPassThreshold"
    float m_postBrightPassOffset = 2.0f;                // +0x168C  "PostBrightPassOffset"
    float m_postMiddleGray = 0.26f;                     // +0x1690  "PostMiddleGray"
    float m_postAdapt = 150.0f;                         // +0x1694  "PostAdapt"
    float m_postBloomIntensity = 2.0f;                  // +0x1698  "PostBloomIntensity"
    uint8_t m_pad169C[4];                               // +0x169C  alignment
    FXLConstant m_postColorCorrect = {{0.5f, 0.5f, 0.5f, 1.0f}};// +0x16A0  "PostColorCorrect"
    FXLConstant m_postConstAdd = {{0.0f, 0.0f, 0.0f, 0.0f}};// +0x16B0  "PostConstAdd"
    float m_postdeSat = 1.0f;                           // +0x16C0  "PostdeSat"
    uint8_t m_pad16C4[0xC];                             // +0x16C4  alignment
    vec3 m_postScale = {1.0f, 0.0f, 0.0f};              // +0x16D0  "PostScale"
    float m_postRHO = 3.0f;                             // +0x16E0  "PostRHO"
    float m_postContrast = 1.0f;                        // +0x16E4  "PostContrast"
    uint8_t m_pad16E8[8];                               // +0x16E8  alignment
    FXLConstant m_postDofParamters = {{5.0f, 5.0f, 5.0f, 0.5f}};// +0x16F0  "PostDofParamters"
    int32_t m_postChooseTechnique = 1;                  // +0x1700  "PostChooseTechnique"
    bool m_bPostShowRenderTargets = false;              // +0x1704  "PostShowRenderTargets"
    bool m_bAdaptsLuminance = false;     // +0x1705  "PostShowRenderTargets" again: this one wins
    bool m_bPostChoose10bit = true;                     // +0x1706  "PostChoose10bit"
    uint8_t m_pad1707[9];                               // +0x1707  alignment
    FXLConstant m_ballColor = {{1.0f, 1.0f, 1.0f, 1.0f}};// +0x1710  "BallColor"
    int32_t m_version;                                  // +0x1720  of the resource files of the level
    uint8_t m_pad1724[0xC];                             // +0x1724  alignment

    gdLevelData();                                  //      @ 0x821DAA28
    ~gdLevelData() override;                        // [0]  @ 0x821DAD98
    void PostLoadProperties() override;             // [2]  @ 0x821DB9D0
    void PostLoadChildren() override;               // [3]  @ 0x821DBA38
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DAE30
    void RegisterFields() override;                 // [21] @ 0x821DAEF0
    const char* GetTypeName() const override;       // [22] @ 0x821DAE78

    /** 0 for characters the crowd has no opinion about. @ 0x821DBCC0 */
    int32_t GetRegionalBias(const char* characterName) const;
    /** The lights of a group. Expanded inline everywhere. */
    const grcLightGroup& GetLights(int group) const {
        return m_onFireAmounts[group] > 0.0f ? m_onFireLights[group] : m_lights[group];
    }
    /** Makes the lights of a group brighter, by how much a player is on fire. @ 0x821DBC38 */
    void SetOnFireAmount(int group, float amount);

private:
    /** Makes the lights from the settings. @ 0x821DBD48 */
    void SetUpLights();
};

/** rage::atSingleton<gdLevelDataManager>, object at *0x8271A310  [vtable @ 0x8203F1F0] */
class gdLevelDataManager {
public:
    virtual ~gdLevelDataManager() {}                // [0]; of atSingleton @ 0x821CA590

    void AddNodeTypes();                            // @ 0x821DBFB8
    void Load();                                    // @ 0x821DC0D8
    /** Position of a level, -1 for an unknown name. @ 0x821DC210 */
    int32_t FindLevel(const char* name) const;
    /** Null when there is no such level. @ 0x821DC2A0 */
    gdLevelData* GetLevel(uint32_t index) const __asm__("_xmlNodeStruct_GetChild");

    /** Brightness of the current level, less than 1 while a player is on fire. @ 0x821DC418 */
    float GetLevelBrightness() const;

    XmlTree m_tree;     // +0x04
    int32_t m_levelCount = 0;           // +0x14
    int32_t m_selectableCount = 0;      // +0x18
    int32_t m_trainingLevel = -1;       // +0x1C
    int32_t m_frontEndLevel = -1;       // +0x20
    float m_onFireAmount = 0.0f;        // +0x24  0 to 1
};

extern gdLevelDataManager* g_pLevelDataManager;     // @ 0x8271A310
