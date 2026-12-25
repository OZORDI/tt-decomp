/**
 * fxl.cpp — the FXLite effect library for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces a library of the console (0x824455D0-0x82447F00, see docs/LIBRARY_CODE.md).
 *
 * Supports both:
 *   1. Real compiled Xbox 360 FXLite binaries (big-endian magic 0xA3D70101): parses parameters,
 *      shared pool parameters, byte-swapped default constants, techniques, passes, and embedded
 *      Xenos shader containers (0x102A0E00 / 0x102A0E01). On macOS, SHA-256 digests of embedded
 *      containers match the AOT-compiled Metal/SPIR-V artifacts under shaders/aot/.
 *   2. Text placeholder effects ("TT-HOST-PLACEHOLDER-EFFECT") used by build/host_game.
 */

#include <cstring>
#include <cstdio>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#if defined(__APPLE__)
#include <CommonCrypto/CommonDigest.h>
#endif

#include "graphics/fxl_effect.hpp"
#include "platform/host_log.h"

namespace {

constexpr int32_t kSuccess = 0;
constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001);    // E_NOTIMPL
constexpr int32_t kInvalidData = static_cast<int32_t>(0x8007000D);
constexpr uint32_t kFxlMagic = 0xA3D70101u;
constexpr uint32_t kFxlHeaderBytes = 12u;
constexpr char kMark[] = "TT-HOST-PLACEHOLDER-EFFECT";
constexpr uint32_t kStructure = 1;     // bits 0-1 of FXLParameter::m_info
constexpr uint32_t kArray = 2;
constexpr uint32_t kMaxNumeric = 1024;    // bits in the lists of changed parameters

inline uint16_t ReadBE16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

inline uint32_t ReadBE32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

inline bool InRange(size_t offset, size_t count, size_t total) {
    return offset <= total && count <= total - offset;
}

inline const char* ReadCStr(const uint8_t* base, size_t size, uint32_t relOffset) {
    if (!InRange(relOffset, 1, size)) {
        return "";
    }
    const char* str = reinterpret_cast<const char*>(base + relOffset);
    const void* nul = std::memchr(str, '\0', size - relOffset);
    return nul != nullptr ? str : "";
}

std::string ComputeSha256Hex(const uint8_t* data, size_t len) {
#if defined(__APPLE__)
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(data, static_cast<CC_LONG>(len), digest);
    char hex[CC_SHA256_DIGEST_LENGTH * 2 + 1];
    for (int i = 0; i < CC_SHA256_DIGEST_LENGTH; ++i) {
        std::snprintf(hex + i * 2, 3, "%02x", digest[i]);
    }
    hex[CC_SHA256_DIGEST_LENGTH * 2] = '\0';
    return std::string(hex);
#else
    (void)data;
    (void)len;
    return {};
#endif
}

/** The parameters of an effect or of the pool, as FXLParameter describes them. */
class ParameterTable {
public:
    ParameterTable() {
        m_entries.push_back({});
        m_entryNames.push_back("");
        UpdateRoot();
    }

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

    /** Copies one top-level parameter (and any nested container entries) from a binary FXLite table. */
    bool AppendBinaryEntry(const uint8_t* body, size_t bodySize,
                           uint32_t paramTableOff, uint32_t constTableOff,
                           uint32_t entryIdx, const std::string& name, uint32_t* pNextIdx) {
        if (!InRange(paramTableOff + static_cast<size_t>(entryIdx) * 8u, 8u, bodySize)) {
            return false;
        }
        const uint8_t* pRaw = body + paramTableOff + static_cast<size_t>(entryIdx) * 8u;
        FXLParameter head{};
        head.m_info = ReadBE32(pRaw);
        head.m_unk04 = ReadBE16(pRaw + 4);
        head.m_register = ReadBE16(pRaw + 6);

        const uint32_t span = head.IsContainer() ? head.m_register : 1u;
        if (span == 0 || span > 512u ||
            !InRange(paramTableOff + static_cast<size_t>(entryIdx) * 8u, static_cast<size_t>(span) * 8u, bodySize)) {
            return false;
        }
        *pNextIdx = entryIdx + span;

        if (Has(name)) {
            return true;
        }

        uint32_t numericAdded = 0;
        for (uint32_t s = 0; s < span; ++s) {
            const uint8_t* pItem = body + paramTableOff + static_cast<size_t>(entryIdx + s) * 8u;
            if ((ReadBE32(pItem) & 3u) == 0) {
                ++numericAdded;
            }
        }
        if (m_numericCount + numericAdded > kMaxNumeric) {
            return false;
        }

        m_ownedNames.push_back(std::make_unique<std::string>(name));
        const char* const pName = m_ownedNames.back()->c_str();
        m_names.push_back(name);
        m_nameList.append(name).push_back('\0');

        for (uint32_t s = 0; s < span; ++s) {
            const uint8_t* pItem = body + paramTableOff + static_cast<size_t>(entryIdx + s) * 8u;
            FXLParameter entry{};
            entry.m_info = ReadBE32(pItem) & 0x001FFFFFu;    // annotations not yet populated
            entry.m_unk04 = ReadBE16(pItem + 4);
            entry.m_register = ReadBE16(pItem + 6);
            if (!entry.IsContainer()) {
                const uint32_t srcReg = entry.m_register;
                const uint32_t rows = entry.GetRows();
                const uint32_t dstReg = static_cast<uint32_t>(m_constants.size());
                // Guard against uint16_t register overflow
                if (dstReg + rows > 0xFFFFu) {
                    return false;
                }
                m_constants.resize(dstReg + rows, FXLConstant{});
                if (constTableOff != 0 && entry.GetType() != FXLParameter::kTexture) {
                    for (uint32_t r = 0; r < rows; ++r) {
                        const size_t srcOff = static_cast<size_t>(constTableOff) +
                                              static_cast<size_t>(srcReg + r) * sizeof(FXLConstant);
                        if (InRange(srcOff, sizeof(FXLConstant), bodySize)) {
                            for (int c = 0; c < 4; ++c) {
                                m_constants[dstReg + r].u[c] = ReadBE32(body + srcOff + c * 4);
                            }
                        }
                    }
                }
                entry.m_register = static_cast<uint16_t>(dstReg);
                ++m_numericCount;
            }
            m_entries.push_back(entry);
            m_entryNames.push_back(pName);
        }

        UpdateRoot();
        return true;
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

struct HostShaderRecord {
    D3DVertexShader m_vs{};
    D3DPixelShader  m_ps{};
    std::string     m_sha256;
    uint32_t        m_virtualSize = 0;
    uint32_t        m_physicalSize = 0;
};

struct HostPass {
    FXLPass           m_pass{};
    FXLPassShaders    m_shaders{};
    D3DVertexShader*  m_pVertexShader = nullptr;
    D3DPixelShader*   m_pPixelShader = nullptr;
    std::string       m_vsSha256;
    std::string       m_psSha256;
};

struct HostTechnique {
    std::string                              m_name;
    std::vector<std::unique_ptr<HostPass>>   m_passes;
    std::vector<FXLPass*>                    m_passPtrs;
    std::vector<uint8_t>                     m_storage;    // FXLTechnique with trailing m_aPasses[]
    FXLTechnique*                            m_pTechnique = nullptr;
};

struct HostEffect : FXLEffect {
    HostEffectPool*                             m_pPool;
    std::string                                 m_source;
    std::vector<uint8_t>                        m_rawBinary;
    ParameterTable                              m_table;
    std::vector<std::unique_ptr<HostTechnique>> m_techniques;
    std::vector<FXLTechnique*>                  m_techniqueList;
    std::vector<FXLPass>                        m_passes;
    std::vector<std::unique_ptr<HostShaderRecord>> m_shaderRecords;
    std::vector<uint16_t>                       m_noAnnotations;    // zeros, one for each entry of any table
    D3DVertexShader*                            m_pNoVertexShader = nullptr;
    D3DPixelShader*                             m_pNoPixelShader = nullptr;
    FXLRenderStates                             m_noRenderStates{};
    FXLSamplerStates                            m_noSamplerStates{};
    uint32_t                                    m_refCount;
    bool                                        m_isBinary = false;
};

/** Reads the placeholder text. False if it is not correct. */
bool ReadText(HostEffect* pEffect, std::istream& text) {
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
            pTechnique->m_passes.push_back(std::make_unique<HostPass>());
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

D3DVertexShader* ExtractVertexShader(HostEffect* pEffect, const uint8_t* body, size_t bodySize,
                                     uint32_t slotOffset, std::string* pOutHash) {
    if (slotOffset == 0 || !InRange(slotOffset, 8, bodySize)) {
        return nullptr;
    }
    const uint32_t blobSize = ReadBE32(body + slotOffset + 4);
    const size_t blobOff = static_cast<size_t>(slotOffset) + 8u;
    if (blobSize < 36 || !InRange(blobOff, blobSize, bodySize)) {
        return nullptr;
    }
    const uint32_t flags = ReadBE32(body + blobOff);
    if (flags != 0x102A0E01u) {
        return nullptr;
    }
    auto rec = std::make_unique<HostShaderRecord>();
    rec->m_virtualSize = ReadBE32(body + blobOff + 4);
    rec->m_physicalSize = ReadBE32(body + blobOff + 8);
    rec->m_sha256 = ComputeSha256Hex(body + blobOff, blobSize);
    rec->m_vs.m_unk00 = 0x102A0E01u;
    rec->m_vs.m_refCount = 0x40000000;    // owned by HostEffect; prevents XMemFree in D3DVertexShader_Release
    if (pOutHash != nullptr) {
        *pOutHash = rec->m_sha256;
    }
    D3DVertexShader* pOut = &rec->m_vs;
    pEffect->m_shaderRecords.push_back(std::move(rec));
    return pOut;
}

D3DPixelShader* ExtractPixelShader(HostEffect* pEffect, const uint8_t* body, size_t bodySize,
                                   uint32_t slotOffset, std::string* pOutHash) {
    if (slotOffset == 0 || !InRange(slotOffset, 8, bodySize)) {
        return nullptr;
    }
    const uint32_t blobSize = ReadBE32(body + slotOffset + 4);
    const size_t blobOff = static_cast<size_t>(slotOffset) + 8u;
    if (blobSize < 36 || !InRange(blobOff, blobSize, bodySize)) {
        return nullptr;
    }
    const uint32_t flags = ReadBE32(body + blobOff);
    if (flags != 0x102A0E00u) {
        return nullptr;
    }
    auto rec = std::make_unique<HostShaderRecord>();
    rec->m_virtualSize = ReadBE32(body + blobOff + 4);
    rec->m_physicalSize = ReadBE32(body + blobOff + 8);
    rec->m_sha256 = ComputeSha256Hex(body + blobOff, blobSize);
    rec->m_ps.m_unk00 = 0x102A0E00u;
    rec->m_ps.m_refCount = 0x40000000;    // owned by HostEffect; prevents XMemFree in D3DPixelShader_Release
    if (pOutHash != nullptr) {
        *pOutHash = rec->m_sha256;
    }
    D3DPixelShader* pOut = &rec->m_ps;
    pEffect->m_shaderRecords.push_back(std::move(rec));
    return pOut;
}

/** Parses a real big-endian Xbox 360 FXLite binary (magic 0xA3D70101). */
bool ReadBinaryFXL(HostEffect* pEffect, const uint8_t* data, size_t totalBytes) {
    if (totalBytes < kFxlHeaderBytes + 0x2B0u) {
        return false;
    }
    const uint32_t magic = ReadBE32(data);
    const uint32_t bodySize = ReadBE32(data + 4);
    if (magic != kFxlMagic || !InRange(kFxlHeaderBytes, bodySize, totalBytes)) {
        return false;
    }
    const uint8_t* const body = data + kFxlHeaderBytes;

    // 1. Own parameters (FXLEffect offsets +0x108, +0x110, +0x128, +0x288)
    const uint32_t paramTableOff = ReadBE32(body + 0x108);
    const uint32_t paramCount = ReadBE32(body + 0x110);
    const uint32_t constTableOff = ReadBE32(body + 0x128);
    const uint32_t paramNamesOff = ReadBE32(body + 0x288);
    if (paramCount > 0 && paramTableOff != 0 && paramNamesOff != 0) {
        uint32_t entryIdx = 1;
        uint32_t nameCursor = paramNamesOff;
        for (uint32_t i = 0; i < paramCount; ++i) {
            const char* name = ReadCStr(body, bodySize, nameCursor);
            const size_t nameLen = std::strlen(name);
            nameCursor += static_cast<uint32_t>(nameLen + 1);
            uint32_t nextIdx = entryIdx + 1;
            if (!pEffect->m_table.AppendBinaryEntry(body, bodySize, paramTableOff, constTableOff,
                                                    entryIdx, name, &nextIdx)) {
                return false;
            }
            entryIdx = nextIdx;
        }
    }

    // 2. Shared pool parameters (merge into HostEffectPool)
    const uint32_t poolSlotOff = ReadBE32(body + 0x10C);
    const uint32_t poolCount = ReadBE32(body + 0x114);
    if (poolCount > 0 && poolSlotOff != 0 && InRange(poolSlotOff, 16, bodySize)) {
        const uint32_t poolParamOff = ReadBE32(body + poolSlotOff);
        const uint32_t poolConstOff = ReadBE32(body + poolSlotOff + 4);
        const uint32_t poolNamesOff = ReadBE32(body + poolSlotOff + 8);
        if (poolParamOff != 0 && poolNamesOff != 0) {
            uint32_t entryIdx = 1;
            uint32_t nameCursor = poolNamesOff;
            for (uint32_t i = 0; i < poolCount; ++i) {
                const char* name = ReadCStr(body, bodySize, nameCursor);
                const size_t nameLen = std::strlen(name);
                nameCursor += static_cast<uint32_t>(nameLen + 1);
                uint32_t nextIdx = entryIdx + 1;
                if (!pEffect->m_pPool->m_table.AppendBinaryEntry(body, bodySize, poolParamOff, poolConstOff,
                                                                 entryIdx, name, &nextIdx)) {
                    break;
                }
                entryIdx = nextIdx;
            }
        }
    }

    // 3. Techniques, passes, and embedded Xenos shader containers
    const uint32_t techPtrsOff = ReadBE32(body + 0x200);
    const uint32_t techCount = ReadBE32(body + 0x20C);
    if (techCount > 256 || !InRange(techPtrsOff, static_cast<size_t>(techCount) * 4u, bodySize)) {
        return false;
    }

    for (uint32_t t = 0; t < techCount; ++t) {
        const uint32_t techOff = ReadBE32(body + techPtrsOff + t * 4u);
        if (!InRange(techOff, 16u, bodySize)) {
            return false;
        }
        const uint32_t nameOff = ReadBE32(body + techOff);
        const uint32_t passCount = ReadBE32(body + techOff + 4u);
        if (passCount == 0 || passCount > 32u ||
            !InRange(techOff, 12u + static_cast<size_t>(passCount) * 4u, bodySize)) {
            return false;
        }
        auto pTech = std::make_unique<HostTechnique>();
        pTech->m_name = ReadCStr(body, bodySize, nameOff);
        for (uint32_t p = 0; p < passCount; ++p) {
            const uint32_t passOff = ReadBE32(body + techOff + 12u + p * 4u);
            auto pPass = std::make_unique<HostPass>();
            if (InRange(passOff, 20u, bodySize)) {
                const uint32_t shadersOff = ReadBE32(body + passOff + 8u);
                if (shadersOff != 0 && InRange(shadersOff, 0x50u, bodySize)) {
                    const uint32_t vsSlot = ReadBE32(body + shadersOff + 0x48u);
                    const uint32_t psSlot = ReadBE32(body + shadersOff + 0x4Cu);
                    pPass->m_pVertexShader = ExtractVertexShader(pEffect, body, bodySize, vsSlot, &pPass->m_vsSha256);
                    pPass->m_pPixelShader = ExtractPixelShader(pEffect, body, bodySize, psSlot, &pPass->m_psSha256);
                }
            }
            pTech->m_passes.push_back(std::move(pPass));
        }
        pEffect->m_techniques.push_back(std::move(pTech));
    }

    static uint32_t s_loadedBinaryCount = 0;
    ++s_loadedBinaryCount;
    if (s_loadedBinaryCount <= 3 || s_loadedBinaryCount % 25 == 0) {
        std::fprintf(stderr, "[fxl] parsed real FXLite effect #%u (%u params, %u pool, %u techs, %zu shader containers)\n",
                     s_loadedBinaryCount, pEffect->m_table.m_numericCount,
                     pEffect->m_pPool->m_table.m_numericCount, techCount,
                     pEffect->m_shaderRecords.size());
    }
    return true;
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

    pEffect->m_techniqueList.clear();
    pEffect->m_passes.clear();
    for (auto& pTech : pEffect->m_techniques) {
        const uint32_t passCount = static_cast<uint32_t>(pTech->m_passes.size());
        pTech->m_passPtrs.clear();
        for (auto& pPass : pTech->m_passes) {
            pPass->m_shaders = {};
            pPass->m_shaders.m_ppVertexShader = pPass->m_pVertexShader ? &pPass->m_pVertexShader : &pEffect->m_pNoVertexShader;
            pPass->m_shaders.m_ppPixelShader = pPass->m_pPixelShader ? &pPass->m_pPixelShader : &pEffect->m_pNoPixelShader;
            pPass->m_pass = {};
            pPass->m_pass.m_pShaders = &pPass->m_shaders;
            pPass->m_pass.m_pRenderStates = &pEffect->m_noRenderStates;
            pPass->m_pass.m_pSamplerStates = &pEffect->m_noSamplerStates;
            pTech->m_passPtrs.push_back(&pPass->m_pass);
            pEffect->m_passes.push_back(pPass->m_pass);
        }
        const size_t techBytes = sizeof(FXLTechnique) + (passCount > 1 ? (passCount - 1) * sizeof(FXLPass*) : 0);
        pTech->m_storage.assign(techBytes, 0);
        auto* const techStruct = reinterpret_cast<FXLTechnique*>(pTech->m_storage.data());
        techStruct->m_pName = pTech->m_name.c_str();
        techStruct->m_passCount = passCount;
        techStruct->m_annotationCount = 0;
        for (uint32_t i = 0; i < passCount; ++i) {
            techStruct->m_aPasses[i] = pTech->m_passPtrs[i];
        }
        pTech->m_pTechnique = techStruct;
        pEffect->m_techniqueList.push_back(techStruct);
    }
    pEffect->m_ppTechniques = pEffect->m_techniqueList.data();
    pEffect->m_techniqueCount = static_cast<uint32_t>(pEffect->m_techniqueList.size());
    pEffect->m_pPasses = pEffect->m_passes.data();

    pEffect->m_noAnnotations.assign(0x4000, 0);    // an entry number has 14 bits
    uint16_t* const pZeros = pEffect->m_noAnnotations.data();
    pEffect->m_pTechniqueAnnotations = pZeros;
    pEffect->m_pPassAnnotations = pZeros;
    pEffect->m_pParameterAnnotations = pZeros;
    pEffect->m_pPoolAnnotations = pZeros;
    pEffect->m_pPoolAnnotationCounts = pZeros;
}

int32_t CreateFromText(void* pDevice, const std::string& source, HostEffectPool* pPool, FXLEffect** ppEffect) {
    std::unique_ptr<HostEffect> pEffect(new HostEffect());
    pEffect->m_pPool = pPool;
    pEffect->m_source = source;
    pEffect->m_refCount = 1;
    pEffect->m_pDevice = static_cast<D3DDevice*>(pDevice);
    pEffect->m_isBinary = false;
    std::istringstream text(source);
    std::string mark;
    std::getline(text, mark);
    if (!ReadText(pEffect.get(), text)) {
        std::fprintf(stderr, "[host] A placeholder effect is not correct, see src/platform/fxl.cpp.\n");
        pPool->Publish();
        return kInvalidData;
    }
    Publish(pEffect.get());
    ++pPool->m_refCount;
    *ppEffect = pEffect.release();
    return kSuccess;
}

int32_t CreateFromBinary(void* pDevice, const uint8_t* pData, size_t totalBytes, HostEffectPool* pPool,
                         FXLEffect** ppEffect) {
    std::unique_ptr<HostEffect> pEffect(new HostEffect());
    pEffect->m_pPool = pPool;
    pEffect->m_rawBinary.assign(pData, pData + totalBytes);
    pEffect->m_refCount = 1;
    pEffect->m_pDevice = static_cast<D3DDevice*>(pDevice);
    pEffect->m_isBinary = true;
    if (!ReadBinaryFXL(pEffect.get(), pEffect->m_rawBinary.data(), pEffect->m_rawBinary.size())) {
        std::fprintf(stderr, "[fxl] Failed to parse binary FXLite effect (%zu bytes).\n", totalBytes);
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
    if (pData == nullptr || pPool == nullptr) {
        return kInvalidData;
    }
    const auto* const pBytes = static_cast<const uint8_t*>(pData);
    if (ReadBE32(pBytes) == kFxlMagic) {
        const uint32_t bodySize = ReadBE32(pBytes + 4);
        const size_t totalBytes = static_cast<size_t>(kFxlHeaderBytes) + bodySize;
        return CreateFromBinary(pDevice, pBytes, totalBytes, static_cast<HostEffectPool*>(pPool), ppEffect);
    }
    const char* const pText = static_cast<const char*>(pData);
    if (std::memcmp(pText, kMark, sizeof(kMark) - 1) != 0) {
        HOST_NOT_IMPLEMENTED("unknown effect format");
        return kNotImplemented;
    }
    HOST_NOT_IMPLEMENTED("shaders; a placeholder effect is used");
    // The size is not known. The last line of a placeholder is "end".
    const char* const pEnd = std::strstr(pText, "\nend\n");
    if (pEnd == nullptr) {
        return kInvalidData;
    }
    return CreateFromText(pDevice, std::string(pText, pEnd + 5), static_cast<HostEffectPool*>(pPool), ppEffect);
}

/** The copy gets the current values. @ 0x82445D00 */
int32_t FXLEffect_Clone(const FXLEffect* pEffect, FXLEffect** ppClone) {
    const HostEffect* const pSource = static_cast<const HostEffect*>(pEffect);
    *ppClone = nullptr;
    const int32_t result = pSource->m_isBinary
        ? CreateFromBinary(pSource->m_pDevice, pSource->m_rawBinary.data(), pSource->m_rawBinary.size(),
                           pSource->m_pPool, ppClone)
        : CreateFromText(pSource->m_pDevice, pSource->m_source, pSource->m_pPool, ppClone);
    if (result == kSuccess && pSource->m_constantBytes <= (*ppClone)->m_constantBytes) {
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

/** Sends the changed parameters to the shaders. @ 0x82446370 */
void FXLEffect_FlushConstants(FXLEffect* pEffect) {
    std::memset(pEffect->m_dirtyBits, 0, sizeof(pEffect->m_dirtyBits));
    std::memset(pEffect->m_pPoolDirtyBits, 0, 0x80);
}

/** Reads an annotation; not decoded yet. @ 0x82446330 */
void FXLEffect_GetScalar(const FXLEffect* /*pEffect*/, FXLHANDLE /*handle*/, void* pOut) {
    HOST_NOT_IMPLEMENTED("annotations");
    *static_cast<uint32_t*>(pOut) = 0;
}

}  // extern "C"
