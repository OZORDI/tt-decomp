/**
 * xact_varied_play_event.cpp — XACT: the event that plays one of several waves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from.
 */
#include "xdk/xact/xact_varied_play_event.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableListNode        = 0x82003DC8;
constexpr uint32_t kVtablePlayEventBase   = 0x82005510;
constexpr uint32_t kVtableVariedPlayEvent = 0x82005710;
constexpr uint32_t kVtableWaveEventLink   = 0x8200570C;

constexpr uint32_t kMemTagVariedPlayEvent = 0x2084800E;
constexpr uint32_t kMemTagWaveEventLink   = 0x2084802C;

constexpr uint32_t kSlotBankPrepareWave   = 0x24;
constexpr uint32_t kSlotInstanceDelete        = 0x00;
constexpr uint32_t kSlotInstancePrepare       = 0x04;
constexpr uint32_t kSlotInstancePlay          = 0x08;
constexpr uint32_t kSlotInstanceStop          = 0x0C;
constexpr uint32_t kSlotInstanceGetDurationMs = 0x20;
constexpr uint32_t kSlotInstancePause         = 0x24;

constexpr Result kNoWaveBank = static_cast<Result>(0x8AC70013);

constexpr uint32_t kEventVariesPitchAndVolume = 6;
constexpr uint32_t kVariedDataLoopCount = 0x07;
constexpr uint32_t kVariedDataTable     = 0x08;
constexpr uint32_t kVariedDataTableAfterVariation = 0x0F;

constexpr uint32_t kNewWaveForEachLoop = 0x00400000;  // in VariationTableHeader::m_flags

// A marker one millisecond after it is scheduled.
constexpr uint32_t kNextWaveMarkerHeader = 0x20000000 | 1 << 5 | kEventMarker;
constexpr int32_t  kMarkerForNextWave    = 1;

uint8_t* DataOf(const ScheduledEvent* event) {
    return reinterpret_cast<uint8_t*>(event->m_pData.Get());
}

WaveInstance* InstanceOf(VariedPlayEvent* event) {
    return CallSlot<WaveInstance*>(event, kPlayEventGetWaveInstance);
}

}  // namespace

// ── life ────────────────────────────────────────────────────────────────────

/** VariedPlayEvent::Construct @ 0x8245F420 | size: 0xD0 */
VariedPlayEvent* VariedPlayEvent::Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference) {
    ConstructBase(engine, wave, data, reference, false);
    m_link.m_vtable = kVtableVariedPlayEvent;
    m_notifyOnLoop = 0;
    m_selector.Construct(engine, DataOf(this) + (m_pData->Type() == kEventVariesPitchAndVolume
                                                     ? kVariedDataTableAfterVariation
                                                     : kVariedDataTable));
    m_loopCount = DataOf(this)[kVariedDataLoopCount];
    m_pWaveInstance = nullptr;
    m_startTick = 0;
    m_releaseTick = 0;
    m_waveStartTick = 0;
    m_nextWaveMarker.Construct(engine, wave, reinterpret_cast<EventData*>(&m_nextWaveData), kMarkerForNextWave, nullptr,
                               nullptr, true, nullptr);
    m_nextWaveLink.m_pEvent = &m_nextWaveMarker;
    m_nextWaveLink.m_link.m_vtable = kVtableWaveEventLink;
    m_nextWaveLink.m_link.m_pNext = &m_nextWaveLink.m_link;
    m_nextWaveLink.m_link.m_pPrev = &m_nextWaveLink.m_link;
    return this;
}

/** VariedPlayEvent::Destroy @ 0x8245F540 | size: 0xA8 */
void VariedPlayEvent::Destroy() {
    m_link.m_vtable = kVtableVariedPlayEvent;
    if (m_pWaveInstance != nullptr) {
        CallSlot(m_pWaveInstance, kSlotInstanceDelete, 1u);
    }
    m_nextWaveLink.m_link.Unlink();
    m_nextWaveLink.m_link.m_vtable = kVtableListNode;
    m_nextWaveMarker.Destroy();
    m_selector.Destroy();
    m_link.m_vtable = kVtablePlayEventBase;
    DestroyBase();
}

/** VariedPlayEvent::Delete @ 0x8245F7D0 | size: 0x58 */
VariedPlayEvent* VariedPlayEvent::Delete(uint32_t flags) {
    Destroy();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagVariedPlayEvent);
    }
    return this;
}

/** DeleteWaveEventLink @ 0x8245F760 | size: 0x70 */
WaveEventLink* DeleteWaveEventLink(WaveEventLink* link, uint32_t flags) {
    link->m_link.Unlink();
    link->m_link.m_vtable = kVtableListNode;
    if ((flags & 1) != 0) {
        XMemFree(link, kMemTagWaveEventLink);
    }
    return link;
}

// ── playing ─────────────────────────────────────────────────────────────────

/** VariedPlayEvent::Prepare @ 0x8245F5E8 | size: 0x178 — always from the start of the wave. */
Result VariedPlayEvent::Prepare(int32_t) {
    uint16_t waveIndex;
    uint8_t bankIndex;
    Result result = CallSlot<Result>(this, kPlayEventChooseNextWave, &waveIndex, &bankIndex);
    if (result < 0) {
        return result;
    }
    WaveBank* bank = m_pWave->m_pTrack->m_pSound->m_pCue->m_pBank->GetWaveBank(bankIndex);
    if (bank == nullptr) {
        return kNoWaveBank;
    }
    if (bank->m_isPrepared == 0) {
        return kBankNotPrepared;
    }
    GuestPtr<WaveInstance> instance;
    result = CallSlot<Result>(bank, kSlotBankPrepareWave, waveIndex, this, &instance);
    if (result < 0) {
        return result;
    }
    const int32_t choosesNextWave = (m_selector.GetHeader()->m_flags & kNewWaveForEachLoop) != 0 ? 1 : 0;
    const uint8_t loopCount = CallSlot<uint8_t>(this, kPlayEventGetLoopCount);
    result = CallSlot<Result>(instance, kSlotInstancePrepare, loopCount, choosesNextWave, 0);
    if (result >= 0) {
        CallSlot(this, kPlayEventSetWaveInstance, instance.Get());
        instance->m_link.InsertBefore(&bank->m_preparedWaves);
    } else if (instance != nullptr) {
        CallSlot(instance, kSlotInstanceDelete, 1u);
    }
    return result;
}

/** VariedPlayEvent::Fire @ 0x8245EFC0 | size: 0x78 */
void VariedPlayEvent::Fire() {
    ScheduledEvent::Fire();
    WaveInstance* instance = InstanceOf(this);
    if (instance != nullptr && CallSlot<Result>(instance, kSlotInstancePlay, 0, 0) >= 0) {
        m_waveStartTick = static_cast<int32_t>(GetTickCount());
    }
    m_startTick = static_cast<int32_t>(GetTickCount());
}

/** VariedPlayEvent::Stop @ 0x8245F1E8 | size: 0xA0 */
Result VariedPlayEvent::Stop(int32_t immediate) {
    if (immediate == 0) {
        m_releaseTick = static_cast<int32_t>(GetTickCount());
    }
    if (InstanceOf(this) == nullptr) {
        return kOk;
    }
    return CallSlot<Result>(InstanceOf(this), kSlotInstanceStop, immediate == 0 ? 1u : 0u, 0, 0);
}

/** VariedPlayEvent::Pause @ 0x8245EF50 | size: 0x70 */
Result VariedPlayEvent::Pause(int32_t isPaused) {
    return InstanceOf(this) != nullptr ? CallSlot<Result>(InstanceOf(this), kSlotInstancePause, isPaused) : kOk;
}

// ── a new wave for each loop ────────────────────────────────────────────────

/**
 * VariedPlayEvent::BeforeNextWave @ 0x8245F288 | size: 0xE0
 * Has the next wave prepared almost at once. The original works out a later time from the length of the wave, but does not
 * use it.
 */
void VariedPlayEvent::BeforeNextWave() {
    const uint16_t waveIndex = InstanceOf(this)->m_waveIndex;
    int32_t totalMs;
    int32_t loopMs;
    if (InstanceOf(this)->m_pBank->GetWaveDuration(waveIndex, &totalMs, &loopMs) < 0) {
        return;
    }
    m_nextWaveMarker.Reset();
    m_nextWaveMarker.m_pWaveInstance = InstanceOf(this);
    m_nextWaveData.m_header = kNextWaveMarkerHeader;
    m_nextWaveData.m_randomDelay = 0;
    m_nextWaveData.m_separator = 0xFF;
    m_nextWaveData.m_marker = 0;
    m_pWave->AddEventLink(&m_nextWaveLink);
    m_nextWaveMarker.Schedule();
}

/** VariedPlayEvent::ChooseNextWave @ 0x8245F038 | size: 0x8 */
Result VariedPlayEvent::ChooseNextWave(uint16_t* index, uint8_t* bank) {
    return m_selector.SelectWave(index, bank);
}

/** VariedPlayEvent::ContinueWith @ 0x8245F3C8 | size: 0x58 */
void VariedPlayEvent::ContinueWith(WaveInstance* instance) {
    CallSlot(this, kPlayEventSetWaveInstance, instance);
    if (m_notifyOnLoop != 0) {
        m_pWave->m_pTrack->m_pSound->OnWaveLooped();
    }
}

// ── state ───────────────────────────────────────────────────────────────────

/** VariedPlayEvent::GetDuration @ 0x8245F130 | size: 0xB8 — in ms with all loops, as if every loop had the same wave. */
int32_t VariedPlayEvent::GetDuration() {
    if (InstanceOf(this) == nullptr) {
        return 0;
    }
    const uint16_t waveIndex = InstanceOf(this)->m_waveIndex;
    int32_t totalMs;
    int32_t loopMs;
    if (InstanceOf(this)->m_pBank->GetWaveDuration(waveIndex, &totalMs, &loopMs) < 0) {
        return 0;
    }
    return DataOf(this)[kVariedDataLoopCount] * loopMs + totalMs;
}

/** VariedPlayEvent::GetTimeToLoopEnd @ 0x8245F368 | size: 0x60 */
int32_t VariedPlayEvent::GetTimeToLoopEnd() {
    const int32_t played = static_cast<int32_t>(GetTickCount()) - m_waveStartTick;
    return CallSlot<int32_t>(InstanceOf(this), kSlotInstanceGetDurationMs) - played;
}

/** VariedPlayEvent::GetVariation @ 0x8245F520 | size: 0x20 */
const WaveVariation* VariedPlayEvent::GetVariation() {
    return m_pData->Type() == kEventVariesPitchAndVolume
               ? reinterpret_cast<const WaveVariation*>(DataOf(this) + kVariedDataTable)
               : nullptr;
}

/** VariedPlayEvent::GetLoopCount @ 0x8245F4F0 | size: 0x8 */
uint8_t VariedPlayEvent::GetLoopCount() {
    return m_loopCount;
}

/** VariedPlayEvent::GetWaveInstance @ 0x824834D8 | size: 0x8 */
WaveInstance* VariedPlayEvent::GetWaveInstance() {
    return m_pWaveInstance;
}

/** VariedPlayEvent::SetWaveInstance @ 0x824834B8 | size: 0x8 */
void VariedPlayEvent::SetWaveInstance(WaveInstance* instance) {
    m_pWaveInstance = instance;
}

/** VariedPlayEvent::GetStartTick @ 0x8245F510 | size: 0x8 */
int32_t VariedPlayEvent::GetStartTick() {
    return m_startTick;
}

/** VariedPlayEvent::GetReleaseTick @ 0x8245F518 | size: 0x8 */
int32_t VariedPlayEvent::GetReleaseTick() {
    return m_releaseTick;
}

}  // namespace xact
