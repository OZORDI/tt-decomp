/**
 * gd_level_data.hpp — the levels of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Read from levels.xml: a gdLevelDataRoot with one gdLevelData for each level.
 */
#pragma once

#include <cstdint>

#include "game/player/pong_player.hpp"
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

    ~gdLevelPieceData() override;                   // [0]  @ 0x821DA720
    void PostLoadProperties() override;             // [2]  @ 0x821DA978
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DA7A0
    void RegisterFields() override;                 // [21] @ 0x821DA8B0
    const char* GetTypeName() const override;       // [22] @ 0x821DA7E8
};

/** A level.  [vtable @ 0x8203F124, 0x1730 bytes] */
struct gdLevelData : public xmlDataNode {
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
    uint8_t m_unk7C[4];                                 // +0x7C  alignment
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
    uint8_t m_unkC4[0xC];                               // +0xC4  alignment
    uint8_t m_unkD0[0x15AC];                            // +0xD0  TODO: lights and post processing
    uint32_t m_pieceCount = 0;                          // +0x167C
    gdLevelPieceData** m_ppPieces = nullptr;            // +0x1680  not freed

    gdLevelData();                                  //      @ 0x821DAA28
    ~gdLevelData() override;                        // [0]  @ 0x821DAD98
    void PostLoadProperties() override;             // [2]  @ 0x821DB9D0
    void PostLoadChildren() override;               // [3]  @ 0x821DBA38
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DAE30
    void RegisterFields() override;                 // [21] @ 0x821DAEF0
    const char* GetTypeName() const override;       // [22] @ 0x821DAE78

    /** 0 for characters the crowd has no opinion about. @ 0x821DBCC0 */
    int32_t GetRegionalBias(const char* characterName) const;
};

/** rage::atSingleton<gdLevelDataManager>, object at *0x8271A310  [vtable @ 0x8203F1F0] */
class gdLevelDataManager {
public:
    virtual ~gdLevelDataManager() {}                // [0]

    void Load();                                    // @ 0x821DC0D8
    /** Position of a level, -1 for an unknown name. @ 0x821DC210 */
    int32_t FindLevel(const char* name) const;
    /** Null when there is no such level. @ 0x821DC2A0 */
    gdLevelData* GetLevel(uint32_t index) const __asm__("_xmlNodeStruct_GetChild");

    XmlTree m_tree = MakeXmlTree();     // +0x04
    int32_t m_levelCount = 0;           // +0x14
    int32_t m_selectableCount = 0;      // +0x18
    int32_t m_trainingLevel;            // +0x1C
    int32_t m_frontEndLevel;            // +0x20
};

extern gdLevelDataManager* g_pLevelDataManager;     // @ 0x8271A310
