/**
 * msg_xact_engine_api.cpp — XACT: life of the engine, its update and its notifications
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See msg_xact.hpp for what this code is and where the names come from.
 */

#include "game/network/msg_xact_bank.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableEngine          = 0x82003DE0;
constexpr uint32_t kVtableRefCount        = 0x82003DCC;
constexpr uint32_t kVtableRefCountBase    = 0x82003DB0;
constexpr uint32_t kVtableListNode        = 0x82003DC8;
constexpr uint32_t kVtableCriticalSection = 0x82003DC4;

constexpr uint32_t kDefaultGetOverlappedResult = 0x825678A0;
constexpr uint32_t kDefaultReadFile            = 0x82567738;

constexpr uint32_t kSlotEngineUnregisterNotification = 0x24;
constexpr uint32_t kSlotEngineGetGlobalVariable      = 0x40;
constexpr uint32_t kSlotSoundBankDestroy             = 0x10;
constexpr uint32_t kSlotWaveBankDestroy              = 0x00;
constexpr uint32_t kSlotWaveBankUpdate               = 0x30;
constexpr uint32_t kSlotCueUpdate                    = 0x48;

constexpr int32_t kNoThread = -1;

Cue* CueFromLink(ListNode* link) {
    return reinterpret_cast<Cue*>(reinterpret_cast<uint8_t*>(link) - offsetof(Cue, m_link));
}

WaveBank* WaveBankFromLink(ListNode* link) {
    return reinterpret_cast<WaveBank*>(reinterpret_cast<uint8_t*>(link) - offsetof(WaveBank, m_link));
}

void InitListNode(ListNode& node) {
    node.m_vtable = kVtableListNode;
    node.m_pNext = &node;
    node.m_pPrev = &node;
}

void DeleteAllNodes(ListNode& list) {
    ListNode* next = nullptr;
    for (ListNode* node = list.m_pNext; node != &list; node = next) {
        next = node->m_pNext;
        node->Unlink();
        CallSlot(node, 0, 1u);
    }
}

}  // namespace

/** RefCount::Release @ 0x8246BC00 | size: 0x54 */
int32_t RefCount::Release() {
    const int32_t count = --m_count;
    if (count == 0) {
        CallSlot(this, kSlotRefCountOnZero);
    }
    return count;
}

// ── life ────────────────────────────────────────────────────────────────────

/** Engine::Construct @ 0x82449000 | size: 0x140 */
Engine* Engine::Construct() {
    m_refCountVtable = kVtableRefCountBase;
    m_refCount = 1;
    m_vtable = kVtableEngine;
    m_pRenderer = nullptr;
    m_refCountVtable = kVtableRefCount;
    m_pNotificationCallback = 0;
    m_callbackThread = kNoThread;
    m_time = 0;
    InitListNode(m_cues);
    m_updateInterval = 0;
    InitListNode(m_soundBanks);
    InitListNode(m_waveBanks);
    m_isInitialized = 0;
    m_reservedAfterInitialized = 0;
    InitListNode(m_releasedWaves);
    InitListNode(m_reservedList);
    InitListNode(m_notifications);
    InitListNode(m_endedNotifications);
    m_pSettings = nullptr;
    InitListNode(m_queuedCues);
    m_lockVtable = kVtableCriticalSection;
    RtlInitializeCriticalSection(m_lock);
    m_isShutDown = 0;
    m_random = 42;
    m_randomRange = 0x7FFFFFFF;
    m_pReadFile = kDefaultReadFile;
    m_pGetOverlappedResult = kDefaultGetOverlappedResult;
    return this;
}

/** Engine::Destroy @ 0x8244A2A0 | size: 0x90 (was ph_A2A0) */
void Engine::Destroy() {
    m_vtable = kVtableEngine;
    m_refCountVtable = kVtableRefCount;
    if (m_isInitialized != 0) {
        ShutDown();
    }
    m_lockVtable = kVtableCriticalSection;
    m_queuedCues.m_vtable = kVtableListNode;
    m_endedNotifications.m_vtable = kVtableListNode;
    m_notifications.m_vtable = kVtableListNode;
    m_reservedList.m_vtable = kVtableListNode;
    m_releasedWaves.m_vtable = kVtableListNode;
    m_waveBanks.m_vtable = kVtableListNode;
    m_soundBanks.m_vtable = kVtableListNode;
    m_cues.m_vtable = kVtableListNode;
    m_refCountVtable = kVtableRefCountBase;
}

/** DeleteEngine @ 0x8244A330 | size: 0x50 (was ph_A330) */
Engine* DeleteEngine(Engine* engine, uint32_t flags) {
    engine->Destroy();
    if ((flags & 1) != 0) {
        rage_free(engine);
    }
    return engine;
}

/** Engine::AddRef @ 0x82448DB8 | size: 0x58 */
int32_t Engine::AddRef() {
    EngineLock lock(this);
    return ++m_refCount;
}

/** Engine::Release @ 0x82448E10 | size: 0x78 */
int32_t Engine::Release() {
    EngineLock lock(this);
    const int32_t count = --m_refCount;
    if (count == 0) {
        CallSlot(&m_refCountVtable, kSlotRefCountOnZero);
    }
    return count;
}

// ── entries of the second vtable (+0x04) ──

static Engine* EngineFromRefCount(void* refCount) {
    return reinterpret_cast<Engine*>(static_cast<uint8_t*>(refCount) - offsetof(Engine, m_refCountVtable));
}

/** @ 0x82449140 | size: 0x8 (was ph_vt3DB0_7_Thunk) */
Engine* DeleteEngineFromRefCount(void* refCount, uint32_t flags) {
    return DeleteEngine(EngineFromRefCount(refCount), flags);
}

/** @ 0x82449148 | size: 0x8 (was ph_vt3DB0_8_Thunk) */
int32_t AddRefFromRefCount(void* refCount) {
    return EngineFromRefCount(refCount)->AddRef();
}

/** @ 0x82449150 | size: 0x8 (was ph_vt3DB0_9_Thunk) */
int32_t ReleaseFromRefCount(void* refCount) {
    return EngineFromRefCount(refCount)->Release();
}

/** Engine::ShutDown @ 0x82449C98 | size: 0x18C (was ph_vt3DB0_15_9C98) — not from a notification callback. */
Result Engine::ShutDown() {
    const Result result = CheckNotCallback();
    if (result < 0) {
        return result;
    }
    if (m_pNotificationCallback != 0) {
        EngineLock lock(this);
        CallSlot(this, kSlotEngineUnregisterNotification, 0u);  // all of them
    }
    DeleteAllNodes(m_endedNotifications);

    ListNode* next = nullptr;
    for (ListNode* link = m_soundBanks.m_pNext; link != &m_soundBanks; link = next) {
        next = link->m_pNext;
        CallSlot(SoundBankFromLink(link), kSlotSoundBankDestroy);
    }
    for (ListNode* link = m_waveBanks.m_pNext; link != &m_waveBanks; link = next) {
        next = link->m_pNext;
        CallSlot(WaveBankFromLink(link), kSlotWaveBankDestroy);
    }
    {
        EngineLock lock(this);
        DestroyReleasedWaves();
    }
    if (m_pSettings != nullptr) {
        CallSlot(m_pSettings, 0, 1u);
    }
    m_pSettings = nullptr;

    EngineLock lock(this);
    m_isShutDown = 1;
    CallSlot(m_pRenderer, 0, 1u);
    m_isInitialized = 0;
    return result;
}

// ── update ──────────────────────────────────────────────────────────────────

/** Engine::DestroyReleasedWaves @ 0x82449B50 | size: 0x7C (was ph_9B50) */
void Engine::DestroyReleasedWaves() {
    DeleteAllNodes(m_releasedWaves);
}

/** Engine::DoWork @ 0x82449E28 | size: 0x1F0 — also plays the queued cues that no limit holds back any more. */
Result Engine::DoWork() {
    EngineLock lock(this);
    const Result result = CheckNotCallback();
    if (result < 0) {
        return result;
    }
    DestroyReleasedWaves();
    DeleteAllNodes(m_endedNotifications);

    ListNode* next = nullptr;
    for (ListNode* link = m_cues.m_pNext; link != &m_cues; link = next) {
        next = link->m_pNext;
        CallSlot(CueFromLink(link), kSlotCueUpdate);
    }
    for (ListNode* link = m_waveBanks.m_pNext; link != &m_waveBanks; link = next) {
        next = link->m_pNext;
        CallSlot(WaveBankFromLink(link), kSlotWaveBankUpdate);
    }
    for (ListNode* link = m_queuedCues.m_pNext; link != &m_queuedCues; link = next) {
        next = link->m_pNext;
        Cue* const cue = CueFromLink(link);
        if (m_pSettings == nullptr || !m_pSettings->CanStart(cue)) {
            continue;
        }
        link->Unlink();
        link->InsertBefore(&m_cues);
        if (CallSlot<Result>(cue, kSlotPlay) < 0 && CallSlot<int32_t>(cue, kSlotGetReleaseWhenStopped) != 0) {
            CallSlot(cue, kSlotDestroy);
        }
    }
    return result;
}

/**
 * Engine::StopCues @ 0x8244A158 | size: 0x144
 *
 * Deletes the queued cues and stops the others of a sound bank, all or those with one index. The first error ends
 * it. With `wait` it updates the engine until all cues of the bank have stopped, whatever their index.
 */
Result Engine::StopCues(SoundBank* bank, uint16_t cueIndex, int32_t immediate, int32_t wait) {
    DestroyCues(nullptr, bank, cueIndex);
    Result result = kOk;
    {
        EngineLock lock(this);
        ListNode* next = nullptr;
        for (ListNode* link = m_cues.m_pNext; link != &m_cues && result >= 0; link = next) {
            next = link->m_pNext;
            Cue* const cue = CueFromLink(link);
            if ((cueIndex == kInvalidIndex || cue->m_index == cueIndex) && cue->m_pBank == bank &&
                (cue->StateBits() & (kCueStopping | kCueStopped)) == 0) {
                result = CallSlot<Result>(cue, kSlotStop, immediate != 0 ? 1u : 0u);
            }
        }
    }
    if (result < 0 || wait == 0) {
        return result;
    }

    const auto isAnyPlaying = [&] {
        for (ListNode* link = m_cues.m_pNext; link != &m_cues; link = link->m_pNext) {
            Cue* const cue = CueFromLink(link);
            if (cue->m_pBank == bank && (cue->StateBits() & kCueStopped) == 0) {
                return true;
            }
        }
        return false;
    };
    do {
        DoWork();
    } while (isAnyPlaying());
    return result;
}

// ── conditions ──────────────────────────────────────────────────────────────

/** Engine::RandomFloat @ 0x82447D48 | size: 0x88 — between the two, both included. */
float Engine::RandomFloat(float minimum, float maximum) {
    if (minimum == maximum) {
        return minimum;
    }
    const float value = static_cast<float>(static_cast<int64_t>(NextShuffledRandom(&m_random)));
    return value / static_cast<float>(static_cast<int64_t>(m_randomRange)) * (maximum - minimum) + minimum;
}

/**
 * The value of one side of a comparison; unchanged when the variable does not exist. Expanded inline in the
 * original.
 */
void Engine::GetOperand(uint32_t type, const Condition::Operand& operand, float* value) {
    if (type == Condition::kVariable) {
        CallSlot(this, kSlotEngineGetGlobalVariable, operand.m_variable, value);
    } else if (type == Condition::kConstant) {
        *value = operand.m_values[0];
    } else {
        *value = RandomFloat(operand.m_values[0], operand.m_values[1]);
    }
}

static bool Compare(uint32_t comparison, float left, float right) {
    switch (comparison) {
        case Condition::kLess:
            return left < right;
        case Condition::kLessOrEqual:
            return left <= right;
        case Condition::kGreater:
            return left > right;
        case Condition::kGreaterOrEqual:
            return left >= right;
        case Condition::kEqual:
            return left == right;
        default:
            return left != right;
    }
}

/** Engine::EvaluateCondition @ 0x82447DD0 | size: 0x3A0 */
bool Engine::EvaluateCondition(const Condition* condition) {
    const uint32_t types = condition->m_operandTypes;
    float left = 0.0f;
    float right = 0.0f;
    GetOperand(types & 3, condition->m_operands[0], &left);
    GetOperand(types >> 2 & 3, condition->m_operands[1], &right);
    const bool first = Compare(condition->m_operators >> 2 & 7, left, right);

    const uint32_t junction = condition->m_operators & 3;
    if (junction == Condition::kFirstOnly) {
        return first;
    }
    GetOperand(types >> 4 & 3, condition->m_operands[2], &left);
    GetOperand(types >> 6, condition->m_operands[3], &right);
    const bool second = Compare(condition->m_operators >> 5, left, right);
    switch (junction) {
        case Condition::kAnd:
            return first && second;
        case Condition::kOr:
            return first || second;
        default:
            return first != second;
    }
}

/** NextWaveEvent::IsConditionMet @ 0x8245A758 | size: 0x48 */
bool NextWaveEvent::IsConditionMet() {
    return m_isUnconditional != 0 ||
           m_pEngine->EvaluateCondition(
               reinterpret_cast<const Condition*>(reinterpret_cast<const uint8_t*>(m_pData.Get()) + 7));
}

// ── notifications ───────────────────────────────────────────────────────────

/** 0 matches everything. */
static bool MatchesObject(uint32_t wanted, uint32_t object) {
    return wanted == 0 || wanted == object;
}

/**
 * Engine::Matches @ 0x82448308 | size: 0x194
 * Whether a notification is one of those that the game asked for. Only the first object given is compared.
 */
bool Engine::Matches(const Notification& notification, const NotificationDescription& description) {
    if (notification.m_type != description.m_type) {
        return false;
    }
    const auto matchesCue = [&](uint32_t bank, uint16_t cueIndex) {
        return description.m_pSoundBank == bank &&
               (description.m_cueIndex == kInvalidIndex || description.m_cueIndex == cueIndex);
    };
    switch (notification.m_type) {
        case kNotifyCuePrepared:
        case kNotifyCuePlay:
        case kNotifyCueStop:
        case kNotifyCueDestroyed:
        case kNotifyMarker:
        case kNotifyLocalVariableChanged:
            return description.m_pSoundBank != 0
                       ? matchesCue(notification.m_cue.m_pBank, notification.m_cue.m_cueIndex)
                       : MatchesObject(description.m_pCue, notification.m_cue.m_pCue);
        case kNotifySoundBankDestroyed:
            return MatchesObject(description.m_pSoundBank, notification.m_pBank);
        case kNotifyWaveBankDestroyed:
        case kNotifyWaveBankPrepared:
            return MatchesObject(description.m_pWaveBank, notification.m_pBank);
        case kNotifyWavePlay:
        case kNotifyWaveStop:
            if (description.m_pSoundBank != 0) {
                return matchesCue(notification.m_wave.m_pSoundBank, notification.m_wave.m_cueIndex);
            }
            if (description.m_pWaveBank != 0) {
                return description.m_pWaveBank == notification.m_wave.m_pWaveBank;
            }
            return MatchesObject(description.m_pCue, notification.m_wave.m_pCue);
        case kNotifyGlobalVariableChanged:
        case 10:
        case 11:
            return true;
        default:
            return false;
    }
}

/**
 * PostNotification @ 0x82449980 | size: 0x17C
 *
 * Tells the game once, even when several of its requests match; the context is that of the last one. Requests that
 * are not meant to stay end here.
 */
void PostNotification(Engine* engine, Notification notification) {
    if (engine->m_pNotificationCallback == 0) {
        return;
    }
    notification.m_timeStamp = GetTickCount();
    bool isWanted = false;
    ListNode* next = nullptr;
    for (ListNode* link = engine->m_notifications.m_pNext; link != &engine->m_notifications; link = next) {
        next = link->m_pNext;
        const NotificationDescription& description = reinterpret_cast<NotificationRequest*>(link)->m_description;
        if (!engine->Matches(notification, description)) {
            continue;
        }
        isWanted = true;
        notification.m_context = description.m_context;
        if ((description.m_flags & kNotificationPersists) == 0) {
            link->Unlink();
            link->InsertBefore(&engine->m_endedNotifications);
        }
    }
    if (isWanted) {
        // See CheckNotCallback. The original stores both values with interlocked instructions.
        engine->m_callbackThread = static_cast<int32_t>(ToGuest(GetCurrentThreadId()));
        reinterpret_cast<void (*)(const Notification*)>(
            static_cast<uintptr_t>(engine->m_pNotificationCallback))(&notification);
        engine->m_callbackThread = kNoThread;
    }
}

}  // namespace xact
