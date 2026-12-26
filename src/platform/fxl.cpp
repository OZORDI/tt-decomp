/**
 * fxl.cpp — the FXLite effect library for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces a library of the console (0x824455D0-0x82447F00, see docs/LIBRARY_CODE.md).
 *
 * Supports both:
 *   1. Real compiled Xbox 360 FXLite binaries (big-endian magic 0xA3D70101): parses parameters,
 *      shared pool parameters, byte-swapped default constants, techniques, passes, and embedded
 *      Xenos shader containers (0x102A0E00 / 0x102A0E01). The renderer gets the containers and looks for its own version
 *      of each shader, see platform/host_renderer.hpp.
 *   2. Text placeholder effects ("TT-HOST-PLACEHOLDER-EFFECT") used by build/host_game.
 */

#include <algorithm>
#include <cstring>
#include <cstdio>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "graphics/fxl_effect.hpp"
#include "platform/host_log.h"
#include "platform/host_renderer.hpp"

extern "C" uint32_t g_isPoolStateShared;    // @ 0x825B1F70  see FXLEffect_BeginPass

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
constexpr uint32_t kMaxPoolEntries = 2 * kMaxNumeric;    // with the containers; each has at least one parameter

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

/** The parameters of an effect or of the pool, as FXLParameter describes them. */
class ParameterTable {
public:
    ParameterTable() {
        m_entries.push_back({});
        m_entryNames.push_back("");
        UpdateRoot();
    }

    static constexpr uint32_t kNone = 0xFFFFFFFF;

    /** Index in m_names, or kNone. */
    uint32_t Find(const std::string& name) const {
        for (size_t i = 0; i < m_names.size(); ++i) {
            if (m_names[i] == name) {
                return static_cast<uint32_t>(i);
            }
        }
        return kNone;
    }

    bool Has(const std::string& name) const { return Find(name) != kNone; }

    /** Entry `offset` of a top-level parameter, or kNone if it has fewer of them. */
    uint32_t GetEntry(uint32_t parameter, uint32_t offset) const {
        const uint32_t end = parameter + 1 < m_places.size() ? m_places[parameter + 1].m_entry
                                                             : static_cast<uint32_t>(m_entries.size());
        const uint32_t entry = m_places[parameter].m_entry + offset;
        return entry < end ? entry : kNone;
    }

    /** Number of an entry among the ones that are no containers: its bit in the lists of changed parameters. */
    uint32_t GetNumericIndex(uint32_t parameter, uint32_t entry) const {
        uint32_t index = m_places[parameter].m_numeric;
        for (uint32_t i = m_places[parameter].m_entry; i < entry; ++i) {
            index += m_entries[i].IsContainer() ? 0 : 1;
        }
        return index;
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
            m_places.push_back({static_cast<uint32_t>(m_entries.size()), m_numericCount});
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
        head.m_reservedInWords = ReadBE16(pRaw + 4);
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
        m_places.push_back({static_cast<uint32_t>(m_entries.size()), m_numericCount});
        m_nameList.append(name).push_back('\0');

        for (uint32_t s = 0; s < span; ++s) {
            const uint8_t* pItem = body + paramTableOff + static_cast<size_t>(entryIdx + s) * 8u;
            FXLParameter entry{};
            entry.m_info = ReadBE32(pItem);
            entry.m_reservedInWords = ReadBE16(pItem + 4);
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
    struct Place {
        uint32_t m_entry;      // first entry of the parameter
        uint32_t m_numeric;    // first bit in the lists of changed parameters
    };

    /** Entry 0 stands for a structure of everything. */
    void UpdateRoot() {
        m_entries[0] = {kStructure | static_cast<uint32_t>(m_names.size()) << 2, 0,
                        static_cast<uint16_t>(m_entries.size())};
    }

    std::vector<std::unique_ptr<std::string>> m_ownedNames;
    std::vector<Place> m_places;    // for each of m_names
};

struct HostEffectPool : FXLEffectPool {
    ParameterTable m_table;
    const char**   m_ppEntryNames;
    uint32_t       m_refCount;
    uint32_t       m_publishedCount;    // numeric parameters that are in the pool already

    /**
     * After the table has grown. The new parameters count as changed, because the shaders do not have their first values yet;
     * the ambient light, for example, is never set before the first level. See 0x82440D50 of the original.
     */
    void Publish() {
        for (; m_publishedCount < m_table.m_numericCount; ++m_publishedCount) {
            FXLEffect::SetDirty(m_dirtyBits, m_publishedCount);
        }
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
    const uint8_t*  m_pContainer = nullptr;    // in HostEffect::m_rawBinary
    uint32_t        m_containerSize = 0;
    uint32_t        m_virtualSize = 0;
    uint32_t        m_physicalSize = 0;
};

/** A parameter that a shader of a pass uses, and where the shader expects it. */
struct Upload {
    enum Kind : uint8_t { kVector, kBool, kTexture };
    Kind     m_kind;
    bool     m_isPooled;
    bool     m_isPixel;
    uint8_t  m_count;       // registers, or components of a bool
    uint16_t m_register;    // of a texture: the sampler
    uint16_t m_numeric;     // bit in the list of changed parameters
    uint32_t m_entry;       // in the parameter table
};

struct HostPass {
    FXLPass           m_pass{};
    FXLPassShaders    m_shaders{};
    D3DVertexShader*  m_pVertexShader = nullptr;
    D3DPixelShader*   m_pPixelShader = nullptr;
    std::vector<Upload>        m_uploads;
    std::vector<unsigned char> m_renderStates;     // FXLRenderStates and FXLSamplerStates with all their entries
    std::vector<unsigned char> m_samplerStates;
};

struct HostTechnique {
    std::string                              m_name;
    uint32_t                                 m_annotationCount = 0;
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
    std::vector<FXLHANDLE>                      m_topParameters;
    std::vector<FXLParameter>                   m_annotations;
    std::vector<const char*>                    m_annotationNames;
    std::vector<char>                           m_annotationTexts;    // texts as in the file, numbers in the host's byte order
    std::vector<uint16_t>                       m_techniqueAnnotations;    // for each its first annotation
    std::vector<uint16_t>                       m_passAnnotations;
    std::vector<uint16_t>                       m_parameterAnnotations;
    std::vector<uint16_t>                       m_poolAnnotations;         // by the entry in our pool, which still grows
    std::vector<uint16_t>                       m_poolAnnotationCounts;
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

/** Without what may follow it in the slot: the name of the host's version depends on the bytes. */
uint32_t GetShaderSize(const HostShaderRecord& record) {
    const uint32_t size = record.m_virtualSize + record.m_physicalSize;
    return size <= record.m_containerSize ? size : record.m_containerSize;
}

D3DVertexShader* ExtractVertexShader(HostEffect* pEffect, const uint8_t* body, size_t bodySize,
                                     uint32_t slotOffset) {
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
    rec->m_pContainer = body + blobOff;
    rec->m_containerSize = blobSize;
    rec->m_vs.m_hostShader = hostRenderer_AddShader(rec->m_pContainer, GetShaderSize(*rec));
    rec->m_vs.m_refCount = 0x40000000;    // owned by HostEffect; prevents XMemFree in D3DVertexShader_Release
    D3DVertexShader* pOut = &rec->m_vs;
    pEffect->m_shaderRecords.push_back(std::move(rec));
    return pOut;
}

D3DPixelShader* ExtractPixelShader(HostEffect* pEffect, const uint8_t* body, size_t bodySize,
                                   uint32_t slotOffset) {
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
    rec->m_pContainer = body + blobOff;
    rec->m_containerSize = blobSize;
    rec->m_ps.m_hostShader = hostRenderer_AddShader(rec->m_pContainer, GetShaderSize(*rec));
    rec->m_ps.m_refCount = 0x40000000;    // owned by HostEffect; prevents XMemFree in D3DPixelShader_Release
    D3DPixelShader* pOut = &rec->m_ps;
    pEffect->m_shaderRecords.push_back(std::move(rec));
    return pOut;
}

/** For every entry of a table in the file: its number in our table, and its bit in the lists of changed parameters. */
struct EntryMap {
    std::vector<uint32_t> m_entries{0};
    std::vector<uint32_t> m_numerics;    // by the bit in the file

    void Append(const ParameterTable& table, const char* name, const uint8_t* pRaw, uint32_t first, uint32_t next) {
        const uint32_t parameter = table.Find(name);
        for (uint32_t i = first; i < next; ++i) {
            const uint32_t entry = parameter != ParameterTable::kNone ? table.GetEntry(parameter, i - first)
                                                                      : ParameterTable::kNone;
            m_entries.push_back(entry);
            if ((ReadBE32(pRaw + i * 8u) & 3u) == 0) {
                m_numerics.push_back(entry != ParameterTable::kNone ? table.GetNumericIndex(parameter, entry)
                                                                    : ParameterTable::kNone);
            }
        }
    }
};

/**
 * What FXLEffect_FlushConstants sends (0x82446370). The shaders of a pass begin with 16 lists of bits, one bit for each
 * parameter: the effect's own ones for vertex and pixel shader as float, int, bool and texture, then those in the pool.
 * Behind them are the addresses of two tables with 16 bytes for each parameter: its handle, its place in the vertex
 * shader and in the pixel shader, and the first registers of ints and bools.
 */
void ReadUploads(const uint8_t* body, size_t bodySize, uint32_t shadersOffset, const EntryMap& own, const EntryMap& pool,
                 std::vector<Upload>* pUploads) {
    for (uint32_t list = 0; list < 16; ++list) {
        const bool isPooled = list >= 8;
        const bool isPixel = (list & 1) != 0;
        const uint32_t kind = list / 2 % 4;    // 0 float, 1 int, 2 bool, 3 texture
        const EntryMap& map = isPooled ? pool : own;
        const uint32_t bits = ReadBE32(body + shadersOffset + list * 4u);
        const uint32_t table = ReadBE32(body + shadersOffset + (isPooled ? 0x44u : 0x40u));
        for (uint32_t i = 0; i < map.m_numerics.size(); ++i) {
            if (!InRange(bits + i / 8u, 1, bodySize) || (body[bits + i / 8u] >> (7 - i % 8u) & 1) == 0) {
                continue;
            }
            if (!InRange(table + i * 16u, 16, bodySize)) {
                return;
            }
            const uint8_t* const pPlace = body + table + i * 16u;
            const uint32_t entry = ReadBE32(pPlace) >> 18;
            if (entry >= map.m_entries.size() || map.m_entries[entry] == ParameterTable::kNone ||
                map.m_numerics[i] == ParameterTable::kNone) {
                continue;
            }
            const uint32_t place = ReadBE32(pPlace + (isPixel ? 8 : 4));
            Upload upload{};
            upload.m_isPooled = isPooled;
            upload.m_isPixel = isPixel;
            upload.m_numeric = static_cast<uint16_t>(map.m_numerics[i]);
            upload.m_entry = map.m_entries[entry];
            switch (kind) {
            case 0:
                upload.m_kind = Upload::kVector;
                upload.m_register = static_cast<uint16_t>(place & 0x3FF);
                upload.m_count = static_cast<uint8_t>((place >> 10 & 3) + 1);
                break;
            case 2:
                upload.m_kind = Upload::kBool;
                upload.m_register = pPlace[isPixel ? 14 : 15];
                upload.m_count = static_cast<uint8_t>((place >> 30) + 1);
                break;
            case 3:
                upload.m_kind = Upload::kTexture;
                upload.m_register = static_cast<uint16_t>(place >> 22 & 0xFF);
                upload.m_count = 1;
                break;
            default:
                HOST_NOT_IMPLEMENTED("effect parameters for the counters of loops");    // no effect of the game has them
                continue;
            }
            pUploads->push_back(upload);
        }
    }
}

/** Copies a list of render states (2 masks, count, pairs) or sampler states (16 masks) in the host's byte order. */
bool ReadStates(const uint8_t* body, size_t bodySize, uint32_t offset, uint32_t maskCount, bool isSampler,
                std::vector<unsigned char>* pStates) {
    const uint32_t countOffset = maskCount * 8u;
    if (offset == 0 || !InRange(offset, countOffset + 4u, bodySize)) {
        return false;
    }
    const uint32_t count = ReadBE32(body + offset + countOffset);
    const uint32_t size = countOffset + 4u + count * 8u;
    if (count > 0x400 || !InRange(offset, size, bodySize)) {
        return false;
    }
    pStates->assign(size, 0);
    unsigned char* const pOut = pStates->data();
    for (uint32_t i = 0; i < maskCount; ++i) {
        const uint64_t mask = static_cast<uint64_t>(ReadBE32(body + offset + i * 8u)) << 32 |
                              ReadBE32(body + offset + i * 8u + 4u);
        std::memcpy(pOut + i * 8u, &mask, sizeof(mask));
    }
    std::memcpy(pOut + countOffset, &count, sizeof(count));
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t* const pIn = body + offset + countOffset + 4u + i * 8u;
        unsigned char* const pState = pOut + countOffset + 4u + i * 8u;
        const uint32_t value = ReadBE32(pIn + 4);
        if (isSampler) {
            const uint16_t place[2] = {ReadBE16(pIn), ReadBE16(pIn + 2)};
            std::memcpy(pState, place, sizeof(place));
        } else {
            const uint32_t state = ReadBE32(pIn);
            std::memcpy(pState, &state, sizeof(state));
        }
        std::memcpy(pState + 4, &value, sizeof(value));
    }
    return true;
}

/** The handles of all parameters that are not part of another one, in the order of the file. */
bool ReadTopParameters(HostEffect* pEffect, const uint8_t* body, size_t bodySize, const EntryMap& own, const EntryMap& pool) {
    const uint32_t offset = ReadBE32(body + 0x2A8);
    const uint32_t count = ReadBE32(body + 0x2AC);
    if (!InRange(offset, static_cast<size_t>(count) * 4u, bodySize)) {
        return false;
    }
    for (uint32_t i = 0; i < count; ++i) {
        const FXLHANDLE handle = ReadBE32(body + offset + i * 4u);
        const EntryMap& map = FXLEffect::IsPooled(handle) ? pool : own;
        const uint32_t entry = handle >> 18;
        const uint32_t numeric = FXLEffect::GetIndex(handle);
        if (entry < map.m_entries.size() && numeric < map.m_numerics.size() &&
            map.m_entries[entry] != ParameterTable::kNone && map.m_numerics[numeric] != ParameterTable::kNone) {
            pEffect->m_topParameters.push_back(map.m_entries[entry] << 18 | map.m_numerics[numeric] << 1 | (handle & 1));
        }
    }
    return true;
}

/** Copies a list with one number for each entry of a table to the places of our own table. */
bool ReadAnnotationList(const uint8_t* body, size_t bodySize, uint32_t offset, const EntryMap& map,
                        std::vector<uint16_t>* pList) {
    if (!InRange(offset, map.m_entries.size() * 2u, bodySize)) {
        return false;
    }
    for (size_t i = 1; i < map.m_entries.size(); ++i) {
        if (map.m_entries[i] < pList->size()) {
            (*pList)[map.m_entries[i]] = ReadBE16(body + offset + i * 2u);
        }
    }
    return true;
}

/** The additional values of the parameters, techniques and passes; see FXLEffect::m_pAnnotations. */
bool ReadAnnotations(HostEffect* pEffect, const uint8_t* body, size_t bodySize, const EntryMap& own, const EntryMap& pool) {
    const uint32_t table = ReadBE32(body + 0x260);
    const uint32_t count = ReadBE32(body + 0x264);
    const uint32_t texts = ReadBE32(body + 0x26C);
    const uint32_t textBytes = ReadBE32(body + 0x270);
    const uint32_t names = ReadBE32(body + 0x2A0);
    if (count == 0) {
        return true;
    }
    if (!InRange(table, static_cast<size_t>(count) * 8u, bodySize) || !InRange(texts, textBytes, bodySize) ||
        !InRange(names, static_cast<size_t>(count) * 4u, bodySize)) {
        return false;
    }
    pEffect->m_annotationTexts.assign(body + texts, body + texts + textBytes);
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t* const pRaw = body + table + i * 8u;
        const FXLParameter annotation = {ReadBE32(pRaw), ReadBE16(pRaw + 4), ReadBE16(pRaw + 6)};
        pEffect->m_annotations.push_back(annotation);
        pEffect->m_annotationNames.push_back(ReadCStr(body, bodySize, ReadBE32(body + names + i * 4u)));
        if (annotation.IsContainer()) {
            continue;
        }
        const size_t place = annotation.m_register * 4u;
        if (annotation.GetType() == FXLParameter::kText) {
            if (place >= textBytes || std::memchr(body + texts + place, '\0', textBytes - place) == nullptr) {
                return false;
            }
            continue;
        }
        const uint32_t numbers = annotation.GetRows() * annotation.GetColumns();
        if (!InRange(place, numbers * 4u, textBytes)) {
            return false;
        }
        for (uint32_t k = 0; k < numbers; ++k) {
            const uint32_t value = ReadBE32(body + texts + place + k * 4u);
            std::memcpy(pEffect->m_annotationTexts.data() + place + k * 4u, &value, sizeof(value));
        }
    }

    pEffect->m_ownAnnotationCount = ReadBE32(body + 0x268);
    const auto readAll = [&](uint32_t offset, size_t number, std::vector<uint16_t>* pList) {
        if (!InRange(offset, number * 2u, bodySize)) {
            return false;
        }
        for (size_t i = 0; i < number; ++i) {
            pList->push_back(ReadBE16(body + offset + i * 2u));
        }
        return true;
    };
    pEffect->m_parameterAnnotations.assign(pEffect->m_table.m_entries.size(), 0);
    pEffect->m_poolAnnotations.assign(kMaxPoolEntries, 0);
    pEffect->m_poolAnnotationCounts.assign(kMaxPoolEntries, 0);
    return readAll(ReadBE32(body + 0x274), ReadBE32(body + 0x20C), &pEffect->m_techniqueAnnotations) &&
           readAll(ReadBE32(body + 0x278), ReadBE32(body + 0x220), &pEffect->m_passAnnotations) &&
           ReadAnnotationList(body, bodySize, ReadBE32(body + 0x27C), own, &pEffect->m_parameterAnnotations) &&
           ReadAnnotationList(body, bodySize, ReadBE32(body + 0x280), pool, &pEffect->m_poolAnnotations) &&
           ReadAnnotationList(body, bodySize, ReadBE32(body + 0x284), pool, &pEffect->m_poolAnnotationCounts);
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

    EntryMap ownMap;
    EntryMap poolMap;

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
            ownMap.Append(pEffect->m_table, name, body + paramTableOff, entryIdx, nextIdx);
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
                poolMap.Append(pEffect->m_pPool->m_table, name, body + poolParamOff, entryIdx, nextIdx);
                entryIdx = nextIdx;
            }
        }
    }

    if (pEffect->m_pPool->m_table.m_entries.size() > kMaxPoolEntries ||
        !ReadTopParameters(pEffect, body, bodySize, ownMap, poolMap) ||
        !ReadAnnotations(pEffect, body, bodySize, ownMap, poolMap)) {
        return false;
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
        pTech->m_annotationCount = ReadBE32(body + techOff + 8u);
        for (uint32_t p = 0; p < passCount; ++p) {
            const uint32_t passOff = ReadBE32(body + techOff + 12u + p * 4u);
            auto pPass = std::make_unique<HostPass>();
            if (InRange(passOff, 20u, bodySize)) {
                pPass->m_pass.m_annotationCount = ReadBE32(body + passOff + 4u);
                const uint32_t shadersOff = ReadBE32(body + passOff + 8u);
                if (shadersOff != 0 && InRange(shadersOff, 0x50u, bodySize)) {
                    const uint32_t vsSlot = ReadBE32(body + shadersOff + 0x48u);
                    const uint32_t psSlot = ReadBE32(body + shadersOff + 0x4Cu);
                    pPass->m_pVertexShader = ExtractVertexShader(pEffect, body, bodySize, vsSlot);
                    pPass->m_pPixelShader = ExtractPixelShader(pEffect, body, bodySize, psSlot);
                    ReadUploads(body, bodySize, shadersOff, ownMap, poolMap, &pPass->m_uploads);
                }
                ReadStates(body, bodySize, ReadBE32(body + passOff + 0xCu), 2, false, &pPass->m_renderStates);
                ReadStates(body, bodySize, ReadBE32(body + passOff + 0x10u), 16, true, &pPass->m_samplerStates);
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
            pPass->m_pass.m_pShaders = &pPass->m_shaders;
            pPass->m_pass.m_pRenderStates = pPass->m_renderStates.empty()
                ? &pEffect->m_noRenderStates : reinterpret_cast<FXLRenderStates*>(pPass->m_renderStates.data());
            pPass->m_pass.m_pSamplerStates = pPass->m_samplerStates.empty()
                ? &pEffect->m_noSamplerStates : reinterpret_cast<FXLSamplerStates*>(pPass->m_samplerStates.data());
            pTech->m_passPtrs.push_back(&pPass->m_pass);
            pEffect->m_passes.push_back(pPass->m_pass);
        }
        const size_t techBytes = sizeof(FXLTechnique) + (passCount > 1 ? (passCount - 1) * sizeof(FXLPass*) : 0);
        pTech->m_storage.assign(techBytes, 0);
        auto* const techStruct = reinterpret_cast<FXLTechnique*>(pTech->m_storage.data());
        techStruct->m_pName = pTech->m_name.c_str();
        techStruct->m_passCount = passCount;
        techStruct->m_annotationCount = pTech->m_annotationCount;
        for (uint32_t i = 0; i < passCount; ++i) {
            techStruct->m_aPasses[i] = pTech->m_passPtrs[i];
        }
        pTech->m_pTechnique = techStruct;
        pEffect->m_techniqueList.push_back(techStruct);
    }
    pEffect->m_ppTechniques = pEffect->m_techniqueList.data();
    pEffect->m_techniqueCount = static_cast<uint32_t>(pEffect->m_techniqueList.size());
    pEffect->m_pPasses = pEffect->m_passes.data();

    pEffect->m_passCount = static_cast<uint32_t>(pEffect->m_passes.size());

    pEffect->m_pTopParameters = pEffect->m_topParameters.data();
    pEffect->m_topParameterCount = static_cast<uint32_t>(pEffect->m_topParameters.size());

    pEffect->m_pAnnotations = pEffect->m_annotations.data();
    pEffect->m_annotationCount = static_cast<uint32_t>(pEffect->m_annotations.size());
    pEffect->m_ppAnnotationNames = pEffect->m_annotationNames.data();
    pEffect->m_pAnnotationTexts = pEffect->m_annotationTexts.data();
    // FXLEffect_GetAnnotation looks into the lists also if there is no annotation.
    pEffect->m_techniqueAnnotations.resize(pEffect->m_techniques.size());
    pEffect->m_passAnnotations.resize(pEffect->m_passes.size());
    pEffect->m_parameterAnnotations.resize(table.m_entries.size());
    pEffect->m_poolAnnotations.resize(kMaxPoolEntries);
    pEffect->m_poolAnnotationCounts.resize(kMaxPoolEntries);
    pEffect->m_pTechniqueAnnotations = pEffect->m_techniqueAnnotations.data();
    pEffect->m_pPassAnnotations = pEffect->m_passAnnotations.data();
    pEffect->m_pParameterAnnotations = pEffect->m_parameterAnnotations.data();
    pEffect->m_pPoolAnnotations = pEffect->m_poolAnnotations.data();
    pEffect->m_pPoolAnnotationCounts = pEffect->m_poolAnnotationCounts.data();
}

int32_t CreateFromText(void* pDevice, const std::string& source, HostEffectPool* pPool, FXLEffect** ppEffect) {
    std::unique_ptr<HostEffect> pEffect(new HostEffect());
    pEffect->m_pPool = pPool;
    pEffect->m_pEffectPool = pPool;     // FXLEffect_BeginPass reads it: the pool keeps its state from shader to shader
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

/**
 * Notes which registers belong to the pool and which to the effects' own parameters (0x82441D08). If one is used for both,
 * the values of the pool do not stay in their registers from shader to shader, and FXLEffect_BeginPass has to send
 * them again with each new one. This is never taken back.
 */
void FindSharedRegisters(const HostEffect& effect) {
    constexpr uint32_t kKinds = 3, kStages = 2, kRegisters = 256;
    enum : uint8_t { kOwn = 1, kPooled = 2 };
    static uint8_t s_users[kKinds][kStages][kRegisters];
    for (const auto& pTechnique : effect.m_techniques) {
        for (const auto& pPass : pTechnique->m_passes) {
            for (const Upload& upload : pPass->m_uploads) {
                uint8_t* const pUsers = s_users[upload.m_kind][upload.m_isPixel ? 1 : 0];
                const uint32_t end = std::min<uint32_t>(upload.m_register + std::max<uint32_t>(upload.m_count, 1), kRegisters);
                for (uint32_t i = upload.m_register; i < end; ++i) {
                    pUsers[i] |= upload.m_isPooled ? kPooled : kOwn;
                    if (pUsers[i] == (kOwn | kPooled)) {
                        g_isPoolStateShared = 0;
                    }
                }
            }
        }
    }
}

int32_t CreateFromBinary(void* pDevice, const uint8_t* pData, size_t totalBytes, HostEffectPool* pPool,
                         FXLEffect** ppEffect) {
    std::unique_ptr<HostEffect> pEffect(new HostEffect());
    pEffect->m_pPool = pPool;
    pEffect->m_pEffectPool = pPool;     // FXLEffect_BeginPass reads it: the pool keeps its state from shader to shader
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
    FindSharedRegisters(*pEffect);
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
    static uint32_t s_poolCount = 0;    // @ 0x825E7848
    if (++s_poolCount > 1) {
        g_isPoolStateShared = 0;
    }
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
    // The active pass is the first member of a HostPass.
    if (const auto* const pPass = reinterpret_cast<const HostPass*>(pEffect->m_pPass)) {
        for (const Upload& upload : pPass->m_uploads) {
            const uint8_t* const pDirtyBits = upload.m_isPooled ? pEffect->m_pPoolDirtyBits : pEffect->m_dirtyBits;
            if ((pDirtyBits[upload.m_numeric >> 3] >> (7 - (upload.m_numeric & 7)) & 1) == 0) {
                continue;
            }
            const FXLParameter* const pParameters = upload.m_isPooled ? *pEffect->m_ppPoolParameters
                                                                      : pEffect->m_pParameters;
            const FXLConstant* const pConstants = (upload.m_isPooled ? *pEffect->m_ppPoolConstants
                                                                     : pEffect->m_pConstants) +
                                                  pParameters[upload.m_entry].m_register;
            switch (upload.m_kind) {
            case Upload::kVector:
                if (upload.m_isPixel) {
                    D3DDevice_SetPixelShaderConstantF(pEffect->m_pDevice, upload.m_register, pConstants->f, upload.m_count);
                } else {
                    D3DDevice_SetVertexShaderConstantF(pEffect->m_pDevice, upload.m_register, pConstants->f,
                                                       upload.m_count);
                }
                break;
            case Upload::kBool: {
                uint32_t values[4];
                for (uint32_t i = 0; i < upload.m_count; ++i) {
                    values[i] = static_cast<uint32_t>(pConstants->f[i]);
                }
                if (upload.m_isPixel) {
                    D3DDevice_SetPixelShaderConstantB(pEffect->m_pDevice, upload.m_register, values, upload.m_count);
                } else {
                    D3DDevice_SetVertexShaderConstantB(pEffect->m_pDevice, upload.m_register, values, upload.m_count);
                }
                break;
            }
            case Upload::kTexture:
                D3DDevice_SetTexture(pEffect->m_pDevice, upload.m_register,
                                     static_cast<D3DResource*>(const_cast<void*>(pConstants->texture)));
                break;
            }
        }
    }
    std::memset(pEffect->m_dirtyBits, 0, sizeof(pEffect->m_dirtyBits));
    std::memset(pEffect->m_pPoolDirtyBits, 0, 0x80);
}

/** Copies the value of an annotation: a text with its end, or all its numbers. @ 0x82446330, the copy @ 0x82445EF0 */
void FXLEffect_GetScalar(const FXLEffect* pEffect, FXLHANDLE handle, void* pOut) {
    const FXLParameter& annotation = pEffect->m_pAnnotations[handle >> 18];
    if (annotation.IsContainer()) {
        HOST_NOT_IMPLEMENTED("annotations with more than one element");    // no effect of the game has them
        return;
    }
    const char* const pValue = pEffect->GetAnnotationText(handle);
    if (annotation.GetType() == FXLParameter::kText) {
        std::memcpy(pOut, pValue, std::strlen(pValue) + 1);
    } else {
        std::memcpy(pOut, pValue, annotation.GetRows() * annotation.GetColumns() * sizeof(uint32_t));
    }
}

}  // extern "C"
