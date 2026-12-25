/**
 * xact_parameter_event.cpp — XACT: the events of a wave that change something instead of playing
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from.
 *
 * Prepare gets the time at which a wave starts, in ms. An event that would have happened before is made up for: Prepare
 * applies what it had done until then.
 */
#include "xdk/xact/xact_parameter_event.hpp"

#include <cmath>

#include "xdk/xact/xact_volumes.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableEmptyEvent       = 0x8200560C;
constexpr uint32_t kVtableMarker           = 0x82005624;
constexpr uint32_t kVtableVolumeEvent      = 0x82005638;
constexpr uint32_t kVtablePitchEvent       = 0x82005650;
constexpr uint32_t kVtableSetVariableEvent = 0x82005664;
constexpr uint32_t kVtableStopEvent        = 0x82005790;
constexpr uint32_t kVtableRepeatingEvent   = 0x820057A4;

constexpr uint32_t kMemTagMarker           = 0x2084800B;
constexpr uint32_t kMemTagEmptyEvent       = 0x2084800F;
constexpr uint32_t kMemTagPitchEvent       = 0x20848010;
constexpr uint32_t kMemTagSetVariableEvent = 0x20848011;
constexpr uint32_t kMemTagVolumeEvent      = 0x20848012;
constexpr uint32_t kMemTagStopEvent        = 0x20848013;
constexpr uint32_t kMemTagRepeatingEvent   = 0x20848062;

constexpr uint32_t kSlotEventGetDuration        = 0x0C;
constexpr uint32_t kSlotEngineSetGlobalVariable = 0x3C;
constexpr uint32_t kSlotEngineGetGlobalVariable = 0x40;

// In EventData::m_header: each repeat gets a random delay, not only the first time.
constexpr uint32_t kEventDelaysRepeats = 0x80000000;

constexpr int32_t kRampUnitMs = 5;
constexpr float   kPercent = 100.0f;

Sound* SoundOf(const ScheduledEvent* event) {
    return event->m_pWave->m_pTrack->m_pSound;
}

/** The volume of the track in 1/100 dB; -96 dB for silence. */
float GetTrackLevel(const Track* track) {
    constexpr int32_t kSilence = -9600;
    constexpr double  kLevelsOfFactorTen = 2000.0;

    const float volume = track->m_volume;
    return static_cast<float>(volume <= 0.0f ? kSilence
                                             : static_cast<int32_t>(std::log10(volume) * kLevelsOfFactorTen));
}

/** The pitch of the track in 1/100 semitones. */
float GetTrackCents(const Track* track) {
    return static_cast<float>(static_cast<int16_t>(PitchToCents(track->m_pitch)));
}

}  // namespace

/**
 * Engine::ChangeValue @ 0x82448170 | size: 0x11C
 * `unit` is what counts as 1 when the value is scaled.
 */
void Engine::ChangeValue(float* value, const ValueChange* change, float unit) {
    float operand = 0.0f;
    switch (change->GetSource()) {
        case ValueChange::kVariable: {
            const uint16_t index = change->m_variable;
            CallSlot(this, kSlotEngineGetGlobalVariable, index, &operand);
            break;
        }
        case ValueChange::kConstant:
            operand = change->m_values[0];
            break;
        default:
            operand = RandomFloat(change->m_values[0], change->m_values[1]);
            break;
    }
    switch (change->GetOperation()) {
        case ValueChange::kReplace:
            *value = operand;
            break;
        case ValueChange::kAdd:
            *value += operand;
            break;
        case ValueChange::kSubtract:
            *value -= operand;
            break;
        default: {
            const float inverse = 1.0f / unit;
            *value *= inverse;
            *value = inverse * operand * *value * unit;
            break;
        }
    }
}

// ── RepeatingEvent ──────────────────────────────────────────────────────────

/** RepeatingEvent::ConstructRepeating @ 0x8245F998 | size: 0x70 */
void RepeatingEvent::ConstructRepeating(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                                        RepeatData* repeats, bool isInWaveList) {
    ConstructBase(engine, wave, data, reference, isInWaveList);
    m_link.m_vtable = kVtableRepeatingEvent;
    m_repeatIndex = 0;
    m_pRepeats = repeats;
    m_repeatsLeft = repeats != nullptr ? static_cast<uint16_t>(repeats->m_count) : 0;
}

/** RepeatingEvent::DestroyRepeating @ 0x8245FA08 | size: 0x10 */
void RepeatingEvent::DestroyRepeating() {
    m_link.m_vtable = kVtableRepeatingEvent;
    DestroyBase();
}

/** RepeatingEvent::Delete @ 0x8245FA50 | size: 0x64 */
RepeatingEvent* RepeatingEvent::Delete(uint32_t flags) {
    m_link.m_vtable = kVtableRepeatingEvent;
    DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagRepeatingEvent);
    }
    return this;
}

/** RepeatingEvent::Fire @ 0x8245FA18 | size: 0x38 */
void RepeatingEvent::Fire() {
    ScheduledEvent::Fire();
    ++m_repeatIndex;
}

/** RepeatingEvent::Repeat @ 0x8245FAB8 | size: 0xB0 — orders the next one. */
void RepeatingEvent::Repeat() {
    if (m_repeatsLeft != kRepeatForever) {
        --m_repeatsLeft;
    }
    m_time += m_pRepeats->m_interval;
    if ((m_pData->m_header & kEventDelaysRepeats) != 0 && m_pData->m_randomDelay != 0) {
        m_time += static_cast<int32_t>(m_pEngine->RandomUnsigned(0, m_pData->m_randomDelay));
    }
    m_pWave->m_activeEvents++;
    SoundOf(this)->AddScheduled(this);
}

/** RepeatingEvent::Prepare @ 0x8245FB68 | size: 0xD4 */
Result RepeatingEvent::Prepare(int32_t time) {
    const int32_t duration = CallSlot<int32_t>(this, kSlotEventGetDuration);
    const auto offset = static_cast<int32_t>(m_pData->Offset());
    if (time > 0 && m_repeatsLeft != 0 && offset < time && offset + duration >= time) {
        const auto passed = static_cast<uint16_t>((time - offset) / m_pRepeats->m_interval);
        if (m_repeatsLeft != kRepeatForever) {
            m_repeatsLeft = static_cast<uint16_t>(m_pRepeats->m_count - passed);
        }
        m_repeatIndex = passed;
        time -= m_pRepeats->m_interval * passed;
    }
    m_startTime = time;
    return kOk;
}

/** RepeatingEvent::GetDuration @ 0x8245DBC8 | size: 0x28 */
int32_t RepeatingEvent::GetDuration() {
    return m_repeatsLeft != 0 ? m_pRepeats->m_interval * m_pRepeats->m_count : 0;
}

// ── Ramp ────────────────────────────────────────────────────────────────────

/** Ramp::Start @ 0x8245FC40 | size: 0x3C */
void Ramp::Start(const RampData* data) {
    m_pData = data;
    m_value = data->m_start;
    m_slope = data->m_slope;
    m_stepsLeft = static_cast<uint16_t>(data->m_duration * 3 >> 4);
}

/** Ramp::Step @ 0x8245FC80 | size: 0x54 */
int32_t Ramp::Step() {
    if (m_stepsLeft == 0) {
        return 0;
    }
    const float slope = m_slope;
    m_value += slope;
    --m_stepsLeft;
    m_slope = m_pData->m_slopeChange + slope;
    return 1;
}

// ── ParameterEvent ──────────────────────────────────────────────────────────

/** ParameterEvent::GetDuration @ 0x8245E538 | size: 0x50 */
int32_t ParameterEvent::GetDuration() {
    if ((Data().m_flags & kParameterRamps) != 0) {
        return m_ramp.m_pData->m_duration * kRampUnitMs;
    }
    return m_repeatsLeft != 0 ? m_pRepeats->m_interval * m_pRepeats->m_count : 0;
}

/** Part of Fire: gives the value of the ramp and orders the next step. Whether it was the last one. */
inline bool ParameterEvent::AdvanceRamp(float* value) {
    *value = m_ramp.m_value;
    if (m_ramp.Step() == 0) {
        return true;
    }
    m_time = m_pEngine->m_time - static_cast<int32_t>(m_startTime) + 1;
    m_startTime = 0;
    m_pWave->m_activeEvents++;
    SoundOf(this)->AddScheduled(this);
    return false;
}

/** The end of Fire. */
inline void ParameterEvent::EndFire(bool isFinished) {
    if (m_repeatsLeft != 0) {
        Repeat();
    } else if (isFinished) {
        Finish();
    }
}

/** Part of Prepare: whether the event has begun at `time` and goes on. */
inline bool ParameterEvent::IsActiveAt(int32_t time, bool includesStart) {
    const auto offset = static_cast<int32_t>(m_pData->Offset());
    const int32_t duration = CallSlot<int32_t>(this, kSlotEventGetDuration);
    return (includesStart ? offset <= time : offset < time) && duration + offset >= time;
}

/** Part of Prepare: how often the event has happened until `time`. */
inline uint16_t ParameterEvent::PrepareRepeats(int32_t time, Result* result) {
    const uint16_t repeatsLeft = m_repeatsLeft;
    if (repeatsLeft == 0) {
        return 1;
    }
    *result = RepeatingEvent::Prepare(time);
    if (m_pRepeats->m_count != kRepeatForever) {
        return static_cast<uint16_t>(repeatsLeft - m_repeatsLeft);
    }
    return static_cast<uint16_t>((time - static_cast<int32_t>(m_pData->Offset())) / m_pRepeats->m_interval);
}

// ── VolumeEvent ─────────────────────────────────────────────────────────────

/** VolumeEvent::Construct @ 0x8245DD88 | size: 0x58 */
VolumeEvent* VolumeEvent::Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                                    RepeatData* repeats) {
    ConstructRepeating(engine, wave, data, reference, repeats, false);
    m_link.m_vtable = kVtableVolumeEvent;
    m_ramp.Start(&reinterpret_cast<const ParameterEventData*>(data)->m_ramp);
    return this;
}

/** VolumeEvent::Delete @ 0x8245DDE0 | size: 0x70 */
VolumeEvent* VolumeEvent::Delete(uint32_t flags) {
    m_link.m_vtable = kVtableVolumeEvent;
    DestroyRepeating();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagVolumeEvent);
    }
    return this;
}

/** VolumeEvent::Fire @ 0x8245DE50 | size: 0x1B0 */
void VolumeEvent::Fire() {
    ScheduledEvent::Fire();
    bool isFinished = true;
    float level;
    if ((Data().m_flags & kParameterRamps) != 0) {
        isFinished = AdvanceRamp(&level);
    } else {
        level = GetTrackLevel(m_pWave->m_pTrack);
        m_pEngine->ChangeValue(&level, &Data().m_change, kPercent);
    }
    m_pWave->m_pTrack->SetVolume(LevelToFactor(level));
    EndFire(isFinished);
}

/** VolumeEvent::Prepare @ 0x8245E000 | size: 0x28C */
Result VolumeEvent::Prepare(int32_t time) {
    Result result = kOk;
    int32_t startTime = time;
    if (IsActiveAt(time, false)) {
        const uint16_t count = PrepareRepeats(time, &result);
        if ((Data().m_flags & kParameterRamps) != 0) {
            const uint32_t steps = static_cast<uint32_t>(time - static_cast<int32_t>(m_pData->Offset())) / kRampUnitMs;
            for (uint32_t i = 0; i < steps; ++i) {
                const float level = m_ramp.m_value;
                m_ramp.Step();
                m_pWave->m_pTrack->SetVolume(LevelToFactor(level));
            }
            startTime = static_cast<int32_t>(steps) * kRampUnitMs;
        } else {
            float level = GetTrackLevel(m_pWave->m_pTrack);
            for (uint16_t i = 0; i < count; ++i) {
                m_pEngine->ChangeValue(&level, &Data().m_change, 1.0f);
            }
            m_pWave->m_pTrack->SetVolume(LevelToFactor(level));
        }
    }
    m_startTime = startTime;
    return result;
}

// ── PitchEvent ──────────────────────────────────────────────────────────────

/** PitchEvent::Construct @ 0x8245E290 | size: 0x58 */
PitchEvent* PitchEvent::Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                                  RepeatData* repeats) {
    ConstructRepeating(engine, wave, data, reference, repeats, false);
    m_link.m_vtable = kVtablePitchEvent;
    m_ramp.Start(&reinterpret_cast<const ParameterEventData*>(data)->m_ramp);
    return this;
}

/** PitchEvent::Delete @ 0x8245E2E8 | size: 0x70 */
PitchEvent* PitchEvent::Delete(uint32_t flags) {
    m_link.m_vtable = kVtablePitchEvent;
    DestroyRepeating();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagPitchEvent);
    }
    return this;
}

/** PitchEvent::Fire @ 0x8245E358 | size: 0x1DC */
void PitchEvent::Fire() {
    ScheduledEvent::Fire();
    bool isFinished = true;
    float cents;
    if ((Data().m_flags & kParameterRamps) != 0) {
        isFinished = AdvanceRamp(&cents);
    } else {
        cents = GetTrackCents(m_pWave->m_pTrack);
        m_pEngine->ChangeValue(&cents, &Data().m_change, kPercent);
    }
    m_pWave->m_pTrack->SetPitch(CentsToPitch(cents));
    EndFire(isFinished);
}

/** PitchEvent::Prepare @ 0x8245E588 | size: 0x274 — unlike the volume, a ramp counts from m_time here. */
Result PitchEvent::Prepare(int32_t time) {
    Result result = kOk;
    int32_t startTime = time;
    if (IsActiveAt(time, true)) {
        const uint16_t count = PrepareRepeats(time, &result);
        if ((Data().m_flags & kParameterRamps) != 0) {
            const uint32_t steps = static_cast<uint32_t>(time - m_time) / kRampUnitMs;
            for (uint32_t i = 0; i < steps; ++i) {
                const float cents = m_ramp.m_value;
                m_ramp.Step();
                m_pWave->m_pTrack->SetPitch(CentsToPitch(cents));
            }
            startTime = static_cast<int32_t>(steps) * kRampUnitMs;
        } else {
            float cents = GetTrackCents(m_pWave->m_pTrack);
            for (uint16_t i = 0; i < count; ++i) {
                m_pEngine->ChangeValue(&cents, &Data().m_change, 1.0f);
            }
            m_pWave->m_pTrack->SetPitch(CentsToPitch(cents));
        }
    }
    m_startTime = startTime;
    return result;
}

// ── SetVariableEvent ────────────────────────────────────────────────────────

/** SetVariableEvent::Construct @ 0x8245E800 | size: 0x48 */
SetVariableEvent* SetVariableEvent::Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                                              RepeatData* repeats) {
    ConstructRepeating(engine, wave, data, reference, repeats, false);
    m_link.m_vtable = kVtableSetVariableEvent;
    m_isLocal = 0;
    return this;
}

/** SetVariableEvent::Delete @ 0x8245E848 | size: 0x64 */
SetVariableEvent* SetVariableEvent::Delete(uint32_t flags) {
    m_link.m_vtable = kVtableSetVariableEvent;
    DestroyRepeating();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagSetVariableEvent);
    }
    return this;
}

inline void SetVariableEvent::GetVariable(float* value) {
    const uint16_t index = Data().m_variable;
    if (m_isLocal != 0) {
        CallSlot(SoundOf(this)->m_pCue, kSlotGetVariable, index, value);
    } else {
        CallSlot(m_pEngine, kSlotEngineGetGlobalVariable, index, value);
    }
}

inline void SetVariableEvent::SetVariable(float value) {
    const uint16_t index = Data().m_variable;
    if (m_isLocal != 0) {
        CallSlot(SoundOf(this)->m_pCue, kSlotSetVariable, index, value);
    } else {
        CallSlot(m_pEngine, kSlotEngineSetGlobalVariable, index, value);
    }
}

/** SetVariableEvent::Fire @ 0x8245E8B0 | size: 0x11C */
void SetVariableEvent::Fire() {
    ScheduledEvent::Fire();
    float value = 0.0f;
    GetVariable(&value);
    m_pEngine->ChangeValue(&value, &Data().m_change, 1.0f);
    SetVariable(value);
    if (m_repeatsLeft != 0) {
        Repeat();
    } else {
        Finish();
    }
}

/** SetVariableEvent::Prepare @ 0x8245E9D0 | size: 0x218 */
Result SetVariableEvent::Prepare(int32_t time) {
    const VariableData* variable = m_pEngine->GetVariableData(Data().m_variable);
    if (variable == nullptr) {
        return kInvalidVariable;
    }
    if ((variable->m_flags & kVariablePerCue) != 0) {
        m_isLocal = 1;
        return SoundOf(this)->m_pCue->GetOrCreateVariable(Data().m_variable, nullptr);
    }
    m_isLocal = 0;
    Result result = kOk;
    int32_t startTime = time;
    const auto offset = static_cast<int32_t>(m_pData->Offset());
    const int32_t duration = CallSlot<int32_t>(this, kSlotEventGetDuration);
    if (time >= offset && duration + offset >= time) {
        uint16_t repeats = 0;
        if (m_repeatsLeft != 0) {
            result = RepeatingEvent::Prepare(time);
            repeats = static_cast<uint16_t>((time - offset) / m_pRepeats->m_interval);
        }
        float value = 0.0f;
        GetVariable(&value);
        uint16_t i = 0;
        do {
            m_pEngine->ChangeValue(&value, &Data().m_change, 1.0f);
            ++i;
        } while (i <= repeats);
        SetVariable(value);
        startTime = time - offset;
    }
    m_startTime = startTime;
    return result;
}

// ── StopEvent ───────────────────────────────────────────────────────────────

/** StopEvent::Construct @ 0x8245F828 | size: 0x40 */
StopEvent* StopEvent::Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference) {
    ConstructBase(engine, wave, data, reference, false);
    m_link.m_vtable = kVtableStopEvent;
    return this;
}

/** StopEvent::Delete @ 0x8245F868 | size: 0x64 */
StopEvent* StopEvent::Delete(uint32_t flags) {
    m_link.m_vtable = kVtableStopEvent;
    DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagStopEvent);
    }
    return this;
}

/** StopEvent::Fire @ 0x8245F8D0 | size: 0xC4 — a wave without a curve for the release has no reason to go on. */
void StopEvent::Fire() {
    const uint8_t flags = reinterpret_cast<const StopEventData*>(m_pData.Get())->m_flags;
    int32_t immediate = (flags & kStopEventImmediate) != 0 ? 1 : 0;
    ScheduledEvent::Fire();
    if ((reinterpret_cast<const StopEventData*>(m_pData.Get())->m_flags & kStopEventWholeCue) != 0) {
        CallSlot(SoundOf(this)->m_pCue, kSlotStop, immediate);
    } else {
        if (immediate == 0 && !m_pWave->m_pTrack->HasReleaseVolumeRpc()) {
            immediate = 1;
        }
        m_pWave->Stop(immediate);
    }
    Finish();
}

// ── ScheduledMarker ─────────────────────────────────────────────────────────

/** ScheduledMarker::Construct @ 0x8245DAE8 | size: 0x68 */
ScheduledMarker* ScheduledMarker::Construct(Engine* engine, Wave* wave, EventData* data, int32_t kind,
                                            ScheduledEvent* reference, RepeatData* repeats, bool isInWaveList,
                                            WaveInstance* waveInstance) {
    ConstructRepeating(engine, wave, data, reference, repeats, isInWaveList);
    m_kind = kind;
    m_isWaitedFor = 0;
    m_link.m_vtable = kVtableMarker;
    m_pWaveInstance = waveInstance;
    return this;
}

/** ScheduledMarker::Destroy @ 0x8245DB50 | size: 0x10 */
void ScheduledMarker::Destroy() {
    m_link.m_vtable = kVtableMarker;
    DestroyRepeating();
}

/** ScheduledMarker::Delete @ 0x8245DB60 | size: 0x64 */
ScheduledMarker* ScheduledMarker::Delete(uint32_t flags) {
    m_link.m_vtable = kVtableMarker;
    DestroyRepeating();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagMarker);
    }
    return this;
}

/** ScheduledMarker::PostNotification @ 0x8245DBF0 | size: 0xD4 */
void ScheduledMarker::PostNotification(NotificationType type) {
    const Cue* const cue = SoundOf(this)->m_pCue;
    if (cue->m_pBank == nullptr) {
        return;
    }
    Notification notification = {};
    notification.m_type = type;
    notification.m_marker.m_cueIndex = cue->m_index;
    notification.m_marker.m_pBank = cue->m_pBank.m_address;
    notification.m_marker.m_pCue = ToGuest(cue);
    notification.m_marker.m_value = m_pData->m_marker;
    xact::PostNotification(m_pEngine, notification);
}

/** ScheduledMarker::Fire @ 0x8245DCC8 | size: 0xC0 */
void ScheduledMarker::Fire() {
    RepeatingEvent::Fire();
    if (m_kind == kNotify) {
        PostNotification(kNotifyMarker);
    } else if (m_kind == kNextWave) {
        m_pWaveInstance->m_flags |= kWaveNeedsNextWave;
    }
    if (m_isWaitedFor != 0) {
        m_isWaitedFor = 0;
        CallSlot(SoundOf(this)->m_pCue, kSlotOnMarkerReached, this);
    }
    if (m_repeatsLeft != 0) {
        Repeat();
    } else {
        Finish();
    }
}

// ── EmptyEvent ──────────────────────────────────────────────────────────────

/** EmptyEvent::Construct @ 0x8245DA40 | size: 0x40 */
EmptyEvent* EmptyEvent::Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference) {
    ConstructBase(engine, wave, data, reference, false);
    m_link.m_vtable = kVtableEmptyEvent;
    return this;
}

/** EmptyEvent::Delete @ 0x8245DA80 | size: 0x64 */
EmptyEvent* EmptyEvent::Delete(uint32_t flags) {
    m_link.m_vtable = kVtableEmptyEvent;
    DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagEmptyEvent);
    }
    return this;
}

}  // namespace xact
