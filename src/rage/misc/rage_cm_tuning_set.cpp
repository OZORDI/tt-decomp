/**
 * rage_cm_tuning_set.cpp — the tunable values of a camera machine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_tuning_set.hpp"

#include <cmath>
#include <cstring>

#include "rage/data/asset_folders.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiStreamBuf.h"
#include "rage/io/par_rt_structure.hpp"

extern "C" char* rage_strDuplicate(const char* pText);          // @ 0x820C29E0
extern "C" void nop_8240E6D0(const char* pFormat, ...);         // debug text, compiled out
/** Opens a file in one of the asset folders. @ 0x822E3040 */
extern "C" fiStreamBuf* fiStreamBuf_OpenAll(fiAssetManager* pManager, const char* pName, const char* pExtension,
                                            int unused, bool isReadOnly);
extern void* g_phCollisionSolver;       // @ 0x8271A374  the XML reader; the name comes from another file

namespace rage {

namespace {

const char* const kDescriptionExtension = "cm";     // @ 0x820374A8
constexpr int kMaxTokenCount = 10000;
/** The value of a group or title, which is never used. @ 0x8207A308 */
constexpr float kNoValue = 101010104.0f;

/** Starts a tokenizer at the present place of a stream. Expanded inline in the original. */
void StartTokenizer(fiAsciiTokenizer& tokenizer, const char* pFileName, fiStreamBuf* pStream) {
    tokenizer.m_pFileName = pFileName;
    tokenizer.m_lineNumber = 1;
    tokenizer.m_pStream = pStream;
    tokenizer.m_currentChar = ' ';
    tokenizer.m_lineState = fiAsciiTokenizer::kLineStart;
    tokenizer.m_pushbackCount = 0;
    tokenizer.m_aPushbackBuffer[0] = '\0';
    tokenizer.m_pAdditionalTokenDelimiters = nullptr;
}

float DotRow(const cmVec4& row, const cmVec4& v) {
    return row.x * v.x + row.y * v.y + row.z * v.z;
}

bool IsInZone(const cmTuningZone& zone, const cmVec4& position) {
    const cmMatrix34& matrix = zone.m_matrix;
    const cmVec4 offset = position - matrix.m_aRows[3];
    return std::fabs(DotRow(matrix.m_aRows[0], offset)) <= zone.m_halfSize[0] &&
           std::fabs(DotRow(matrix.m_aRows[2], offset)) <= zone.m_halfSize[2] &&
           std::fabs(DotRow(matrix.m_aRows[1], offset)) <= zone.m_halfSize[1];
}

}  // namespace

// ── cmMetafileTuningSet ──────────────────────────────────────────────────────────────────────────────────────────────

/** cmMetafileTuningSet::Init @ 0x82276090 | size: 0x70 */
void cmMetafileTuningSet::Init(const char* pDescriptionFile, const char* pValueFile) {
    std::strcpy(m_valueFile, pValueFile);
    LoadDescriptions(pDescriptionFile);
    LoadValues();
}

/** cmMetafileTuningSet::LoadDescriptions @ 0x82276860 | size: 0xF8 */
void cmMetafileTuningSet::LoadDescriptions(const char* pFileName) {
    fiStreamBuf* const pStream =
        fiStreamBuf_OpenAll(&g_assetManager, pFileName, kDescriptionExtension, 0, true);
    if (pStream == nullptr) {
        return;
    }

    fiAsciiTokenizer tokenizer;
    StartTokenizer(tokenizer, pFileName, pStream);
    int tokenCount = 0;
    do {
        char type[0x40];
        ++tokenCount;
        if (tokenizer.GetToken(type, sizeof(type)) == 0) {
            break;
        }
        AddTuning(type, &m_descriptions.Append(), tokenizer);
    } while (tokenCount < kMaxTokenCount);
    if (tokenCount >= kMaxTokenCount) {
        nop_8240E6D0("Error: Load Tuning Descriptions sanity check (<10000 tuning descriptions) failed");
    }
    fiStreamBuf_Close(pStream);
}

/**
 * cmMetafileTuningSet::AddTuning @ 0x82276100 | size: 0x23C
 *
 * The original expands this inline for all types but FLOAT and VECTOR.
 */
void cmMetafileTuningSet::AddTuning(cmTuningType type, cmTuningDescription* pDescription,
                                    fiAsciiTokenizer& tokenizer) {
    const int32_t index = m_descriptions.GetCount() - 1;    // the caller has added the description

    char name[0x100];
    tokenizer.GetToken(name, sizeof(name));
    pDescription->m_pName = rage_strDuplicate(name);
    pDescription->m_type = type;
    if (type == CM_TUNING_FLOAT || type == CM_TUNING_INT || type == CM_TUNING_BOOL || type == CM_TUNING_VECTOR) {
        for (float& number : pDescription->m_unk08) {
            number = tokenizer.GetFloat();
        }
        tokenizer.SkipLine();
    } else {
        pDescription->m_unk08[2] = 0.0f;
        pDescription->m_unk08[1] = 0.0f;
        pDescription->m_unk08[0] = 0.0f;
    }

    SetCount(index + 1);
    switch (type) {
        case CM_TUNING_FLOAT:
            AddFloat(index, nullptr)->m_float = 0.0f;
            break;
        case CM_TUNING_VECTOR:
            AddVector(index, nullptr)->m_vector = {};
            break;
        case CM_TUNING_INT:
            AddInt(index, nullptr)->m_int = 0;
            break;
        case CM_TUNING_BOOL:
            AddBool(index, nullptr)->m_bool = false;
            break;
        case CM_TUNING_GROUP:
        case CM_TUNING_SUBGROUP:
        case CM_TUNING_TITLE:
            AddFloat(index, nullptr)->m_float = kNoValue;
            break;
        default:
            nop_8240E6D0("Unknown tuning type %d", type);
            break;
    }
}

/** cmMetafileTuningSet::AddTuning @ 0x82276340 | size: 0x520 */
void cmMetafileTuningSet::AddTuning(const char* pType, cmTuningDescription* pDescription,
                                    fiAsciiTokenizer& tokenizer) {
    static constexpr struct {
        const char*  m_pName;
        cmTuningType m_type;
    } kTypes[] = {
        {"FLOAT", CM_TUNING_FLOAT},       {"INT", CM_TUNING_INT},     {"BOOL", CM_TUNING_BOOL},
        {"VECTOR", CM_TUNING_VECTOR},     {"GROUP", CM_TUNING_GROUP}, {"SUBGROUP", CM_TUNING_SUBGROUP},
        {"TITLE", CM_TUNING_TITLE},
    };
    for (const auto& entry : kTypes) {
        if (std::strcmp(pType, entry.m_pName) == 0) {
            AddTuning(entry.m_type, pDescription, tokenizer);
            return;
        }
    }
    nop_8240E6D0("Can't create tunable of type %s", pType);
}

/** cmMetafileTuningSet::AddMember @ 0x82276958 | size: 0xF8 */
void cmMetafileTuningSet::AddMember(cmTuningType type, int32_t index, parRTStructure* pStructure) {
    parMemberType memberType;
    switch (type) {
        case CM_TUNING_FLOAT:  memberType = PAR_MEMBER_FLOAT; break;
        case CM_TUNING_VECTOR: memberType = PAR_MEMBER_VECTOR3; break;
        case CM_TUNING_INT:    memberType = PAR_MEMBER_INT; break;
        case CM_TUNING_BOOL:   memberType = PAR_MEMBER_BOOL; break;
        default:
            nop_8240E6D0("Error: Unknown tuning type %d", type);
            return;
    }
    pStructure->AddMember(m_descriptions[index].m_pName, 0, m_values[index], memberType);
}

/** cmMetafileTuningSet::AddMember @ 0x82276A50 | size: 0x24 */
void cmMetafileTuningSet::AddMember(int32_t index, parRTStructure* pStructure) {
    AddMember(m_descriptions[index].m_type, index, pStructure);
}

/**
 * cmMetafileTuningSet::BuildStructure @ 0x82276A78 | size: 0x1A4
 *
 * A group is an element of the file, so its values go to a structure of their own. The original
 * does not free these.
 */
void cmMetafileTuningSet::BuildStructure(parRTStructure* pRoot) {
    parRTStructure* pGroup = nullptr;
    parRTStructure* pSubgroup = nullptr;
    parRTStructure* pCurrent = pRoot;
    for (int32_t i = 0; i < m_descriptions.GetCount(); ++i) {
        const cmTuningDescription& description = m_descriptions[i];
        switch (description.m_type) {
            case CM_TUNING_GROUP:
                if (pCurrent == pSubgroup || pCurrent == pGroup) {
                    pCurrent = pRoot;
                }
                pGroup = new parRTStructure(description.m_pName);
                pCurrent->AddStructure(description.m_pName, pGroup);
                pCurrent = pGroup;
                break;
            case CM_TUNING_SUBGROUP:
                if (pCurrent == pSubgroup) {
                    pCurrent = pGroup;
                }
                pSubgroup = new parRTStructure(description.m_pName);
                pCurrent->AddStructure(description.m_pName, pSubgroup);
                pCurrent = pSubgroup;
                break;
            case CM_TUNING_TITLE:
                pCurrent->AddMember(description.m_pName, 0, m_values[i], PAR_MEMBER_FLOAT);
                break;
            default:
                AddMember(i, pCurrent);
                break;
        }
    }
}

/** cmMetafileTuningSet::FindIndex @ 0x82276C20 | size: 0x64 */
int32_t cmMetafileTuningSet::FindIndex(const char* pName) const {
    for (int32_t i = 0; i < m_descriptions.GetCount(); ++i) {
        if (std::strcmp(m_descriptions[i].m_pName, pName) == 0) {
            return i;
        }
    }
    return -1;
}

/** cmMetafileTuningSet::LoadValues @ 0x82276C88 | size: 0xA8 */
void cmMetafileTuningSet::LoadValues() {
    parRTStructure structure(m_valueFile);
    BuildStructure(&structure);
    if (!parManager_LoadStructure(g_phCollisionSolver, m_valueFile, "cmt", &structure)) {
        nop_8240E6D0("cmMetafileTuningSet::Load() - can't load %s.cmt", m_valueFile);
    }
}

// ── cmDiffTuningSet ──────────────────────────────────────────────────────────────────────────────────────────────────

/** cmDiffTuningSet::Init @ 0x82178990 | size: 0x7C */
void cmDiffTuningSet::Init(const char* pDescriptionFile, const char* pValueFile) {
    cmMetafileTuningSet::Init(pDescriptionFile, pValueFile);
    m_currentValues.Clear();
    m_currentValues.Create(m_descriptions.GetCount());
    for (int32_t i = 0; i < m_descriptions.GetCount(); ++i) {
        m_currentValues[i] = m_values[i];
    }
}

/** cmDiffTuningSet::LoadValues @ 0x821792B0, a jump to the function of the base class */
void cmDiffTuningSet::LoadValues() {
    cmMetafileTuningSet::LoadValues();
}

/** cmDiffTuningSet::AddChosenDiffs @ 0x82178A10 | size: 0xF0 */
int cmDiffTuningSet::AddChosenDiffs() {
    int count = 0;
    for (int i = 0; i < m_chosenDiffs.m_count; ++i) {
        if (m_chosenDiffs.m_items[i] != nullptr) {
            ++count;
        }
    }

    int first = m_activeDiffs.m_count;
    if (first > kMaxDiffs - count) {
        first = kMaxDiffs - count;
    }
    while (m_activeDiffs.m_count < first + count) {
        m_activeDiffs.Add(nullptr);
        m_activeZones.Add(nullptr);
    }

    cmTuningDiff** ppActive = &m_activeDiffs.m_items[first];
    for (int i = 0; i < m_chosenDiffs.m_count; ++i) {
        if (m_chosenDiffs.m_items[i] != nullptr) {
            *ppActive++ = m_chosenDiffs.m_items[i];
        }
    }
    return count;
}

/** cmDiffTuningSet::Update @ 0x82178B00 | size: 0x2D4 */
void cmDiffTuningSet::Update(const cmVec4& position) {
    m_activeZones.m_count = 0;
    m_activeDiffs.m_count = 0;
    int count = 0;
    for (cmTuningZone* pZone : m_zones) {
        if (!IsInZone(*pZone, position)) {
            continue;
        }
        bool isActive = false;
        for (int i = 0; i < m_activeDiffs.m_count && !isActive; ++i) {
            isActive = m_activeDiffs.m_items[i] == pZone->m_pDiff;
        }
        if (isActive) {
            continue;
        }
        ++count;
        m_activeDiffs.Add(pZone->m_pDiff);
        m_activeZones.Add(pZone);
        if (count == kMaxDiffs) {
            break;
        }
    }
    count += AddChosenDiffs();

    if (count == m_appliedDiffs.m_count) {
        int i = 0;
        while (i < count && m_activeDiffs.m_items[i] == m_appliedDiffs.m_items[i]) {
            ++i;
        }
        if (i >= count) {
            return;     // nothing has changed
        }
    }

    for (int i = 0; i < m_appliedDiffs.m_count; ++i) {
        const cmTuningDiff* const pDiff = m_appliedDiffs.m_items[i];
        for (int j = pDiff->m_values.GetCount() - 1; j >= 0; --j) {
            const int32_t index = pDiff->m_indices[j];
            m_currentValues[index] = m_values[index];
        }
    }
    m_appliedDiffs.m_count = m_activeDiffs.m_count;
    for (int i = m_activeDiffs.m_count - 1; i >= 0; --i) {
        cmTuningDiff* const pDiff = m_activeDiffs.m_items[i];
        for (int j = pDiff->m_values.GetCount() - 1; j >= 0; --j) {
            m_currentValues[pDiff->m_indices[j]] = pDiff->m_values[j];
        }
        m_appliedDiffs.m_items[i] = pDiff;
    }
}

/**
 * cmDiffTuningSet::LoadDiff @ 0x82178DD8 | size: 0x4D8
 *
 * A file is a list of names and values. A name that starts with an underscore has no value: it
 * keeps the one of the set, whatever the diffs after this one say.
 */
cmTuningDiff* cmDiffTuningSet::LoadDiff(const char* pFileName) {
    const uint32_t nameHash = cmHashName(pFileName, 0);
    for (cmTuningDiff* pLoaded : m_diffs) {
        if (pLoaded->m_nameHash == nameHash) {
            return pLoaded;
        }
    }

    fiStreamBuf* const pStream =
        fiStreamBuf_OpenAll(&g_assetManager, pFileName, kDescriptionExtension, 0, true);
    if (pStream == nullptr) {
        return nullptr;
    }

    cmTuningDiff* const pDiff = new cmTuningDiff;
    pDiff->m_nameHash = cmHashName(pFileName, 0);

    fiAsciiTokenizer tokenizer;
    StartTokenizer(tokenizer, pFileName, pStream);
    int tokenCount = 0;
    do {
        char token[0x20];
        ++tokenCount;
        if (tokenizer.GetToken(token, sizeof(token)) == 0) {
            break;
        }
        const bool keepsValue = token[0] == '_';
        const char* const pName = keepsValue ? token + 1 : token;
        const int32_t index = cmMetafileTuningSet::FindIndex(pName);    // expanded inline
        if (index < 0) {
            nop_8240E6D0("CAMMACH: Tunable %s not found for camera room %s", pName, pFileName);
            continue;
        }

        const cmValue* const pBase = m_values[index];
        cmValue* pValue = nullptr;
        switch (pBase->m_dim) {
            case CM_DIM_BOOL:
                pValue = new cmValue(CM_DIM_BOOL);
                pValue->m_bool = keepsValue ? pBase->m_bool : tokenizer.fiAsciiTokenizer::GetInt() != 0;
                break;
            case CM_DIM_FLOAT:
                pValue = new cmValue(CM_DIM_FLOAT);
                pValue->m_float = keepsValue ? pBase->m_float : tokenizer.fiAsciiTokenizer::GetFloat();
                break;
            case CM_DIM_INT:
                pValue = new cmValue(CM_DIM_INT);
                pValue->m_int = keepsValue ? pBase->m_int : tokenizer.fiAsciiTokenizer::GetInt();
                break;
            case CM_DIM_VECTOR:
                pValue = new cmValue(CM_DIM_VECTOR);
                if (keepsValue) {
                    pValue->m_vector = pBase->m_vector;
                } else {
                    cmVec4 vector;      // the original does not initialise w
                    tokenizer.fiAsciiTokenizer::GetVector3NoStage(&vector.x);
                    pValue->m_vector = vector;
                }
                break;
            default:
                break;
        }
        pDiff->m_values.Append() = pValue;
        pDiff->m_indices.Append() = index;
    } while (tokenCount < kMaxTokenCount);
    if (tokenCount >= kMaxTokenCount) {
        nop_8240E6D0("Error: Sanity check (number of diffs < 10000) failed");
    }

    m_diffs.Append() = pDiff;
    fiStreamBuf_Close(pStream);     // expanded inline
    return pDiff;
}

}  // namespace rage
