/**
 * msg_xact_prepare.cpp — XACT: runtime parameter controls, and the creation and end of waves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See msg_xact.hpp for what this code is and where the names come from.
 */

#include <cstring>

#include "game/network/msg_xact_bank.hpp"
#include "game/network/msg_xact_cue.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableListNode      = 0x82003DC8;
constexpr uint32_t kVtableRpc           = 0x82004A4C;
constexpr uint32_t kVtableRpcLink       = 0x82004A48;
constexpr uint32_t kVtableWave          = 0x82005098;
constexpr uint32_t kVtableScheduledEvent = 0x82004A34;
constexpr uint32_t kVtablePlayEvent     = 0x82005590;

constexpr uint32_t kMemTagRpcInstances = 0x20840053;
constexpr uint32_t kMemTagWave         = 0x20848008;
constexpr uint32_t kMemTagWaveEvent    = 0x2084800D;

constexpr uint32_t kSlotRpcApply         = 0x00;
constexpr uint32_t kSlotSoundGetRpcTable = 0x10;
constexpr uint32_t kSlotSettingsGetRpc   = 0x0C;
constexpr uint32_t kSlotEventFire         = 0x04;
constexpr uint32_t kSlotEventPrepare      = 0x08;
constexpr uint32_t kSlotEventGetDuration  = 0x0C;
constexpr uint32_t kSlotEventSetScheduled = 0x10;

constexpr int32_t kNoEndTime = 0x7FFFFFFF;

// In ScheduledEvent::m_flags. What sets the last two was not established.
constexpr uint8_t kEventInWaveList = 0x08;  // it has an entry in Wave::m_eventLinks
constexpr uint8_t kEventEndedEarly = 0x40;  // m_earlyEndTime is used instead of m_endTime
constexpr uint8_t kEventCounted    = 0x80;  // it is counted in Wave::m_countedEvents

// In EventData::m_header: what the time is counted from. Without either, it is the end of the reference.
constexpr uint32_t kEventFromWaveStart      = 0x20000000;
constexpr uint32_t kEventFromReferenceStart = 0x40000000;

// Variables with these numbers hold a time that is measured for each wave.
constexpr uint16_t kVariableAttackTime  = 1;
constexpr uint16_t kVariableReleaseTime = 2;

template <typename T>
T ReadUnaligned(const void* data) {
    T value;
    std::memcpy(&value, data, sizeof(value));
    return value;
}

void InitListNode(ListNode& node, uint32_t vtable) {
    node.m_pNext = &node;
    node.m_pPrev = &node;
    node.m_vtable = vtable;
}

}  // namespace

// ── runtime parameter controls ──────────────────────────────────────────────

/** RpcInstance::Construct @ 0x82453098 | size: 0x64 */
void RpcInstance::Construct() {
    InitListNode(m_link, kVtableRpcLink);
    m_vtable = kVtableRpc;
    m_pEngine = nullptr;
    m_pData = nullptr;
    m_pVariable = nullptr;
    m_pTrack = nullptr;
    m_pSound = nullptr;
    m_lastValue = 0.0f;
    m_hasLastValue = 0;
    m_isAttackRunning = 1;
}

/** Part of AttachToSound and AttachToTrack: finds the variable and observes it. */
Result RpcInstance::ObserveVariable(Cue* cue) {
    Result result = kOk;
    const uint16_t index = *m_pData;
    if ((m_pEngine->GetVariableData(index)->m_flags & kVariablePerCue) != 0) {
        Variable* variable = m_pVariable;
        result = cue->GetOrCreateVariable(index, &variable);
        m_pVariable = variable;
        if (result < 0) {
            return result;
        }
    } else {
        m_pVariable = m_pEngine->GetGlobalVariable(index);
        if (m_pVariable == nullptr) {
            return kInvalidVariable;
        }
    }
    m_pVariable->m_observers.PushBack(this);
    return result;
}

/** RpcInstance::AttachToSound @ 0x82453198 | size: 0xB4 */
Result RpcInstance::AttachToSound(Engine* engine, Sound* sound, uint16_t* data) {
    m_pEngine = engine;
    m_pData = data;
    m_pSound = sound;
    return ObserveVariable(sound->m_pCue);
}

/** RpcInstance::AttachToTrack @ 0x82453250 | size: 0xB8 */
Result RpcInstance::AttachToTrack(Engine* engine, Track* track, uint16_t* data) {
    m_pEngine = engine;
    m_pData = data;
    m_pTrack = track;
    return ObserveVariable(track->m_pSound->m_pCue);
}

/**
 * RpcInstance::Evaluate @ 0x82452EE0 | size: 0x194
 * Applies the curve to the variable, or to the time since the wave of the track started or was released.
 */
void RpcInstance::Evaluate() {
    const uint16_t variable = *m_pData;
    if (variable != kVariableAttackTime && variable != kVariableReleaseTime) {
        CallSlot(this, kSlotRpcApply, m_pVariable->m_value);
        return;
    }
    if (variable == kVariableAttackTime && m_isAttackRunning == 0) {
        return;
    }
    const uint32_t slot = variable == kVariableAttackTime ? kPlayEventGetStartTick : kPlayEventGetReleaseTick;
    ScheduledEvent* playEvent = m_pTrack->m_pWave->m_pPlayEvent;
    if (playEvent == nullptr || CallSlot<int32_t>(playEvent, slot) == 0) {
        return;
    }
    const uint32_t now = GetTickCount();
    playEvent = m_pTrack->m_pWave->m_pPlayEvent;
    const uint32_t start = playEvent != nullptr ? CallSlot<uint32_t>(playEvent, slot) : 0;
    CallSlot(this, kSlotRpcApply, static_cast<float>(static_cast<int32_t>(now - start)));
}

/** Engine::GetRpcData @ 0x82448D90 | size: 0x24 */
uint16_t* Engine::GetRpcData(uint32_t offset) {
    return m_pSettings != nullptr ? CallSlot<uint16_t*>(m_pSettings, kSlotSettingsGetRpc, offset) : nullptr;
}

/** Sound::GetRpcOffset @ 0x824540C8 | size: 0x7C */
uint32_t Sound::GetRpcOffset(uint8_t index) {
    const auto* table = CallSlot<const uint8_t*>(this, kSlotSoundGetRpcTable);
    uint32_t skipped = 0;
    if ((m_pData->m_flags & kSoundHasEffectRpc) != 0) {
        skipped = CallSlot<const uint8_t*>(this, kSlotSoundGetRpcTable)[2] * 4 + 1;
    }
    return ReadUnaligned<uint32_t>(table + index * 4 + skipped + 3);
}

/** Sound::GetTrackRpcOffset @ 0x824548C8 | size: 0x98 */
uint32_t Sound::GetTrackRpcOffset(uint8_t trackIndex, uint8_t index) {
    const uint8_t* list = CallSlot<const uint8_t*>(this, kSlotSoundGetRpcTable) + 2;
    if ((m_pData->m_flags & kSoundHasSoundRpc) != 0) {
        list += GetRpcCount() * 4 + 1;
    }
    for (uint8_t i = 0; i < trackIndex; ++i) {
        list += *list * 4 + 1;
    }
    return ReadUnaligned<uint32_t>(list + index * 4 + 1);
}

/**
 * CreateRpcArray
 * Part of Sound::CreateRpcInstances and Track::CreateRpcInstances: the array is preceded by its element count.
 */
RpcInstance* CreateRpcArray(uint8_t count) {
    void* memory = count == 0 ? rage_Alloc(sizeof(uint32_t))
                              : XMemAlloc(count * sizeof(RpcInstance) + sizeof(uint32_t), kMemTagRpcInstances);
    if (memory == nullptr) {
        return nullptr;
    }
    *static_cast<uint32_t*>(memory) = count;
    auto* instances = reinterpret_cast<RpcInstance*>(static_cast<uint32_t*>(memory) + 1);
    for (uint8_t i = 0; i < count; ++i) {
        instances[i].Construct();
    }
    return instances;
}

/** Track::CreateRpcInstances @ 0x82459F30 | size: 0x154 */
Result Track::CreateRpcInstances() {
    if ((m_pSound->m_pData->m_flags & kSoundHasTrackRpc) == 0) {
        return kOk;
    }
    const uint8_t count = m_pSound->GetTrackRpcCount(m_index);
    m_pRpcInstances = CreateRpcArray(count);
    if (m_pRpcInstances == nullptr) {
        return kOutOfMemory;
    }
    Result result = kOk;
    for (uint8_t i = 0; i < count && result >= 0; ++i) {
        uint16_t* data = m_pEngine->GetRpcData(m_pSound->GetTrackRpcOffset(m_index, i));
        result = m_pRpcInstances[i].AttachToTrack(m_pEngine, this, data);
    }
    return result;
}

/** Track::EvaluateRpcInstances @ 0x8245A088 | size: 0x70 */
void Track::EvaluateRpcInstances() {
    if ((m_pSound->m_pData->m_flags & kSoundHasTrackRpc) == 0) {
        return;
    }
    const uint8_t count = m_pSound->GetTrackRpcCount(m_index);
    for (uint8_t i = 0; i < count; ++i) {
        m_pRpcInstances[i].Evaluate();
    }
}

/**
 * Track::HasReleaseVolumeRpc @ 0x82459D88 | size: 0xB4
 * True when a curve over the release time controls parameter 0. That this is the volume is inferred.
 */
bool Track::HasReleaseVolumeRpc() {
    if ((m_pSound->m_pData->m_flags & kSoundHasTrackRpc) == 0) {
        return false;
    }
    const uint8_t count = m_pSound->GetTrackRpcCount(m_index);
    for (uint8_t i = 0; i < count; ++i) {
        const uint16_t* data = m_pRpcInstances[i].m_pData;
        if (*data == kVariableReleaseTime &&
            ReadUnaligned<uint16_t>(reinterpret_cast<const uint8_t*>(data) + 3) == 0) {
            return true;
        }
    }
    return false;
}

// ── waves ───────────────────────────────────────────────────────────────────

/** Engine::ReleaseWave @ 0x82449B30 | size: 0x20 — puts the wave on the list at +0x4C. */
void Engine::ReleaseWave(Wave* wave) {
    wave->m_link.InsertBefore(&m_releasedWaves);
}

/** Sound::AddWaiting @ 0x82454698 | size: 0x20 */
void Sound::AddWaiting(ScheduledEvent* event) {
    event->m_link.InsertBefore(&m_waiting);
}

/** Sound::AddScheduled @ 0x824545D8 | size: 0xBC — or fires the event at once when its time has come. */
void Sound::AddScheduled(ScheduledEvent* event) {
    CallSlot(event, kSlotEventSetScheduled, 1);
    if (event->m_time <= m_pEngine->m_time) {
        CallSlot(event, kSlotEventFire);
        return;
    }
    ListNode* position = m_scheduled.m_pNext;
    while (position != &m_scheduled && reinterpret_cast<const ScheduledEvent*>(position)->m_time <= event->m_time) {
        position = position->m_pNext;
    }
    event->m_link.InsertBefore(position);
}

/** ScheduledEvent::ConstructBase @ 0x824526E8 | size: 0x54 */
void ScheduledEvent::ConstructBase(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                                   bool isInWaveList) {
    InitListNode(m_link, kVtableScheduledEvent);
    m_pEngine = engine;
    m_pData = data;
    m_pReference = reference;
    m_pWave = wave;
    m_time = 0;
    m_earlyEndTime = 0;
    m_startTime = 0;
    m_endTime = 0;
    m_flags = isInWaveList ? kEventInWaveList : 0;
}

/** PlayEvent::Construct @ 0x8245D3E8 | size: 0x70 */
PlayEvent* PlayEvent::Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                                uint32_t reservedAfterLoopCount) {
    ConstructBase(engine, wave, data, reference, false);
    m_link.m_vtable = kVtablePlayEvent;
    m_notifyOnLoop = 0;
    m_loopCount = ReadUnaligned<uint8_t>(reinterpret_cast<const uint8_t*>(m_pData.Get()) + 0x0A);
    m_reservedAfterLoopCount = reservedAfterLoopCount;
    m_pWaveInstance = nullptr;
    m_startTick = 0;
    m_releaseTick = 0;
    return this;
}

/** ScheduledEvent::Cancel @ 0x824527C0 | size: 0xC0 */
void ScheduledEvent::Cancel() {
    m_link.Unlink();
    CallSlot(this, kSlotEventSetScheduled, 0);
    if ((m_flags & kEventInWaveList) != 0) {
        m_pWave->RemoveEventLink(this);
        return;
    }
    if ((m_flags & kEventCounted) != 0) {
        m_pWave->m_countedEvents--;
    }
    m_pWave->m_activeEvents--;
    m_pWave->StopWhenFinished();
}

/**
 * ScheduledEvent::Schedule @ 0x824528A8 | size: 0x184
 * Works out when the event happens, from the start of its wave or from the event that it refers to.
 */
void ScheduledEvent::Schedule() {
    const uint32_t header = m_pData->m_header;
    if ((header & kEventFromWaveStart) != 0) {
        const auto start = (m_flags & kEventInWaveList) != 0 ? static_cast<int32_t>(GetTickCount())
                                                             : m_pWave->m_playTick;
        m_time = GetTimeOffset() - m_startTime + start;
    } else {
        int32_t start = m_pReference->m_endTime;
        if ((header & kEventFromReferenceStart) != 0) {
            start = m_pReference->m_time;
        } else if ((m_pReference->m_flags & kEventEndedEarly) != 0) {
            start = m_pReference->m_earlyEndTime;
        }
        m_time = start - m_startTime + GetTimeOffset();
    }
    m_startTime = 0;
    if (m_pData->m_randomDelay != 0) {
        m_time += static_cast<int32_t>(m_pEngine->RandomUnsigned(0, m_pData->m_randomDelay));
    }
    const int32_t duration = CallSlot<int32_t>(this, kSlotEventGetDuration);
    m_endTime = duration == kNoEndTime ? kNoEndTime : m_time + duration;
    m_pWave->m_pTrack->m_pSound->AddScheduled(this);
}

/** Wave::Construct @ 0x82458EB0 | size: 0x64. The original has a fourth parameter that it does not use. */
Wave* Wave::Construct(Engine* engine, Track* track) {
    InitListNode(m_link, kVtableWave);
    m_pEngine = engine;
    m_pTrack = track;
    m_pEvents = nullptr;
    m_eventCount = 0;
    m_playTick = 0;
    m_pPlayEvent = nullptr;
    m_state = kPlaybackCreated;
    m_activeEvents = 0;
    m_countedEvents = 0;
    m_flags = 0;
    InitListNode(m_eventLinks, kVtableListNode);
    m_isStoppingImmediately = 0;
    return this;
}

/** Wave::Destroy @ 0x82458F18 | size: 0x12C */
void Wave::Destroy() {
    m_link.m_vtable = kVtableWave;
    if (m_link.IsLinked()) {
        m_link.Unlink();
    }
    if (m_pEvents != nullptr) {
        CancelEvents();
        for (uint8_t i = 0; i < m_eventCount; ++i) {
            if (m_pEvents[i] != nullptr) {
                CallSlot(m_pEvents[i], 0, 1u);
            }
        }
        XMemFree(m_pEvents, kMemTagGeneral);
    }
    // Each entry takes itself off the list.
    while (m_eventLinks.IsLinked()) {
        if (m_eventLinks.m_pNext != nullptr) {
            CallSlot(m_eventLinks.m_pNext, 0, 1u);
        }
    }
    m_eventLinks.m_vtable = kVtableListNode;
    m_link.m_vtable = kVtableListNode;
}

/**
 * Wave::CancelEvents @ 0x82458C28 | size: 0xBC
 * Returns how many of the wave's own events were still to come.
 */
int32_t Wave::CancelEvents() {
    EngineLock lock(m_pEngine);
    int32_t count = 0;
    for (uint8_t i = 0; i < m_eventCount; ++i) {
        ScheduledEvent* event = m_pEvents[i];
        if ((event->m_flags & kEventScheduled) != 0) {
            m_pTrack->m_pSound->CancelEvent(event);
            ++count;
        }
    }
    // Cancelling an event takes it off this list.
    while (m_eventLinks.IsLinked()) {
        m_pTrack->m_pSound->CancelEvent(
            reinterpret_cast<WaveEventLink*>(m_eventLinks.m_pNext.Get())->m_pEvent);
    }
    return count;
}

/** Wave::RemoveEventLink @ 0x82459850 | size: 0x50 */
void Wave::RemoveEventLink(const ScheduledEvent* event) {
    for (ListNode* link = m_eventLinks.m_pNext; link != &m_eventLinks; link = link->m_pNext) {
        if (reinterpret_cast<const WaveEventLink*>(link)->m_pEvent == event) {
            link->Unlink();
            return;
        }
    }
}

/** Wave::StopWhenFinished @ 0x82458CE8 | size: 0x40 */
void Wave::StopWhenFinished() {
    if (m_activeEvents == 0 && m_countedEvents == 0 && m_eventLinks.m_pNext == &m_eventLinks &&
        m_eventLinks.m_pPrev == &m_eventLinks) {
        m_state = kPlaybackStopped;
    }
}

/**
 * Wave::Stop @ 0x82459760 | size: 0xD0
 * A second call has an effect only when it asks for an immediate stop and the first did not.
 */
Result Wave::Stop(int32_t immediate) {
    if (m_state == kPlaybackStopped ||
        (m_state == kPlaybackStopping && (m_isStoppingImmediately != 0 || immediate == 0))) {
        return kOk;
    }
    int32_t cancelledCount = 0;
    m_state = kPlaybackStopping;
    if (immediate != 0) {
        m_isStoppingImmediately = 1;
        cancelledCount = CancelEvents();
    }
    if (m_pPlayEvent != nullptr && CallSlot<int32_t>(m_pPlayEvent, kPlayEventHasStarted) != 0) {
        CallSlot(m_pPlayEvent, kPlayEventStop, immediate);
    }
    if (immediate != 0 && cancelledCount == 0) {
        m_state = kPlaybackStopped;
    }
    return kOk;
}

/** Wave::PrepareSingle @ 0x82458AE0 | size: 0x148 — for a wave whose only event is the one that plays it. */
Result Wave::PrepareSingle(EventData* event, int32_t startTime) {
    m_state = kPlaybackPreparing;
    m_eventCount = 1;
    m_pEvents = static_cast<GuestPtr<ScheduledEvent>*>(XMemAlloc(sizeof(GuestPtr<ScheduledEvent>), kMemTagGeneral));
    if (m_pEvents != nullptr) {
        auto* playEvent = static_cast<PlayEvent*>(XMemAlloc(sizeof(PlayEvent), kMemTagWaveEvent));
        m_pEvents[0] = playEvent != nullptr ? playEvent->Construct(m_pEngine, this, event, nullptr, 0) : nullptr;
        if (m_pEvents[0] != nullptr) {
            m_pPlayEvent = m_pEvents[0];
            const Result result = CallSlot<Result>(m_pPlayEvent, kSlotEventPrepare, startTime);
            if (result >= 0 && CallSlot<int32_t>(m_pPlayEvent, kPlayEventIsPrepared) != 0) {
                m_state = kPlaybackPrepared;
            }
            return result;
        }
    }
    m_eventCount = 0;
    if (m_pEvents != nullptr) {
        XMemFree(m_pEvents, kMemTagGeneral);
        m_pEvents = nullptr;
    }
    return kOutOfMemory;
}

/** Track::CreateWave @ 0x82459AE0 | size: 0xB4 — a wave with the events at the offset in the sound bank. */
Result Track::CreateWave(uint32_t eventOffset, GuestPtr<Wave>* result, int32_t startTime) {
    auto* wave = static_cast<Wave*>(XMemAlloc(sizeof(Wave), kMemTagWave));
    if (wave == nullptr) {
        return kOutOfMemory;
    }
    wave->Construct(m_pEngine, this);
    const Result status = XactWave_CreateEvents(wave, eventOffset, startTime);
    if (status < 0) {
        CallSlot(wave, 0, 1u);
        return status;
    }
    *result = wave;
    return status;
}

/** Track::LoadNextWave @ 0x8245A318 | size: 0x64 */
void Track::LoadNextWave(const NextWaveEvent* event) {
    uint32_t eventOffset = 0xFFFFFFFF;
    if (event->m_hasEventOffset != 0) {
        eventOffset = ReadUnaligned<uint32_t>(reinterpret_cast<const uint8_t*>(event->m_pData.Get()) + 0x29);
    }
    GuestPtr<Wave> wave = {};
    if (CreateWave(eventOffset, &wave, 0) >= 0) {
        m_pNextWave = wave;
    }
}

}  // namespace xact
