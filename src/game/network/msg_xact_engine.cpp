/**
 * msg_xact_engine.cpp — XACT engine helpers: lists, variables, fades, limits
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See msg_xact.hpp for what this code is and where the names come from.
 */

#include "game/network/msg_xact_cue.hpp"

#include <chrono>
#include <cmath>
#include <cstring>

#include "game/network/msg_xact_bank.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableFade     = 0x82004A94;
constexpr uint32_t kVtableVariable = 0x82003E54;

// GlobalSettings slots
constexpr uint32_t kSlotGetVariableData   = 0x08;
constexpr uint32_t kSlotGetParentCategory = 0x18;
constexpr uint32_t kSlotGetVariableIndex  = 0x28;
constexpr uint32_t kSlotGetHeader         = 0x2C;
constexpr uint32_t kSlotGetHashTable      = 0x3C;
constexpr uint32_t kSlotGetNameEntry      = 0x40;
constexpr uint32_t kSlotGetName           = 0x44;

Cue* CueFromLink(ListNode* link) {
    return reinterpret_cast<Cue*>(reinterpret_cast<uint8_t*>(link) - offsetof(Cue, m_link));
}

}  // namespace

// ── lists ───────────────────────────────────────────────────────────────────

void ListNode::Unlink() {
    m_pNext->m_pPrev = m_pPrev;
    m_pPrev->m_pNext = m_pNext;
    m_pNext = this;
    m_pPrev = this;
}

void ListNode::InsertBefore(ListNode* position) {
    m_pNext = position;
    m_pPrev = position->m_pPrev;
    position->m_pPrev->m_pNext = this;
    position->m_pPrev = this;
}

/** ObserverList::Construct @ 0x8244C158 | size: 0x50 */
void ObserverList::Construct() {
    m_pBlocks = &m_firstBlock;
    m_firstBlock.m_pNext = nullptr;
    m_pFree = nullptr;
    for (ObserverNode& node : m_firstBlock.m_nodes) {
        node.m_pNext = m_pFree;
        m_pFree = &node;
    }
    m_pHead = nullptr;
    m_pTail = nullptr;
    m_count = 0;
}

/**
 * ObserverList::AllocateNode @ 0x8244BDE0 | size: 0xC4
 * Takes a node from the free list, growing it by a block of 16 when needed.
 * Returns null when that allocation fails.
 */
ObserverNode* ObserverList::AllocateNode() {
    if (m_pFree == nullptr) {
        auto* block = static_cast<ObserverBlock*>(XMemAlloc(sizeof(ObserverBlock), kMemTagGeneral));
        if (block != nullptr) {
            for (ObserverNode& node : block->m_nodes) {
                node.m_pNext = m_pFree;
                m_pFree = &node;
            }
            block->m_pNext = m_pBlocks;
            m_pBlocks = block;
        }
        if (m_pFree == nullptr) {
            return nullptr;
        }
    }
    ObserverNode* node = m_pFree;
    m_pFree = node->m_pNext;
    return node;
}

/** ObserverList::PushBack @ 0x8244C1A8 | size: 0x7C */
void ObserverList::PushBack(void* object) {
    ObserverNode* node = AllocateNode();
    if (node == nullptr) {
        return;
    }
    node->m_pObject = object;
    node->m_pNext = nullptr;
    node->m_pPrev = m_pTail;
    if (m_pTail != nullptr) {
        m_pTail->m_pNext = node;
    } else {
        m_pHead = node;
    }
    m_pTail = node;
    ++m_count;
}

/** ObserverList::Remove @ 0x8244EF40 | size: 0x68 */
void ObserverList::Remove(ObserverNode* node) {
    if (node == m_pHead) {
        m_pHead = node->m_pNext;
    } else {
        node->m_pPrev->m_pNext = node->m_pNext;
    }
    if (node == m_pTail) {
        m_pTail = node->m_pPrev;
    } else {
        node->m_pNext->m_pPrev = node->m_pPrev;
    }
    node->m_pNext = m_pFree;
    m_pFree = node;
    --m_count;
}

/**
 * ObserverList::FreeBlocks @ 0x8244EA00 | size: 0x54
 * Frees every block except the one inside the list.
 */
void ObserverList::FreeBlocks() {
    while (m_pBlocks != nullptr) {
        ObserverBlock* block = m_pBlocks;
        ObserverBlock* next = block->m_pNext;
        if (block != &m_firstBlock) {
            XMemFree(block, kMemTagGeneral);
        }
        m_pBlocks = next;
    }
}

// The search that starts the detach functions; inlined in the original.
ObserverNode* ObserverList::Find(const void* object) {
    for (ObserverNode* node = m_pHead; node != nullptr; node = node->m_pNext) {
        if (node->m_pObject == object) {
            return node;
        }
    }
    return nullptr;
}

// Destructor; inlined in the original.
void ObserverList::Destroy() {
    while (m_pHead != nullptr) {
        ObserverNode* node = m_pHead;
        m_pHead = node->m_pNext;
        node->m_pNext = m_pFree;
        m_pFree = node;
    }
    m_count = 0;
    m_pTail = nullptr;
    FreeBlocks();
}

// ── time, names, random numbers ─────────────────────────────────────────────

/**
 * GetTickCountMs @ 0x82566F98 | size: 0x10
 * The original reads the millisecond counter of the kernel's
 * KeTimeStampBundle; the host clock stands in for it.
 */
uint32_t GetTickCountMs() {
    using namespace std::chrono;
    return static_cast<uint32_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

/**
 * HashName @ 0x82448290 | size: 0x78
 * The original has another parameter in front of these two that it does not read.
 */
uint16_t HashName(const char* name, uint16_t tableSize) {
    uint16_t hash = 0;
    for (; *name != '\0'; ++name) {
        const auto character = static_cast<uint16_t>(static_cast<int8_t>(*name));
        hash = static_cast<uint16_t>(hash * 3 + (hash >> 1) + character);
    }
    return static_cast<uint16_t>(hash % tableSize);
}

// Case-sensitive comparison, inlined in both lookups below.
bool NamesEqual(const char* left, const char* right) {
    return std::strcmp(left, right) == 0;
}

/**
 * Engine::Random @ 0x82447CE0 | size: 0x68
 * Uniform integer in [minimum, maximum] from the generator at 0x82568858.
 */
int32_t Engine::Random(int32_t minimum, int32_t maximum) {
    if (minimum == maximum) {
        return minimum;
    }
    const uint32_t value = util_8858(m_random);
    const uint32_t range = static_cast<uint32_t>(maximum - minimum + 1);
    return static_cast<int32_t>(value % range) + minimum;
}

// ── engine ──────────────────────────────────────────────────────────────────

/**
 * Engine::CheckNotCallback @ 0x824484C0 | size: 0x94
 * Several calls are forbidden from inside a notification callback. Compares the
 * calling thread with the one currently running the callback.
 */
Result Engine::CheckNotCallback() {
    // The original compares with an interlocked instruction on a stack
    // variable, which has no effect beyond the comparison.
    const auto currentThread = static_cast<int32_t>(ToGuest(_crt_tls_fiber_setup()));
    return currentThread == m_callbackThread ? kCalledFromNotification : kOk;
}

/** Engine::AddCategoryInstance @ 0x82448B78 | size: 0x18 */
void Engine::AddCategoryInstance(uint16_t category) {
    if (m_pSettings != nullptr) {
        m_pSettings->AddCategoryInstance(category);
    }
}

/** Engine::RemoveCategoryInstance @ 0x82448B90 | size: 0x18 */
void Engine::RemoveCategoryInstance(uint16_t category) {
    if (m_pSettings != nullptr) {
        m_pSettings->RemoveCategoryInstance(category);
    }
}

/**
 * Engine::GetCategoryVolume @ 0x82448AB8 | size: 0xC0
 * Volume of the category times that of all its parents. A muted category, or
 * one that is not soloed while another is, is silent. The names of the two
 * tables are inferred from this behaviour.
 */
float Engine::GetCategoryVolume(uint16_t category) {
    GlobalSettings* settings = m_pSettings;
    float volume = 1.0f;
    if (settings == nullptr) {
        return volume;
    }
    if (settings->m_pCategoryMuted[category] != 0 ||
        (settings->m_hasSoloCategory != 0 && settings->m_pCategorySoloed[category] == 0)) {
        return 0.0f;
    }
    while (category != kInvalidIndex) {
        volume = settings->m_pCategoryVolumes[category] * volume;
        category = CallSlot<uint16_t>(settings, kSlotGetParentCategory, category);
    }
    return volume;
}

/** Engine::LimitCategoryInstances @ 0x82448A48 | size: 0x18 */
LimitResult Engine::LimitCategoryInstances(Sound* sound) {
    if (m_pSettings == nullptr) {
        return kLimitPass;
    }
    return static_cast<LimitResult>(RtlEnterCriticalSection_D310_fw(m_pSettings, sound));
}

/** Engine::LimitCueInstances @ 0x82448A60 | size: 0x18 */
LimitResult Engine::LimitCueInstances(Cue* cue) {
    if (m_pSettings == nullptr) {
        return kLimitPass;
    }
    return static_cast<LimitResult>(RtlEnterCriticalSection_D6F0_fw(m_pSettings, cue));
}

/** Engine::FindVariable @ 0x82448CF8 | size: 0x18 */
uint16_t Engine::FindVariable(const char* name) {
    return m_pSettings != nullptr ? m_pSettings->FindVariable(name) : kInvalidIndex;
}

/**
 * Engine::GetVariableData @ 0x82448D10 | size: 0x80
 * Returns null without settings or when the index is out of range.
 */
VariableData* Engine::GetVariableData(uint16_t index) {
    GlobalSettings* settings = m_pSettings;
    if (settings == nullptr ||
        index >= CallSlot<GlobalSettingsHeader*>(settings, kSlotGetHeader)->m_variableCount) {
        return nullptr;
    }
    return CallSlot<VariableData*>(settings, kSlotGetVariableData, index);
}

/** Engine::GetGlobalVariable @ 0x82448C60 | size: 0x6C */
Variable* Engine::GetGlobalVariable(uint16_t index) {
    GlobalSettings* settings = m_pSettings;
    if (index >= CallSlot<GlobalSettingsHeader*>(settings, kSlotGetHeader)->m_variableCount) {
        return nullptr;
    }
    return &settings->m_pVariables[index];
}

/**
 * Engine::DestroyCues @ 0x82448BA8 | size: 0xB8
 * Deletes the cues of m_cueList80 that match every filter given. A null wave
 * bank, null sound bank or index 0xFFFF matches everything.
 */
void Engine::DestroyCues(void* waveBank, SoundBank* bank, uint16_t cueIndex) {
    ListNode* next = nullptr;
    for (ListNode* link = m_cueList80.m_pNext; link != &m_cueList80; link = next) {
        next = link->m_pNext;
        Cue* cue = CueFromLink(link);
        if (waveBank != nullptr && CallSlot<int32_t>(cue, kSlotUsesWaveBank, waveBank) == 0) {
            continue;
        }
        if (bank != nullptr && cue->m_pBank != bank) {
            continue;
        }
        if (cueIndex != kInvalidIndex && cue->m_index != cueIndex) {
            continue;
        }
        CallSlot(&cue->m_link, 0, 1u);
    }
}

/**
 * Engine::SetCueInstanceCount @ 0x82448E88 | size: 0x94
 * Publishes the number of playing instances of a cue in variable 0 of each
 * instance that has one.
 */
void Engine::SetCueInstanceCount(SoundBank* bank, uint16_t cueIndex, int32_t count) {
    for (ListNode* link = m_cues.m_pNext; link != &m_cues; link = link->m_pNext) {
        Cue* cue = CueFromLink(link);
        if (cue->m_pBank != bank || cue->m_index != cueIndex) {
            continue;
        }
        if (Variable* variable = cue->FindVariable(0)) {
            variable->Set(static_cast<float>(count), true);
        }
    }
}

/**
 * Engine::DetachWaveBank @ 0x824489F8 | size: 0x4C
 * Clears the wave bank from every sound bank that refers to it.
 */
void Engine::DetachWaveBank(void* waveBank) {
    for (ListNode* link = m_soundBanks.m_pNext; link != &m_soundBanks; link = link->m_pNext) {
        atSingleton_0128_wrh(SoundBankFromLink(link), waveBank);
    }
}

// ── global settings ─────────────────────────────────────────────────────────

/**
 * GlobalSettings::AddCategoryInstance @ 0x8244D168 | size: 0x6C
 * Counts the instance in the category and in all its parents.
 */
void GlobalSettings::AddCategoryInstance(uint16_t category) {
    while (category != kInvalidIndex) {
        ++m_pCategoryCounts[category];
        category = CallSlot<uint16_t>(this, kSlotGetParentCategory, category);
    }
}

/** GlobalSettings::RemoveCategoryInstance @ 0x8244D1D8 | size: 0x6C */
void GlobalSettings::RemoveCategoryInstance(uint16_t category) {
    while (category != kInvalidIndex) {
        --m_pCategoryCounts[category];
        category = CallSlot<uint16_t>(this, kSlotGetParentCategory, category);
    }
}

/** GlobalSettings::FindVariable @ 0x8244CBD0 | size: 0x170 */
uint16_t GlobalSettings::FindVariable(const char* name) {
    EngineLock lock(m_pEngine);
    const auto* header = CallSlot<const GlobalSettingsHeader*>(this, kSlotGetHeader);
    if ((header->m_flags & 2) == 0 || header->m_variableCount == 0) {
        return kInvalidIndex;
    }
    const auto* hashTable = CallSlot<const uint16_t*>(this, kSlotGetHashTable);
    uint16_t entryIndex = hashTable[HashName(name, header->m_nameHashSize)];
    while (entryIndex != kInvalidIndex) {
        auto* entry = CallSlot<NameEntry*>(this, kSlotGetNameEntry, entryIndex);
        if (NamesEqual(name, CallSlot<const char*>(this, kSlotGetName, entry->m_nameOffset))) {
            return CallSlot<uint16_t>(this, kSlotGetVariableIndex, entry);
        }
        entryIndex = entry->m_next;
    }
    return kInvalidIndex;
}

// ── notifications ───────────────────────────────────────────────────────────

void PostNotification(Engine* engine, Notification notification) {
    uint64_t words[4];
    std::memcpy(words, &notification, sizeof(words));
    atSingleton_9980(engine, words[0], words[1], words[2], words[3]);
}

// ── fades ───────────────────────────────────────────────────────────────────

/** Fade::ConstructBase @ 0x82453A08 | size: 0x30 */
void Fade::ConstructBase() {
    m_vtable = 0x82004A94;
    m_gain = 1.0f;
    m_position = 1.0f;
    m_duration = 0;
    m_curve = 0;
    m_direction = kIdle;
}

/** Fade::DestroyBase @ 0x82453A38 | size: 0x10 */
void Fade::DestroyBase() {
    m_vtable = kVtableFade;
}

/**
 * Fade::Start @ 0x82453A48 | size: 0x50
 * Any direction other than kOut or kIn only stops the current fade.
 */
void Fade::Start(int32_t direction, uint16_t duration, int32_t curve) {
    m_direction = direction;
    if (direction != kOut && direction != kIn) {
        return;
    }
    m_curve = curve;
    m_duration = duration;
    m_position = direction == kOut ? 1.0f : 0.0f;
    m_gain = m_position;
}

/** Fade::ApplyCurve @ 0x82453A98 | size: 0xAC */
void Fade::ApplyCurve() {
    switch (m_curve) {
        case 1:
            m_gain = static_cast<float>(std::pow(10.0, static_cast<double>(m_position))) * 0.1f;
            break;
        case 2:
            // The constant at 0x82004AA0 is pi / 2.
            m_gain = static_cast<float>(std::sin(m_position * 1.5707963267948966));
            break;
        default:
            m_gain = m_position;
            break;
    }
}

/**
 * Fade::Update @ 0x82453B48 | size: 0x134
 * Advances the fade by one 5 ms step. Returns whether a fade was running.
 */
bool Fade::Update() {
    constexpr float kStepMs = 5.0f;
    if (m_direction == kIn) {
        m_position = kStepMs / static_cast<float>(m_duration) + m_position;
        if (m_position >= 1.0f) {
            m_gain = 1.0f;
            m_direction = kIdle;
            CallSlot(this, 4);
        } else {
            ApplyCurve();
        }
        return true;
    }
    if (m_direction == kOut) {
        m_position = m_position - kStepMs / static_cast<float>(m_duration);
        if (m_position <= 0.0f) {
            m_gain = 0.0f;
            m_direction = kIdle;
            CallSlot(this, 0);
        } else {
            ApplyCurve();
        }
        return true;
    }
    return false;
}

// ── variables ───────────────────────────────────────────────────────────────

/** Variable::Construct @ 0x8244B230 | size: 0x78 */
Variable* Variable::Construct() {
    m_value = 0.0f;
    m_link.m_pNext = &m_link;
    m_link.m_pPrev = &m_link;
    m_link.m_vtable = kVtableVariable;
    m_pEngine = nullptr;
    m_pData = nullptr;
    m_observers.Construct();
    m_unkF0 = 0;
    m_pCue = nullptr;
    m_index = kInvalidIndex;
    return this;
}

/** Variable::Init @ 0x8244B008 | size: 0x28 */
void Variable::Init(Engine* engine, Cue* cue, uint16_t index, VariableData* data,
                    uint32_t unkF0) {
    m_pEngine = engine;
    m_pData = data;
    m_unkF0 = unkF0;
    m_index = index;
    m_pCue = cue;
    m_value = data->m_initial;
}

/**
 * Variable::Set @ 0x8244B158 | size: 0xD8
 * Clamps the value to the variable's range and tells the observers. Read-only
 * variables only change when `force` is set.
 */
void Variable::Set(float value, bool force) {
    if (!force && (m_pData->m_flags & kVariableReadOnly) != 0) {
        return;
    }
    if (value < m_pData->m_min) {
        m_value = m_pData->m_min;
    } else if (value > m_pData->m_max) {
        m_value = m_pData->m_max;
    } else {
        m_value = value;
    }
    ObserverNode* node = m_observers.m_pHead;
    while (node != nullptr) {
        void* observer = node->m_pObject;
        node = node->m_pNext;
        CallSlot(observer, 0, m_value);
    }
    NotifyChanged();
}

/** Variable::NotifyChanged @ 0x8244B030 | size: 0x124 */
void Variable::NotifyChanged() {
    Notification notification = {};
    if ((m_pData->m_flags & kVariablePerCue) == 0) {
        notification.m_type = kNotifyGlobalVariableChanged;
        notification.m_cue.m_cueIndex = kInvalidIndex;
    } else {
        notification.m_type = kNotifyLocalVariableChanged;
        notification.m_cue.m_cueIndex = m_pCue->m_index;
        notification.m_cue.m_pBank = m_pCue->m_pBank.m_address;
        notification.m_cue.m_pCue = m_pCue.m_address;
        notification.m_cue.m_isLocal = 1;
    }
    notification.m_cue.m_variableIndex = m_index;
    notification.m_cue.m_value = m_value;
    PostNotification(m_pEngine, notification);
}

}  // namespace xact
