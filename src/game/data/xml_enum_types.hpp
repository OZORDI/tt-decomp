/**
 * xml_enum_types.hpp — XML fields whose value is one of a list of names
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "../../rage/data/xml_field_types.hpp"

/** An enumeration. The original has no table for it, so what it declares itself is not known. */
class xmlNodeStructEnum : public xmlFieldType {};

/**
 * Base class of the enumerations of the game. The field is an int32_t that holds
 * the position of the name in the list; the list starts at GetFirstValue(),
 * which is 0 in every class of the game.
 */
class xmlNodeStructEnumIncremental : public xmlNodeStructEnum {
public:
    bool Load(void* field, const char* text) const override;        // [1] @ 0x82227B88
    void Save(char* text, const void* field) const override;        // [2] @ 0x82227BA8
    virtual bool Parse(const char* text, int32_t* value) const;     // [3] @ 0x82227BF8
    virtual const char* GetValueName(int32_t value) const;          // [4] @ 0x82227CD0
    virtual const char* const* GetNames() const = 0;                // [5]
    virtual int GetNameCount() const = 0;                           // [6]
    virtual int GetFirstValue() const { return 0; }                 // [7] @ 0x8210CAF8, shared code
};

#define XML_ENUM_FIELD_TYPE(className, object, count)       \
    class className final : public xmlNodeStructEnumIncremental { \
    public:                                                 \
        static constexpr int kCount = count;                \
        const char* const* GetNames() const override;       \
        int GetNameCount() const override { return kCount; } \
    };                                                      \
    extern const className object

XML_ENUM_FIELD_TYPE(xmlNodeStructCategory, g_categoryFieldType, 14);        // @ 0x825C9FEC, vtable @ 0x8202875C
XML_ENUM_FIELD_TYPE(xmlNodeStructServeType, g_serveTypeFieldType, 2);       // @ 0x825C9FF0, vtable @ 0x82028C00
XML_ENUM_FIELD_TYPE(xmlNodeStructEntryPose, g_entryPoseFieldType, 4);       // @ 0x825CA008, vtable @ 0x8202E294
XML_ENUM_FIELD_TYPE(xmlNodeStructSpecialty, g_specialtyFieldType, 4);       // @ 0x825CA00C, vtable @ 0x8202E978
XML_ENUM_FIELD_TYPE(xmlNodeStructApproxHitZone, g_approxHitZoneFieldType, 6); // @ 0x825CA010, vtable @ 0x8202EAC8
XML_ENUM_FIELD_TYPE(xmlNodeStructBlendFcnType, g_blendFunctionFieldType, 1); // @ 0x825CB3D4, vtable @ 0x8203E018
XML_ENUM_FIELD_TYPE(xmlNodeStructInterpFcnType, g_interpFunctionFieldType, 1); // @ 0x825CB3D8, vtable @ 0x8203E040
XML_ENUM_FIELD_TYPE(xmlNodeStructAvgFcnType, g_averageFunctionFieldType, 1); // @ 0x825CB3DC, vtable @ 0x8203E068
XML_ENUM_FIELD_TYPE(xmlNodeStructHitZone, g_hitZoneFieldType, 19);          // @ 0x825CB3E0, vtable @ 0x8203E600
XML_ENUM_FIELD_TYPE(xmlNodeStructSwingType, g_swingTypeFieldType, 12);      // @ 0x825CB3E4, vtable @ 0x8203E628
XML_ENUM_FIELD_TYPE(xmlNodeStructHitTipType, g_hitTipFieldType, 6);         // @ 0x825CB5B4, vtable @ 0x82043370
XML_ENUM_FIELD_TYPE(xmlNodeStructServeTipType, g_serveTipFieldType, 1);     // @ 0x825CB5B8, vtable @ 0x82043408
XML_ENUM_FIELD_TYPE(xmlNodeStructPropType, g_propTypeFieldType, 2);         // @ 0x825CB5BC, vtable @ 0x8204A3CC
XML_ENUM_FIELD_TYPE(xmlNodeStructCamType, g_camTypeFieldType, 19);          // @ 0x825CB660, vtable @ 0x8204C208
XML_ENUM_FIELD_TYPE(xmlNodeStructSubCamType, g_subCamTypeFieldType, 14);    // @ 0x825CB664, vtable @ 0x8204C230
XML_ENUM_FIELD_TYPE(xmlNodeStructColType, g_colTypeFieldType, 4);           // @ 0x825CB668, vtable @ 0x8204C408
XML_ENUM_FIELD_TYPE(xmlNodeStructDifficulty, g_difficultyFieldType, 4);     // @ 0x825CB66C, vtable @ 0x8204CA44
XML_ENUM_FIELD_TYPE(xmlNodeStructGameType, g_gameTypeFieldType, 6);         // @ 0x825CB670, vtable @ 0x8204CA6C
XML_ENUM_FIELD_TYPE(xmlNodeStructPointsPerGame, g_pointsPerGameFieldType, 4); // @ 0x825CB674, vtable @ 0x8204CA94
XML_ENUM_FIELD_TYPE(xmlNodeStructGamesPerMatch, g_gamesPerMatchFieldType, 3); // @ 0x825CB678, vtable @ 0x8204CABC
XML_ENUM_FIELD_TYPE(xmlNodeStructSpinType, g_spinTypeFieldType, 4);         // @ 0x825CB67C, vtable @ 0x8204CAE4
XML_ENUM_FIELD_TYPE(xmlNodeStructHitType, g_hitTypeFieldType, 9);           // @ 0x825CB680, vtable @ 0x8204CB0C
XML_ENUM_FIELD_TYPE(xmlNodeStructUnlockSwingType, g_unlockSwingTypeFieldType, 2); // @ 0x825CB684, vtable @ 0x8204CB34
XML_ENUM_FIELD_TYPE(xmlNodeStructGroupType, g_unlockGroupFieldType, 7);     // @ 0x825CB688, vtable @ 0x8204CCFC
XML_ENUM_FIELD_TYPE(xmlNodeStructReverbMode, g_reverbModeFieldType, 30);    // @ 0x825CB6DC, vtable @ 0x8204E2E8
XML_ENUM_FIELD_TYPE(xmlNodeStructMovieType, g_movieTypeFieldType, 23);      // @ 0x825D1C38, vtable @ 0x82076018
XML_ENUM_FIELD_TYPE(xmlNodeStructAlignmentType, g_alignmentFieldType, 3);   // @ 0x825D1C40, vtable @ 0x820765CC
XML_ENUM_FIELD_TYPE(xmlNodeStructFaceType, g_faceFieldType, 3);             // @ 0x825D1C3C, vtable @ 0x82076658
