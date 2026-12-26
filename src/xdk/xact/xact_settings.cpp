/**
 * xact_settings.cpp — XACT: the global settings, from the file to the categories, the variables and the curves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from. The functions that only read the file are in
 * msg_xact_settings.cpp.
 */
#include <cstring>

#include "xdk/xact/xact_voice.hpp"
#include "xdk/xact/xact_volumes.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableGlobalSettingsBase = 0x820042C8;
constexpr uint32_t kVtableGlobalSettings     = 0x82003E58;

constexpr uint32_t kMemTagVariables          = 0x20840051;  // an array of variables
constexpr uint32_t kMemTagRpcInstances       = 0x20840053;  // an array of curves
constexpr uint32_t kMemTagGlobalSettings     = 0x20848020;
constexpr uint32_t kMemTagGlobalSettingsBase = 0x2084806A;

constexpr uint32_t kSlotDelete               = 0x00;
constexpr uint32_t kSlotGetVariableData      = 0x08;
constexpr uint32_t kSlotGetCategoryFileVolume = 0x1C;
constexpr uint32_t kSlotGetCategoryIndex     = 0x24;
constexpr uint32_t kSlotGetHeader            = 0x2C;
constexpr uint32_t kSlotGetCategoryHashTable = 0x30;
constexpr uint32_t kSlotGetCategoryNameEntry = 0x34;
constexpr uint32_t kSlotGetCategoryName      = 0x38;

constexpr uint32_t kDeleteArray = 3;  // the flags of a deleting destructor for an array and its memory

constexpr uint8_t kHasCategoryNames = 0x01;  // in GlobalSettingsHeader::m_flags

const GlobalSettingsHeader* Header(GlobalSettings* settings) {
    return CallSlot<const GlobalSettingsHeader*>(settings, kSlotGetHeader);
}

// An array whose element count is stored before it.
template <typename T>
T* CreateArray(uint16_t count, uint32_t attributes) {
    auto* memory = static_cast<uint32_t*>(XMemAlloc(count * sizeof(T) + sizeof(uint32_t), attributes));
    if (memory == nullptr) {
        return nullptr;
    }
    *memory = count;
    auto* elements = reinterpret_cast<T*>(memory + 1);
    for (int32_t i = 0; i < count; ++i) {
        elements[i].Construct();
    }
    return elements;
}

// `destructible` is the part of the first element that has the deleting destructor.
void DeleteArray(void* elements, void* destructible) {
    auto* count = static_cast<uint32_t*>(elements) - 1;
    if (*count != 0) {
        CallSlot(destructible, kSlotDelete, kDeleteArray);
    } else {
        rage_free(count);
    }
}

RpcData* Next(RpcData* data) {
    return reinterpret_cast<RpcData*>(const_cast<RpcPoint*>(data->Points()) + data->m_pointCount);
}

void FreeIfAny(void* memory) {
    if (memory != nullptr) {
        XMemFree(memory, kMemTagGeneral);
    }
}

}  // namespace

// ── life ────────────────────────────────────────────────────────────────────

/** GlobalSettings::ConstructBase @ 0x8244C6D8 | size: 0x40 */
GlobalSettings* GlobalSettings::ConstructBase(Engine* engine) {
    m_pEngine = engine;
    m_vtable = kVtableGlobalSettingsBase;
    m_pEffect = nullptr;
    m_effectRpcCount = 0;
    m_pCategoryCounts = nullptr;
    m_pCategorySoloed = nullptr;
    m_pCategoryMuted = nullptr;
    m_hasSoloCategory = 0;
    m_pCategoryVolumes = nullptr;
    m_pVariables = nullptr;
    m_pEffectRpcs = nullptr;
    return this;
}

/** GlobalSettings::Construct @ 0x8244B330 | size: 0x50 */
GlobalSettings* GlobalSettings::Construct(Engine* engine) {
    ConstructBase(engine);
    m_vtable = kVtableGlobalSettings;
    m_pHeader = nullptr;
    m_memoryAttributes = 0;
    m_size = 0;
    m_ownsMemory = 0;
    return this;
}

/** GlobalSettings::DestroyBase @ 0x8244C980 | size: 0x100 */
void GlobalSettings::DestroyBase() {
    m_vtable = kVtableGlobalSettingsBase;
    if (m_pEffect != nullptr) {
        CallSlot(m_pEngine->m_pRenderer, kRendererDeleteReverb, m_pEffect.Get());
        m_pEffect = nullptr;
    }
    FreeIfAny(m_pCategoryCounts);
    FreeIfAny(m_pCategoryVolumes);
    FreeIfAny(m_pCategoryMuted);
    FreeIfAny(m_pCategorySoloed);
    if (m_pVariables != nullptr) {
        DeleteArray(m_pVariables, m_pVariables);
    }
}

/** GlobalSettings::DeleteBase @ 0x8244D2B8 | size: 0x58 */
GlobalSettings* GlobalSettings::DeleteBase(uint32_t flags) {
    DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagGlobalSettingsBase);
    }
    return this;
}

/** GlobalSettings::Destroy @ 0x8244B7E0 | size: 0x90 */
void GlobalSettings::Destroy() {
    m_vtable = kVtableGlobalSettings;
    if (m_pEffectRpcs != nullptr) {
        DeleteArray(m_pEffectRpcs, &m_pEffectRpcs->m_link);
    }
    if (m_ownsMemory != 0) {
        XMemFree(m_pHeader, m_memoryAttributes);
    }
    DestroyBase();
}

/** GlobalSettings::Delete @ 0x8244BCF8 | size: 0x58 */
GlobalSettings* GlobalSettings::Delete(uint32_t flags) {
    Destroy();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagGlobalSettings);
    }
    return this;
}

// ── from the file ───────────────────────────────────────────────────────────

/** GlobalSettings::Load @ 0x8244B870 | size: 0xE0 — also counts the curves that belong to the reverb. */
Result GlobalSettings::Load(void* data, uint32_t size, int32_t ownsMemory, uint32_t memoryAttributes) {
    m_ownsMemory = ownsMemory;
    m_memoryAttributes = memoryAttributes;
    m_size = size;
    m_pHeader = static_cast<GlobalSettingsHeader*>(data);
    if (Header(this)->m_rpcCount != 0) {
        Header(this);
        auto* rpc = reinterpret_cast<RpcData*>(static_cast<uint8_t*>(data) + Header(this)->m_rpcsOffset);
        m_effectRpcCount = 0;
        for (uint16_t i = 0; i < Header(this)->m_rpcCount; ++i) {
            if (rpc->m_parameter >= kRpcFirstReverbParameter) {
                m_effectRpcCount++;
            }
            rpc = Next(rpc);
        }
    }
    return CreateCategoriesAndVariables();
}

/** GlobalSettings::CreateCategoriesAndVariables @ 0x8244CD40 | size: 0x378 */
Result GlobalSettings::CreateCategoriesAndVariables() {
    const uint16_t variableCount = Header(this)->m_variableCount;
    Variable* variables = nullptr;
    float* volumes = nullptr;
    int32_t* muted = nullptr;
    int32_t* soloed = nullptr;
    auto* counts = static_cast<int32_t*>(XMemAlloc(Header(this)->m_categoryCount * sizeof(int32_t), kMemTagGeneral));
    if (counts == nullptr) {
        return kOutOfMemory;
    }
    volumes = static_cast<float*>(XMemAlloc(Header(this)->m_categoryCount * sizeof(float), kMemTagGeneral));
    if (volumes != nullptr) {
        muted = static_cast<int32_t*>(XMemAlloc(Header(this)->m_categoryCount * sizeof(int32_t), kMemTagGeneral));
    }
    if (muted != nullptr) {
        soloed = static_cast<int32_t*>(XMemAlloc(Header(this)->m_categoryCount * sizeof(int32_t), kMemTagGeneral));
    }
    if (soloed != nullptr && variableCount != 0) {
        variables = CreateArray<Variable>(variableCount, kMemTagVariables);
    }
    if (soloed == nullptr || (variableCount != 0 && variables == nullptr)) {
        XMemFree(counts, kMemTagGeneral);
        FreeIfAny(volumes);
        FreeIfAny(muted);
        FreeIfAny(soloed);
        return kOutOfMemory;
    }

    std::memset(counts, 0, Header(this)->m_categoryCount * sizeof(int32_t));
    m_pCategoryCounts = counts;
    std::memset(muted, 0, Header(this)->m_categoryCount * sizeof(int32_t));
    m_pCategoryMuted = muted;
    std::memset(soloed, 0, Header(this)->m_categoryCount * sizeof(int32_t));
    m_pCategorySoloed = soloed;
    for (uint16_t i = 0; i < Header(this)->m_categoryCount; ++i) {
        volumes[i] = kTrackVolumes[CallSlot<uint8_t>(this, kSlotGetCategoryFileVolume, i)];
    }
    m_pCategoryVolumes = volumes;
    for (uint16_t i = 0; i < variableCount; ++i) {
        variables[i].Init(m_pEngine, nullptr, i, CallSlot<VariableData*>(this, kSlotGetVariableData, i), 0);
    }
    m_pVariables = variables;
    return kOk;
}

/** GlobalSettings::AttachEffectRpcs @ 0x8244BAA0 | size: 0x1A0 */
Result GlobalSettings::AttachEffectRpcs(void* data) {
    if (m_effectRpcCount == 0) {
        return kOk;
    }
    m_pEffectRpcs = CreateArray<RpcInstance>(m_effectRpcCount, kMemTagRpcInstances);
    if (m_pEffectRpcs == nullptr) {
        return kOutOfMemory;
    }
    Header(this);
    auto* rpc = reinterpret_cast<RpcData*>(static_cast<uint8_t*>(data) + Header(this)->m_rpcsOffset);
    Result result = kOk;
    uint8_t attached = 0;
    for (uint16_t i = 0; i < Header(this)->m_rpcCount && result >= 0; ++i) {
        if (rpc->m_parameter >= kRpcFirstReverbParameter) {
            result = m_pEffectRpcs[attached].AttachToEffect(m_pEngine, rpc);
            if (result >= 0) {
                m_pEffectRpcs[attached].Evaluate();
            }
            ++attached;
        }
        rpc = Next(rpc);
    }
    return result;
}

// ── categories ──────────────────────────────────────────────────────────────

/** GlobalSettings::FindCategory @ 0x8244CA80 | size: 0x150 */
uint16_t GlobalSettings::FindCategory(const char* name) {
    EngineLock lock(m_pEngine);
    if ((Header(this)->m_flags & kHasCategoryNames) == 0) {
        return kInvalidIndex;
    }
    const auto* hashTable = CallSlot<const BigEndian<uint16_t>*>(this, kSlotGetCategoryHashTable);
    uint16_t index = hashTable[m_pEngine->HashName(name, Header(this)->m_categoryHashSize)];
    while (index != kInvalidIndex) {
        const auto* entry = CallSlot<const NameEntry*>(this, kSlotGetCategoryNameEntry, index);
        const auto* entryName =
            CallSlot<const char*>(this, kSlotGetCategoryName, static_cast<uint32_t>(entry->m_nameOffset));
        if (NamesEqual(name, entryName)) {
            return CallSlot<uint16_t>(this, kSlotGetCategoryIndex, entry);
        }
        index = entry->m_next;
    }
    return kInvalidIndex;
}

/** GlobalSettings::SetCategoryVolume @ 0x8244D248 | size: 0x70 — the volume is a factor to that of the file. */
void GlobalSettings::SetCategoryVolume(uint16_t category, float volume) {
    m_pCategoryVolumes[category] =
        kTrackVolumes[CallSlot<uint8_t>(this, kSlotGetCategoryFileVolume, category)] * volume;
}

}  // namespace xact
