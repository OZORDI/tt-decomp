/**
 * rage_cm_tuning_set.hpp — the tunable values of a camera machine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only the class names come from the binary (RTTI); member names are descriptive.
 */
#pragma once

#include "rage/at_array.hpp"
#include "rage/data/dat_base.hpp"
#include "rage_cm_value_set.hpp"

namespace rage {

class fiAsciiTokenizer;
class parRTStructure;

/** rage::cmTuningSet — vtable @ 0x82056758 */
class cmTuningSet : public cmValueSet {
public:
    ~cmTuningSet() override = default;                              // [0]  @ 0x82276030
    /** Describes the values to the XML reader. */
    virtual void BuildStructure(parRTStructure* pStructure) = 0;    // [10]
};

/** What a line of a description file (extension "cm") declares. */
enum cmTuningType : int32_t {
    CM_TUNING_FLOAT    = 0,
    CM_TUNING_VECTOR   = 1,
    CM_TUNING_INT      = 2,
    CM_TUNING_BOOL     = 3,
    CM_TUNING_GROUP    = 4,     // the values after it belong to an element of this name
    CM_TUNING_SUBGROUP = 5,     // the same within a group
    CM_TUNING_TITLE    = 6,
};

/** 0x14 bytes. A line of a description file; there is a value for each, groups and titles included. */
struct cmTuningDescription {
    char*        m_pName;       // +0x00
    cmTuningType m_type;        // +0x04
    // For the tool that edits the values; the game does not read them.
    float        m_min;         // +0x08
    float        m_max;         // +0x0C
    float        m_step;        // +0x10
};

/**
 * rage::cmMetafileTuningSet — vtables @ 0x8203751C and 0x8203753C. The names and types come from
 * one file and the values from another.
 */
class cmMetafileTuningSet : public datBase, public cmTuningSet {
public:
    ~cmMetafileTuningSet() override = default;          // [0] @ 0x82178898, body @ 0x82178818; through cmTuningSet 0x821792C8

    /** Loads both files. @ 0x82276090 */
    virtual void Init(const char* pDescriptionFile, const char* pValueFile);            // [1]
    virtual void Load();                                                                // [2] @ 0x82276C88 (was LoadValues)
    virtual void LoadDescriptions(const char* pFileName);                               // [3] @ 0x82276860
    /** Reads the rest of a line and adds the value, which is zero until the values are loaded. */
    virtual void AddTuning(const char* pType, cmTuningDescription* pDescription,
                           fiAsciiTokenizer& tokenizer);                                // [4] @ 0x82276340
    /** Describes one value to the XML reader. */
    virtual void AddMember(int32_t index, parRTStructure* pStructure);                  // [5] @ 0x82276A50

    int32_t FindIndex(const char* pName) const override;            // [3]  @ 0x82276C20
    void BuildStructure(parRTStructure* pStructure) override;       // [10] @ 0x82276A78

protected:
    /** The part of AddTuning that is the same for all types. @ 0x82276100 */
    void AddTuning(cmTuningType type, cmTuningDescription* pDescription, fiAsciiTokenizer& tokenizer);
    /** Adds a value as a member of the given type. @ 0x82276958 */
    void AddMember(cmTuningType type, int32_t index, parRTStructure* pStructure);

    atArray<cmTuningDescription> m_descriptions;        // +0x10  one for each value; its Append is 0x82276D30
    char                         m_valueFile[0x40];     // +0x18
};

/** 0x14 bytes. New values for some of the tunables, from a file with extension "cm". */
struct cmTuningDiff {
    uint32_t          m_nameHash;       // +0x00  of the file name
    atArray<cmValue*> m_values;         // +0x04
    atArray<int32_t>  m_indices;        // +0x0C  which tunable each is for
};

/** Part of the world that has its own diff. */
struct cmTuningZone {
    cmMatrix34    m_matrix;             // +0x00
    float         m_halfSize[3];        // +0x40  along the rows of the matrix
    uint32_t      m_paddingAfterHalfSize;  // +0x4C
    cmTuningDiff* m_pDiff;              // +0x50
};

/**
 * rage::cmDiffTuningSet — vtables @ 0x82037570 and 0x82037590, 0xE0 bytes. Values that change
 * when the camera is in a zone or when a diff was chosen by the game.
 */
class cmDiffTuningSet final : public cmMetafileTuningSet {
public:
    static constexpr int kMaxDiffs = 6;

    /** An array in a fixed space. */
    template <typename T>
    struct FixedList {
        T       m_items[kMaxDiffs];     // +0x00
        int32_t m_count = 0;            // +0x18

        void Add(const T& item) { m_items[m_count++] = item; }
    };

    ~cmDiffTuningSet() override = default;              // [0] @ 0x821788E8; through cmTuningSet 0x821792D0

    void Init(const char* pDescriptionFile, const char* pValueFile) override;           // [1] @ 0x82178990
    void Load() override;                                                               // [2] @ 0x821792B0 (was LoadValues)
    cmValue* GetValue(int32_t index) override { return m_currentValues[index]; }        // @ 0x821792B8
    const cmValue* GetValue(int32_t index) const override { return m_currentValues[index]; }

    /** Loads a diff, or finds it if it was loaded before. Null if there is no such file. @ 0x82178DD8 */
    cmTuningDiff* LoadDiff(const char* pFileName);

    /** Applies the diffs of the zones around a position and those in m_chosenDiffs. @ 0x82178B00 */
    void Update(const cmVec4& position);

    FixedList<cmTuningDiff*> m_chosenDiffs;             // +0x58  may contain null; the zones and an earlier one win

private:
    /** Puts the chosen diffs after those of the zones, or over the last ones if there is no room, and
     *  returns how many there are. @ 0x82178A10 */
    int AddChosenDiffs();

    atArray<cmValue*>        m_currentValues;           // +0x74  each is one of the set or of a diff
    FixedList<cmTuningDiff*> m_activeDiffs;             // +0x7C  what should apply; an earlier one wins
    FixedList<cmTuningDiff*> m_appliedDiffs;            // +0x98  what m_currentValues has
    FixedList<cmTuningZone*> m_activeZones;             // +0xB4  as m_activeDiffs, null for a chosen diff
    atArray<cmTuningDiff*>   m_diffs;                   // +0xD0  all that were loaded, never freed
    atArray<cmTuningZone*>   m_zones;                   // +0xD8
};

} // namespace rage
