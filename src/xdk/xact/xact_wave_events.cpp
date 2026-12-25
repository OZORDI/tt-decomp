/**
 * xact_wave_events.cpp — XACT: makes the events of a wave from the sound bank
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from.
 */
#include "xdk/xact/xact_varied_play_event.hpp"

namespace xact {
namespace {

constexpr uint32_t kSlotEventDelete  = 0x00;
constexpr uint32_t kSlotEventPrepare = 0x08;

constexpr uint32_t kEventFromWaveStart = 0x20000000;  // in EventData::m_header; otherwise m_separator is an earlier event

constexpr int32_t kMarkerForGame = 0;

// The types of the events, with the names of the public descriptions of the format as far as they have one.
enum EventType : uint32_t {
    kStop               = 0x00,
    kPlay               = 0x01,
    kPlayComplex        = 0x02,
    kPlayVaried         = 0x03,
    kPlayWithEffect     = 0x04,
    kPlayComplexWithEffect = 0x05,
    kPlayVariedWithEffect  = 0x06,
    kPitch              = 0x07,
    kVolume             = 0x08,
    kMarker             = kEventMarker,
    kNextWave           = 0x0A,
    kNextWaveWithEvents = 0x0B,
    kInstant            = 0x0C,
    kSetVariable        = 0x0D,
    kEmpty              = 0x0E,
    kSetVariableRepeated = 0x0F,
    kPitchRepeated      = 0x10,
    kVolumeRepeated     = 0x11,
    kMarkerRepeated     = kEventMarkerRepeated,
    kPlayCue            = 0x13,
};

constexpr uint32_t kVtableNextWaveEvent = 0x820054A4;
constexpr uint32_t kVtableInstantEvent  = 0x82005678;
constexpr uint32_t kVtableCueEvent      = 0x82005690;
constexpr uint32_t kVtablePlayEventBase = 0x82005510;

constexpr uint32_t kMemTagNextWaveEvent = 0x2084800A;
constexpr uint32_t kMemTagMarkerEvent   = 0x2084800B;
constexpr uint32_t kMemTagCueEvent      = 0x2084800C;
constexpr uint32_t kMemTagPlayEvent     = 0x2084800D;
constexpr uint32_t kMemTagVariedPlayEvent = 0x2084800E;
constexpr uint32_t kMemTagEmptyEvent    = 0x2084800F;
constexpr uint32_t kMemTagPitchEvent    = 0x20848010;
constexpr uint32_t kMemTagVariableEvent = 0x20848011;
constexpr uint32_t kMemTagVolumeEvent   = 0x20848012;
constexpr uint32_t kMemTagStopEvent     = 0x20848013;
constexpr uint32_t kMemTagInstantEvent  = 0x20848014;

// ── three small events ──────────────────────────────────────────────────────

// Has no effect and is over at once.
struct InstantEvent : ScheduledEvent {
    uint32_t m_reserved;  // +0x30  always 0

    InstantEvent* Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference);
    InstantEvent* Delete(uint32_t flags);
    void Fire();
};
static_assert(sizeof(InstantEvent) == 0x34, "InstantEvent is overlaid on guest memory");

// Plays another sound of the bank as a cue of its own.
struct CueEvent : ScheduledEvent {
    int32_t       m_notifyOnLoop;  // +0x30
    GuestPtr<Cue> m_pCue;          // +0x34

    CueEvent* Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference);
    CueEvent* Delete(uint32_t flags);
    void Fire();
    Result Prepare(int32_t time);
    int32_t IsPrepared();
};
static_assert(sizeof(CueEvent) == 0x38, "CueEvent is overlaid on guest memory");

/** InstantEvent::Construct @ 0x8245EBE8 | size: 0x48 */
InstantEvent* InstantEvent::Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference) {
    ConstructBase(engine, wave, data, reference, false);
    m_reserved = 0;
    m_link.m_vtable = kVtableInstantEvent;
    return this;
}

/** InstantEvent::Delete @ 0x8245EC68 | size: 0x68 */
InstantEvent* InstantEvent::Delete(uint32_t flags) {
    m_link.m_vtable = kVtableInstantEvent;
    DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagInstantEvent);
    }
    return this;
}

/** InstantEvent::Fire @ 0x8245EC30 | size: 0x38 */
void InstantEvent::Fire() {
    ScheduledEvent::Fire();
    Finish();
}

/** CueEvent::Construct @ 0x8245ECD0 | size: 0x50 */
CueEvent* CueEvent::Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference) {
    ConstructBase(engine, wave, data, reference, false);
    m_link.m_vtable = kVtableCueEvent;
    m_notifyOnLoop = 0;
    m_pCue = nullptr;
    return this;
}

/** CueEvent::Delete @ 0x8245EDE0 | size: 0x90 */
CueEvent* CueEvent::Delete(uint32_t flags) {
    m_link.m_vtable = kVtableCueEvent;
    if (m_pCue != nullptr) {
        CallSlot(m_pCue, kSlotDestroy);
    }
    m_link.m_vtable = kVtablePlayEventBase;
    DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagCueEvent);
    }
    return this;
}

/** CueEvent::Fire @ 0x8245ED20 | size: 0x60 */
void CueEvent::Fire() {
    ScheduledEvent::Fire();
    if (m_pCue != nullptr) {
        CallSlot(m_pCue, kSlotPlayAndRelease, 1);
        m_pCue = nullptr;
    }
    Finish();
}

/** CueEvent::Prepare @ 0x8245EE70 | size: 0x60 */
Result CueEvent::Prepare(int32_t) {
    const auto soundOffset = ReadBigEndian<uint32_t>(reinterpret_cast<const uint8_t*>(m_pData.Get()) + 7);
    GuestPtr<Cue> cue;
    const Result result = m_pWave->m_pTrack->m_pSound->m_pCue->m_pBank->PrepareSound(soundOffset, &cue);
    if (result >= 0) {
        m_pCue = cue;
    }
    return result;
}

/** CueEvent::IsPrepared @ 0x8245ED80 | size: 0x60 */
int32_t CueEvent::IsPrepared() {
    return m_pCue == nullptr || (m_pCue->StateBits() & kCuePrepared) != 0 ? 1 : 0;
}

// ── creation ────────────────────────────────────────────────────────────────

template <typename Event>
Event* Allocate(uint32_t attributes) {
    return static_cast<Event*>(XMemAlloc(sizeof(Event), attributes));
}

RepeatData* RepeatsAt(EventData* data, uint32_t offset) {
    return reinterpret_cast<RepeatData*>(reinterpret_cast<uint8_t*>(data) + offset);
}

// The event for the data; `isPlayEvent` tells whether it is the one that plays the wave.
ScheduledEvent* CreateEvent(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference, bool* isPlayEvent) {
    *isPlayEvent = false;
    switch (data->Type()) {
        case kPlay:
        case kPlayWithEffect:
        case kPlayComplex:
        case kPlayComplexWithEffect: {
            *isPlayEvent = true;
            auto* event = Allocate<PlayEvent>(kMemTagPlayEvent);
            const bool isComplex = data->Type() == kPlayComplex || data->Type() == kPlayComplexWithEffect;
            const uint32_t reserved =
                isComplex ? ReadBigEndian<uint32_t>(reinterpret_cast<const uint8_t*>(data) + 0x0B) : 0;
            return event != nullptr ? event->Construct(engine, wave, data, reference, reserved) : nullptr;
        }
        case kPlayVaried:
        case kPlayVariedWithEffect: {
            *isPlayEvent = true;
            auto* event = Allocate<VariedPlayEvent>(kMemTagVariedPlayEvent);
            return event != nullptr ? event->Construct(engine, wave, data, reference) : nullptr;
        }
        case kStop: {
            auto* event = Allocate<StopEvent>(kMemTagStopEvent);
            return event != nullptr ? event->Construct(engine, wave, data, reference) : nullptr;
        }
        case kPitch:
        case kPitchRepeated: {
            auto* event = Allocate<PitchEvent>(kMemTagPitchEvent);
            RepeatData* repeats = data->Type() == kPitchRepeated ? RepeatsAt(data, 0x16) : nullptr;
            return event != nullptr ? event->Construct(engine, wave, data, reference, repeats) : nullptr;
        }
        case kVolume:
        case kVolumeRepeated: {
            auto* event = Allocate<VolumeEvent>(kMemTagVolumeEvent);
            RepeatData* repeats = data->Type() == kVolumeRepeated ? RepeatsAt(data, 0x16) : nullptr;
            return event != nullptr ? event->Construct(engine, wave, data, reference, repeats) : nullptr;
        }
        case kSetVariable:
        case kSetVariableRepeated: {
            auto* event = Allocate<SetVariableEvent>(kMemTagVariableEvent);
            RepeatData* repeats = data->Type() == kSetVariableRepeated ? RepeatsAt(data, 0x12) : nullptr;
            return event != nullptr ? event->Construct(engine, wave, data, reference, repeats) : nullptr;
        }
        case kMarker:
        case kMarkerRepeated: {
            auto* event = Allocate<ScheduledMarker>(kMemTagMarkerEvent);
            RepeatData* repeats = data->Type() == kMarkerRepeated ? RepeatsAt(data, 0x0B) : nullptr;
            return event != nullptr ? event->Construct(engine, wave, data, kMarkerForGame, reference, repeats, false, nullptr)
                                    : nullptr;
        }
        case kNextWave:
        case kNextWaveWithEvents: {
            auto* event = Allocate<NextWaveEvent>(kMemTagNextWaveEvent);
            const int32_t hasEventOffset = data->Type() == kNextWaveWithEvents ? 1 : 0;
            return event != nullptr ? event->Construct(engine, wave, data, reference, hasEventOffset) : nullptr;
        }
        case kInstant: {
            auto* event = Allocate<InstantEvent>(kMemTagInstantEvent);
            return event != nullptr ? event->Construct(engine, wave, data, reference) : nullptr;
        }
        case kEmpty: {
            auto* event = Allocate<EmptyEvent>(kMemTagEmptyEvent);
            return event != nullptr ? event->Construct(engine, wave, data, reference) : nullptr;
        }
        case kPlayCue: {
            auto* event = Allocate<CueEvent>(kMemTagCueEvent);
            return event != nullptr ? event->Construct(engine, wave, data, reference) : nullptr;
        }
        default:
            return nullptr;
    }
}

}  // namespace

/** NextWaveEvent::Construct @ 0x8245A698 | size: 0x58 */
NextWaveEvent* NextWaveEvent::Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                                        int32_t hasEventOffset) {
    ConstructBase(engine, wave, data, reference, false);
    m_hasEventOffset = hasEventOffset;
    m_isUnconditional = 0;
    m_link.m_vtable = kVtableNextWaveEvent;
    return this;
}

/** NextWaveEvent::Delete @ 0x8245A6F0 | size: 0x68 */
NextWaveEvent* NextWaveEvent::Delete(uint32_t flags) {
    m_link.m_vtable = kVtableNextWaveEvent;
    DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagNextWaveEvent);
    }
    return this;
}

/** NextWaveEvent::Fire @ 0x8245A7A0 | size: 0x88 */
void NextWaveEvent::Fire() {
    ScheduledEvent::Fire();
    if (!IsConditionMet()) {
        return;
    }
    Track* track = m_pWave->m_pTrack;
    if (track->m_pNextWave == nullptr || track->m_pNextWave->m_state == 0) {
        track->m_pPendingEvent = this;
    }
    Finish();
    m_pWave->m_pTrack->SwitchToNextWave();
}

/**
 * Wave::CreateEvents @ 0x82459110 | size: 0x650
 * Creates and prepares every event of the list at the offset. An event names an earlier one by its number if its time
 * counts from that. Markers before startTime are left out.
 */
Result Wave::CreateEvents(uint32_t eventOffset, int32_t startTime) {
    SoundBank* bank = m_pTrack->m_pSound->m_pCue->m_pBank;
    SoundBank::EventIterator iterator = {eventOffset, 0, 0};
    m_state = kPlaybackPreparing;
    auto* data = CallSlot<EventData*>(bank, kSlotFirstEvent, &iterator);
    m_eventCount = iterator.m_eventCount;
    m_pEvents = static_cast<GuestPtr<ScheduledEvent>*>(
        XMemAlloc(iterator.m_eventCount * sizeof(GuestPtr<ScheduledEvent>), kMemTagGeneral));

    Result result = kOk;
    uint8_t created = 0;
    do {
        ScheduledEvent* reference = nullptr;
        if ((data->m_header & kEventFromWaveStart) == 0) {
            reference = m_pEvents[data->m_separator];
        }
        bool isPlayEvent;
        ScheduledEvent* event = CreateEvent(m_pEngine, this, data, reference, &isPlayEvent);
        if (event == nullptr) {
            result = kOutOfMemory;
            break;
        }
        if (isPlayEvent) {
            m_pPlayEvent = event;
        }
        if (event->m_pData->Type() == kEventMarker &&
            static_cast<int32_t>(event->m_pData->Offset() + event->m_time) < startTime) {
            CallSlot(event, kSlotEventDelete, 1u);
        } else {
            result = CallSlot<Result>(event, kSlotEventPrepare, startTime);
            if (result < 0) {
                CallSlot(event, kSlotEventDelete, 1u);
                break;
            }
            m_pEvents[created++] = event;
        }
        data = CallSlot<EventData*>(bank, kSlotNextEvent, &iterator);
    } while (data != nullptr);

    if (result >= 0) {
        m_eventCount = created;
        if (m_pPlayEvent == nullptr || CallSlot<int32_t>(m_pPlayEvent, kPlayEventIsPrepared) != 0) {
            m_state = kPlaybackPrepared;
        }
        return result;
    }
    while (created != 0) {
        --created;
        if (m_pEvents[created] != nullptr) {
            CallSlot(m_pEvents[created], kSlotEventDelete, 1u);
        }
    }
    m_eventCount = 0;
    if (m_pEvents != nullptr) {
        XMemFree(m_pEvents, kMemTagGeneral);
        m_pEvents = nullptr;
    }
    m_pPlayEvent = nullptr;
    return result;
}

}  // namespace xact
