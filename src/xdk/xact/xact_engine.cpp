/**
 * xact_engine.cpp — XACT: the engine as the game sees it, and the function that the renderer calls all the time
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from.
 */
#include "xdk/xact/xact_memory_wave_bank.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableListNode        = 0x82003DC8;
constexpr uint32_t kVtableRefCountBase    = 0x82003DB0;
constexpr uint32_t kVtableCriticalSection = 0x82003DC4;

constexpr uint32_t kMemTagListNode          = 0x20848009;
constexpr uint32_t kMemTagSoundBank         = 0x20848019;
constexpr uint32_t kMemTagInMemoryWaveBank  = 0x2084801C;
constexpr uint32_t kMemTagStreamingWaveBank = 0x2084801D;
constexpr uint32_t kMemTagGlobalSettings    = 0x20848020;

constexpr uint32_t kSlotDelete              = 0x00;
constexpr uint32_t kSlotSettingsGetCategory = 0x04;
constexpr uint32_t kSlotSettingsGetHeader   = 0x2C;
constexpr uint32_t kSlotCuePause            = 0x2C;
constexpr uint32_t kSlotCueUpdate           = 0x44;
constexpr uint32_t kSlotBankUpdate          = 0x34;

constexpr Result kInvalidCategory = static_cast<Result>(0x8AC7000B);

constexpr int32_t kUpdateLeadMs = 5;  // the events of the next milliseconds happen now

Cue* CueFromLink(ListNode* link) {
    return reinterpret_cast<Cue*>(reinterpret_cast<uint8_t*>(link) - offsetof(Cue, m_link));
}

bool IsPublic(GlobalSettings* settings, uint16_t category) {
    return (CallSlot<const CategoryData*>(settings, kSlotSettingsGetCategory, category)->m_flags & kCategoryPublic) != 0;
}

bool IsWithin(GlobalSettings* settings, const Sound* sound, uint16_t category) {
    return settings->IsCategoryWithin(sound->m_pData->m_category, category);
}

void SetFlag(int32_t& flag) {
    __sync_lock_test_and_set(&flag, 1);
}

}  // namespace

// ── start ───────────────────────────────────────────────────────────────────

/** Engine::Initialize @ 0x82448558 | size: 0x1D0 */
Result Engine::Initialize(const RuntimeParameters* parameters) {
    m_updateInterval = static_cast<int32_t>(parameters->m_lookAheadTime);
    if (parameters->m_pReadFile != 0) {
        m_pReadFile = parameters->m_pReadFile;
    }
    if (parameters->m_pGetOverlappedResult != 0) {
        m_pGetOverlappedResult = parameters->m_pGetOverlappedResult;
    }
    m_isInitialized = 1;

    void* settingsData = FromGuest<void>(parameters->m_pSettings);
    GlobalSettings* settings = nullptr;
    Result result = kOk;
    if (parameters->m_pSettings != 0) {
        settings = static_cast<GlobalSettings*>(XMemAlloc(sizeof(GlobalSettings), kMemTagGlobalSettings));
        if (settings != nullptr) {
            settings = settings->Construct(this);
            result = settings->Load(settingsData, parameters->m_settingsSize, (parameters->m_flags & kOwnsMemory) != 0 ? 1 : 0,
                                    parameters->m_memoryAttributes);
        } else {
            result = kOutOfMemory;
        }
    }
    if (result >= 0) {
        m_isShutDown = 0;
        int32_t hasReverb = 0;
        if (settings != nullptr &&
            CallSlot<const GlobalSettingsHeader*>(settings, kSlotSettingsGetHeader)->m_dspParameterCount != 0) {
            hasReverb = 1;
        }
        result = CreateRenderer(0, this, hasReverb, &m_pRenderer);
    }
    if (result >= 0 && settings != nullptr) {
        result = settings->CreateReverb();
    }
    if (result >= 0) {
        m_pSettings = settings;
        if (settings != nullptr) {
            result = settings->AttachEffectRpcs(settingsData);
        }
    }
    if (result >= 0) {
        m_pNotificationCallback = parameters->m_pNotificationCallback;
        m_random = GetTickCount();
        return result;
    }

    if (m_pRenderer != nullptr) {
        CallSlot(m_pRenderer, kRendererDestroy);
    }
    if (settings != nullptr) {
        CallSlot(settings, kSlotDelete, 1u);
    }
    m_isInitialized = 0;
    return result;
}

// ── banks ───────────────────────────────────────────────────────────────────

/** Engine::CreateSoundBank @ 0x82449158 | size: 0x128 */
Result Engine::CreateSoundBank(void* data, uint32_t size, uint32_t flags, uint32_t memoryAttributes,
                               GuestPtr<SoundBank>* result) {
    EngineLock lock(this);
    Result status = CheckNotCallback();
    if (status < 0) {
        return status;
    }
    auto* bank = static_cast<MemorySoundBank*>(XMemAlloc(sizeof(MemorySoundBank), kMemTagSoundBank));
    if (bank == nullptr) {
        return kOutOfMemory;
    }
    bank = bank->Construct(this);
    status = bank->Load(data, size, (flags & kOwnsMemory) != 0 ? 1 : 0, memoryAttributes);
    if (status < 0) {
        CallSlot(&bank->m_link, kSlotDelete, 1u);
        return status;
    }
    bank->m_link.InsertBefore(&m_soundBanks);
    *result = bank;
    return status;
}

/** Engine::CreateInMemoryWaveBank @ 0x82449280 | size: 0x128 */
Result Engine::CreateInMemoryWaveBank(void* data, uint32_t size, uint32_t flags, uint32_t memoryAttributes,
                                      GuestPtr<WaveBank>* result) {
    EngineLock lock(this);
    Result status = CheckNotCallback();
    if (status < 0) {
        return status;
    }
    auto* memory = static_cast<InMemoryWaveBank*>(XMemAlloc(sizeof(InMemoryWaveBank), kMemTagInMemoryWaveBank));
    if (memory == nullptr) {
        return kOutOfMemory;
    }
    memory = memory->Construct(this);
    status = memory->Load(data, size, (flags & kOwnsMemory) != 0 ? 1 : 0, memoryAttributes);
    WaveBank* bank = memory->Bank();
    if (status < 0) {
        CallSlot(&bank->m_link, kSlotDelete, 1u);
        return status;
    }
    bank->m_link.InsertBefore(&m_waveBanks);
    *result = bank;
    return status;
}

/** Engine::CreateStreamingWaveBank @ 0x824493A8 | size: 0xF8 */
Result Engine::CreateStreamingWaveBank(const StreamingParameters* parameters, GuestPtr<WaveBank>* result) {
    EngineLock lock(this);
    Result status = CheckNotCallback();
    if (status < 0) {
        return status;
    }
    auto* bank = static_cast<FileWaveBank*>(XMemAlloc(sizeof(FileWaveBank), kMemTagStreamingWaveBank));
    if (bank == nullptr) {
        return kOutOfMemory;
    }
    bank = bank->Construct(this);
    status = bank->Open(parameters);
    if (status < 0) {
        CallSlot(&bank->m_link, kSlotDelete, 1u);
        return status;
    }
    bank->m_link.InsertBefore(&m_waveBanks);
    *result = bank;
    return status;
}

// ── categories ──────────────────────────────────────────────────────────────

/** Engine::GetCategory @ 0x82448728 | size: 0x88 — kInvalidIndex for one that is not public. */
uint16_t Engine::GetCategory(const char* name) {
    GlobalSettings* settings = m_pSettings;
    if (settings == nullptr) {
        return kInvalidIndex;
    }
    const uint16_t category = settings->FindCategory(name);
    return category == kInvalidIndex || IsPublic(settings, category) ? category : kInvalidIndex;
}

/** Engine::SetCategoryVolume @ 0x824487B0 | size: 0xC8 */
Result Engine::SetCategoryVolume(uint16_t category, float volume) {
    EngineLock lock(this);
    GlobalSettings* settings = m_pSettings;
    if (settings == nullptr) {
        return kOk;
    }
    if (!IsPublic(settings, category)) {
        return kInvalidCategory;
    }
    settings->SetCategoryVolume(category, volume);
    for (ListNode* link = m_cues.m_pNext; link != &m_cues; link = link->m_pNext) {
        CueFromLink(link)->UpdateVolume();
    }
    return kOk;
}

/** Engine::PauseCategory @ 0x824496A8 | size: 0xF0 */
Result Engine::PauseCategory(uint16_t category, int32_t isPaused) {
    EngineLock lock(this);
    GlobalSettings* settings = m_pSettings;
    if (settings == nullptr) {
        return kOk;
    }
    if (!IsPublic(settings, category)) {
        return kInvalidCategory;
    }
    ListNode* next = nullptr;
    for (ListNode* link = m_cues.m_pNext; link != &m_cues; link = next) {
        next = link->m_pNext;
        Cue* cue = CueFromLink(link);
        if (cue->m_pSound != nullptr && IsWithin(settings, cue->m_pSound, category)) {
            CallSlot(cue, kSlotCuePause, isPaused);
        }
    }
    return kOk;
}

/** Engine::StopCategory @ 0x8244A020 | size: 0x138 */
Result Engine::StopCategory(uint16_t category, uint32_t flags) {
    EngineLock lock(this);
    Result result = CheckNotCallback();
    if (result < 0) {
        return result;
    }
    GlobalSettings* settings = m_pSettings;
    if (settings == nullptr) {
        return result;
    }
    if (!IsPublic(settings, category)) {
        return kInvalidCategory;
    }
    DeleteQueuedCues(settings, category);
    const uint32_t stopFlags = (flags & 2) != 0 ? kStopImmediate : 0;
    ListNode* next = nullptr;
    for (ListNode* link = m_cues.m_pNext; link != &m_cues && result >= 0; link = next) {
        next = link->m_pNext;
        Cue* cue = CueFromLink(link);
        if (cue->m_pSound != nullptr && IsWithin(settings, cue->m_pSound, category)) {
            result = CallSlot<Result>(cue, kSlotStop, stopFlags);
        }
    }
    return result;
}

/** Engine::DeleteQueuedCues @ 0x82449C20 | size: 0x78 */
void Engine::DeleteQueuedCues(GlobalSettings* settings, uint16_t category) {
    ListNode* next = nullptr;
    for (ListNode* link = m_queuedCues.m_pNext; link != &m_queuedCues; link = next) {
        next = link->m_pNext;
        Cue* cue = CueFromLink(link);
        if (IsWithin(settings, cue->m_pSound, category)) {
            CallSlot(&cue->m_link, kSlotDelete, 1u);
        }
    }
}

// ── variables ───────────────────────────────────────────────────────────────

/** Engine::GetVariableIndex @ 0x82449798 | size: 0x98 — kInvalidIndex for one that is not public or belongs to a cue. */
uint16_t Engine::GetVariableIndex(const char* name) {
    EngineLock lock(this);
    if (m_pSettings == nullptr) {
        return kInvalidIndex;
    }
    const uint16_t index = m_pSettings->FindVariable(name);
    if (index == kInvalidIndex) {
        return index;
    }
    const Variable* variable = GetGlobalVariable(index);
    if (variable == nullptr || (variable->m_pData->m_flags & kVariablePublic) == 0 ||
        (variable->m_pData->m_flags & kVariablePerCue) != 0) {
        return kInvalidIndex;
    }
    return index;
}

/** Engine::SetVariable @ 0x82449830 | size: 0xB8 */
Result Engine::SetVariable(uint16_t index, float value) {
    EngineLock lock(this);
    const Result result = CheckNotCallback();
    if (result < 0) {
        return result;
    }
    Variable* variable = GetGlobalVariable(index);
    if (variable == nullptr || (variable->m_pData->m_flags & kVariablePublic) == 0 ||
        (variable->m_pData->m_flags & kVariableReadOnly) != 0 || (variable->m_pData->m_flags & kVariablePerCue) != 0) {
        return kInvalidVariable;
    }
    if (value != variable->m_value) {
        variable->Set(value, false);
    }
    return result;
}

/** Engine::GetVariable @ 0x824498E8 | size: 0x98 */
Result Engine::GetVariable(uint16_t index, float* value) {
    EngineLock lock(this);
    CheckNotCallback();
    const Variable* variable = GetGlobalVariable(index);
    if (variable == nullptr || (variable->m_pData->m_flags & kVariablePublic) == 0 ||
        (variable->m_pData->m_flags & kVariablePerCue) != 0) {
        return kInvalidVariable;
    }
    *value = variable->m_value;
    return kOk;
}

// ── called by the renderer ──────────────────────────────────────────────────

/** Engine::UpdatePlayback @ 0x82448878 | size: 0xD8 — starts and ends what is due; comes from the thread of the audio. */
void Engine::UpdatePlayback() {
    if (m_isShutDown != 0) {
        return;
    }
    EngineLock lock(this);
    if (m_isShutDown != 0) {
        return;
    }
    m_time = static_cast<int32_t>(GetTickCount()) + kUpdateLeadMs;
    ListNode* next = nullptr;
    for (ListNode* link = m_cues.m_pNext; link != &m_cues; link = next) {
        next = link->m_pNext;
        CallSlot(CueFromLink(link), kSlotCueUpdate);
    }
    for (ListNode* link = m_waveBanks.m_pNext; link != &m_waveBanks; link = next) {
        next = link->m_pNext;
        CallSlot(reinterpret_cast<uint8_t*>(link) - offsetof(WaveBank, m_link), kSlotBankUpdate);
    }
}

// ── when a voice reports something ──────────────────────────────────────────

// These come from an interrupt; WaveInstanceBase::CheckEnd and the update of the wave look at the flags.

/** WaveInstanceBase::OnStreamEnded @ 0x8244A3A0 | size: 0x28 */
void WaveInstanceBase::OnStreamEnded() {
    SetFlag(m_hasEnded);
}

/** WaveInstanceBase::OnLooped @ 0x8244A3C8 | size: 0x28 */
void WaveInstanceBase::OnLooped() {
    SetFlag(m_hasLooped);
}

/** OnPacketPlayed @ 0x82448A78 | size: 0x40 */
void OnPacketPlayed(const PacketReport* report) {
    if (report == nullptr || report->m_pContext == nullptr) {
        return;
    }
    const PacketContext* context = report->m_pContext;
    if (context->m_pState != nullptr) {
        *context->m_pState = 0;
    }
    if (context->m_isLast != 0) {
        context->m_pWaveInstance->OnStreamEnded();
    }
}

/** OnPacketLooped @ 0x824484A0 | size: 0x20 */
void OnPacketLooped(const PacketReport* report) {
    if (report != nullptr && report->m_pContext != nullptr) {
        report->m_pContext->m_pWaveInstance->OnLooped();
    }
}

// ── small base classes ──────────────────────────────────────────────────────

/** DeleteRefCount @ 0x82448F20 | size: 0x48 */
RefCount* DeleteRefCount(RefCount* object, uint32_t flags) {
    object->m_vtable = kVtableRefCountBase;
    if ((flags & 1) != 0) {
        rage_free(object);
    }
    return object;
}

/** DeleteCriticalSection @ 0x82448F68 | size: 0x48 */
uint32_t* DeleteCriticalSection(uint32_t* section, uint32_t flags) {
    *section = kVtableCriticalSection;
    if ((flags & 1) != 0) {
        rage_free(section);
    }
    return section;
}

/** DeleteListNode @ 0x82448FB0 | size: 0x50 */
ListNode* DeleteListNode(ListNode* node, uint32_t flags) {
    node->m_vtable = kVtableListNode;
    if ((flags & 1) != 0) {
        XMemFree(node, kMemTagListNode);
    }
    return node;
}

}  // namespace xact
