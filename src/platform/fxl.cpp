/**
 * fxl.cpp — the FXLite effect library for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces a library of the console (0x824455D0-0x82447F00, see docs/LIBRARY_CODE.md).
 *
 * The compiled effects of the game contain programs for the console's graphics chip. They cannot be used on the host,
 * and FXLCreateEffect refuses them. It accepts only a PLACEHOLDER of our own, a short text:
 *
 *     TT-HOST-PLACEHOLDER-EFFECT
 *     shared matrix WorldViewProjection     shared: in the pool of all effects
 *     float4 Name 16                        also float, float2, float3, matrix, int, bool, texture; 16: an array
 *     technique draw
 *     end
 *
 * Such an effect has parameters and techniques that can be found, set and begun, but no shaders. With it the rest of
 * the program can be run; it never shows a picture.
 */

#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "graphics/fxl_effect.hpp"
#include "platform/host_log.h"

namespace {

constexpr int32_t kSuccess = 0;
constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001);    // E_NOTIMPL
constexpr int32_t kInvalidData = static_cast<int32_t>(0x8007000D);
constexpr char kMark[] = "TT-HOST-PLACEHOLDER-EFFECT";
constexpr uint32_t kStructure = 1;     // bits 0-1 of FXLParameter::m_info
constexpr uint32_t kArray = 2;
constexpr uint32_t kMaxNumeric = 1024;    // bits in the lists of changed parameters

/** The parameters of an effect or of the pool, as FXLParameter describes them. */
class ParameterTable {
public:
    ParameterTable() { m_entries.push_back({}); m_entryNames.push_back(""); UpdateRoot(); }

    bool Has(const std::string& name) const {
        for (const std::string& other : m_names) {
            if (other == name) {
                return true;
            }
        }
        return false;
    }

    /** False if the type is not known or there is no more room. */
    bool Add(const std::string& typeName, const std::string& name, uint32_t elementCount) {
        static const struct {
            const char* m_pName;
            uint32_t m_type, m_class, m_rows, m_columns;
        } kTypes[] = {
            {"float", FXLParameter::kFloat, FXLParameter::kScalar, 1, 1},
            {"float2", FXLParameter::kFloat, FXLParameter::kVector, 1, 2},
            {"float3", FXLParameter::kFloat, FXLParameter::kVector, 1, 3},
            {"float4", FXLParameter::kFloat, FXLParameter::kVector, 1, 4},
            {"matrix", FXLParameter::kFloat, FXLParameter::kMatrixRows, 4, 4},
            {"int", FXLParameter::kInt, FXLParameter::kScalar, 1, 1},
            {"bool", FXLParameter::kBool, FXLParameter::kScalar, 1, 1},
            {"texture", FXLParameter::kTexture, FXLParameter::kScalar, 1, 1},
        };
        for (const auto& type : kTypes) {
            if (typeName != type.m_pName) {
                continue;
            }
            const uint32_t count = elementCount != 0 ? elementCount : 1;
            if (m_numericCount + count > kMaxNumeric) {
                return false;
            }
            m_ownedNames.push_back(std::make_unique<std::string>(name));
            const char* const pName = m_ownedNames.back()->c_str();
            m_names.push_back(name);
            m_nameList.append(name).push_back('\0');
            if (elementCount != 0) {
                m_entries.push_back({kArray | elementCount << 2, 0, static_cast<uint16_t>(elementCount + 1)});
                m_entryNames.push_back(pName);
            }
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t info = type.m_type << 2 | type.m_class << 4 | (type.m_rows - 1) << 7 |
                                      (type.m_columns - 1) << 9;
                m_entries.push_back({info, 0, static_cast<uint16_t>(m_constants.size())});
                m_entryNames.push_back(pName);
                m_constants.resize(m_constants.size() + type.m_rows, FXLConstant{});
            }
            m_numericCount += count;
            UpdateRoot();
            return true;
        }
        return false;
    }

    uint32_t GetDirtyWords() const { return (m_numericCount + 63) / 64; }

    std::vector<FXLParameter> m_entries;
    std::vector<const char*>  m_entryNames;
    std::vector<FXLConstant>  m_constants;
    std::vector<std::string>  m_names;       // of the parameters that are not part of another one
    std::string               m_nameList;
    uint32_t                  m_numericCount = 0;

private:
    /** Entry 0 stands for a structure of everything. */
    void UpdateRoot() {
        m_entries[0] = {kStructure | static_cast<uint32_t>(m_names.size()) << 2, 0,
                        static_cast<uint16_t>(m_entries.size())};
    }

    std::vector<std::unique_ptr<std::string>> m_ownedNames;
};

struct HostEffectPool : FXLEffectPool {
    ParameterTable m_table;
    const char**   m_ppEntryNames;
    uint32_t       m_refCount;

    /** After the table has grown. */
    void Publish() {
        m_pParameters = m_table.m_entries.data();
        m_pConstants = m_table.m_constants.data();
        m_parameterCount = static_cast<uint32_t>(m_table.m_names.size());
        m_pParameterNames = m_table.m_nameList.c_str();
        m_ppEntryNames = m_table.m_entryNames.data();
    }
};

struct HostTechnique {
    std::string       m_name;
    FXLPass           m_pass;
    FXLPassShaders    m_shaders;
    FXLTechnique      m_technique;
};

struct HostEffect : FXLEffect {
    HostEffectPool*            m_pPool;
    std::string                m_source;
    ParameterTable             m_table;
    std::vector<std::unique_ptr<HostTechnique>> m_techniques;
    std::vector<FXLTechnique*> m_techniqueList;
    std::vector<FXLPass>       m_passes;
    std::vector<uint16_t>      m_noAnnotations;    // zeros, one for each entry of any table
    D3DVertexShader*           m_pNoVertexShader;
    D3DPixelShader*            m_pNoPixelShader;
    FXLRenderStates            m_noRenderStates;
    FXLSamplerStates           m_noSamplerStates;
    uint32_t                   m_refCount;
};

/** Reads the text. False if it is not correct. */
bool Read(HostEffect* pEffect, std::istream& text) {
    std::string line;
    while (std::getline(text, line)) {
        std::istringstream words(line);
        std::string word;
        if (!(words >> word)) {
            continue;
        }
        if (word == "end") {
            return true;
        }
        if (word == "technique") {
            auto pTechnique = std::make_unique<HostTechnique>();
            if (!(words >> pTechnique->m_name)) {
                return false;
            }
            pEffect->m_techniques.push_back(std::move(pTechnique));
            continue;
        }
        const bool isShared = word == "shared";
        std::string name;
        if ((isShared && !(words >> word)) || !(words >> name)) {
            return false;
        }
        uint32_t elementCount = 0;
        words >> elementCount;
        ParameterTable& table = isShared ? pEffect->m_pPool->m_table : pEffect->m_table;
        if (!table.Has(name) && !table.Add(word, name, words.fail() ? 0 : elementCount)) {
            return false;
        }
    }
    return false;
}

/** Points the fields that the game reads to what Read has found. */
void Publish(HostEffect* pEffect) {
    HostEffectPool* const pPool = pEffect->m_pPool;
    pPool->Publish();
    pEffect->m_pPoolDirtyBits = pPool->m_dirtyBits;
    pEffect->m_pPoolUsedBits = pPool->m_usedBits;
    pEffect->m_ppPoolParameters = &pPool->m_pParameters;
    pEffect->m_ppPoolConstants = &pPool->m_pConstants;
    pEffect->m_ppPoolParameterNames = &pPool->m_pParameterNames;
    pEffect->m_pppPoolNames = &pPool->m_ppEntryNames;
    pEffect->m_poolParameterCount = pPool->m_parameterCount;
    pEffect->m_poolDirtyWords = pPool->m_table.GetDirtyWords();

    ParameterTable& table = pEffect->m_table;
    std::memset(pEffect->m_usedBits, 0xFF, sizeof(pEffect->m_usedBits));
    pEffect->m_pParameters = table.m_entries.data();
    pEffect->m_pConstants = table.m_constants.data();
    pEffect->m_constantBytes = static_cast<uint32_t>(table.m_constants.size() * sizeof(FXLConstant));
    pEffect->m_parameterCount = static_cast<uint32_t>(table.m_names.size());
    pEffect->m_dirtyWords = table.GetDirtyWords();
    pEffect->m_pParameterNames = table.m_nameList.c_str();
    pEffect->m_ppNames = table.m_entryNames.data();

    const uint32_t techniqueCount = static_cast<uint32_t>(pEffect->m_techniques.size());
    for (uint32_t i = 0; i < techniqueCount; ++i) {
        HostTechnique& technique = *pEffect->m_techniques[i];
        technique.m_shaders = {};
        technique.m_shaders.m_ppVertexShader = &pEffect->m_pNoVertexShader;
        technique.m_shaders.m_ppPixelShader = &pEffect->m_pNoPixelShader;
        technique.m_pass = {};
        technique.m_pass.m_pShaders = &technique.m_shaders;
        technique.m_pass.m_pRenderStates = &pEffect->m_noRenderStates;
        technique.m_pass.m_pSamplerStates = &pEffect->m_noSamplerStates;
        technique.m_technique = {technique.m_name.c_str(), 1, 0, {&technique.m_pass}};
        pEffect->m_techniqueList.push_back(&technique.m_technique);
        pEffect->m_passes.push_back(technique.m_pass);
    }
    pEffect->m_ppTechniques = pEffect->m_techniqueList.data();
    pEffect->m_techniqueCount = techniqueCount;
    pEffect->m_pPasses = pEffect->m_passes.data();

    pEffect->m_noAnnotations.assign(0x4000, 0);    // an entry number has 14 bits
    uint16_t* const pZeros = pEffect->m_noAnnotations.data();
    pEffect->m_pTechniqueAnnotations = pZeros;
    pEffect->m_pPassAnnotations = pZeros;
    pEffect->m_pParameterAnnotations = pZeros;
    pEffect->m_pPoolAnnotations = pZeros;
    pEffect->m_pPoolAnnotationCounts = pZeros;
}

int32_t Create(void* pDevice, const std::string& source, HostEffectPool* pPool, FXLEffect** ppEffect) {
    std::unique_ptr<HostEffect> pEffect(new HostEffect());
    pEffect->m_pPool = pPool;
    pEffect->m_source = source;
    pEffect->m_refCount = 1;
    pEffect->m_pDevice = static_cast<D3DDevice*>(pDevice);
    std::istringstream text(source);
    std::string mark;
    std::getline(text, mark);
    if (!Read(pEffect.get(), text)) {
        fprintf(stderr, "[host] A placeholder effect is not correct, see src/platform/fxl.cpp.\n");
        pPool->Publish();
        return kInvalidData;
    }
    Publish(pEffect.get());
    ++pPool->m_refCount;
    *ppEffect = pEffect.release();
    return kSuccess;
}

}  // namespace

extern "C" {

/** All parameters are used until the game says otherwise. @ 0x824455D0 */
int32_t FXLCreateEffectPool(FXLEffectPool** ppPool) {
    HostEffectPool* const pPool = new HostEffectPool();
    std::memset(pPool->m_usedBits, 0xFF, sizeof(pPool->m_usedBits));
    pPool->m_refCount = 1;
    pPool->Publish();
    *ppPool = pPool;
    return kSuccess;
}

/** @ 0x824456A8 — returns the number of users that are left. */
int32_t FXLEffectPool_Release(FXLEffectPool* pPool) {
    HostEffectPool* const pHostPool = static_cast<HostEffectPool*>(pPool);
    const int32_t count = static_cast<int32_t>(--pHostPool->m_refCount);
    if (count == 0) {
        delete pHostPool;
    }
    return count;
}

/** @ 0x82445778 */
int32_t FXLCreateEffect(void* pDevice, const void* pData, FXLEffectPool* pPool, FXLEffect** ppEffect) {
    *ppEffect = nullptr;
    const char* const pText = static_cast<const char*>(pData);
    if (std::memcmp(pText, kMark, sizeof(kMark) - 1) != 0) {
        HOST_NOT_IMPLEMENTED("effects with shaders of the console");
        return kNotImplemented;
    }
    HOST_NOT_IMPLEMENTED("shaders; a placeholder effect is used");
    // The size is not known. The last line of a placeholder is "end".
    const char* const pEnd = std::strstr(pText, "\nend\n");
    if (pEnd == nullptr) {
        return kInvalidData;
    }
    return Create(pDevice, std::string(pText, pEnd + 5), static_cast<HostEffectPool*>(pPool), ppEffect);
}

/** The copy gets the current values. @ 0x82445D00 */
int32_t FXLEffect_Clone(const FXLEffect* pEffect, FXLEffect** ppClone) {
    const HostEffect* const pSource = static_cast<const HostEffect*>(pEffect);
    *ppClone = nullptr;
    const int32_t result = Create(pSource->m_pDevice, pSource->m_source, pSource->m_pPool, ppClone);
    if (result == kSuccess) {
        std::memcpy((*ppClone)->m_pConstants, pSource->m_pConstants, pSource->m_constantBytes);
    }
    return result;
}

/** @ 0x82445BF8 */
int32_t FXLEffect_Release(FXLEffect* pEffect) {
    HostEffect* const pHostEffect = static_cast<HostEffect*>(pEffect);
    const int32_t count = static_cast<int32_t>(--pHostEffect->m_refCount);
    if (count == 0) {
        FXLEffectPool_Release(pHostEffect->m_pPool);
        delete pHostEffect;
    }
    return count;
}

/** Sends the changed parameters to the shaders. There are none. @ 0x82446370 */
void FXLEffect_FlushConstants(FXLEffect* pEffect) {
    std::memset(pEffect->m_dirtyBits, 0, sizeof(pEffect->m_dirtyBits));
    std::memset(pEffect->m_pPoolDirtyBits, 0, 0x80);
}

/** Reads an annotation; a placeholder has none, so the game does not get here. @ 0x82446330 */
void FXLEffect_GetScalar(const FXLEffect* /*pEffect*/, FXLHANDLE /*handle*/, void* pOut) {
    HOST_NOT_IMPLEMENTED("annotations");
    *static_cast<uint32_t*>(pOut) = 0;
}

}  // extern "C"
