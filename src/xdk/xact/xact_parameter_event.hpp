/**
 * xact_parameter_event.hpp — XACT: the events of a wave that change something instead of playing
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from. RepeatingEvent and ScheduledMarker are in
 * msg_xact_cue.hpp.
 */
#pragma once

#include "game/network/msg_xact_bank.hpp"

namespace xact {

// ── data in the sound bank ──────────────────────────────────────────────────

#pragma pack(push, 1)
// A value that moves by itself.
struct RampData {
    BigEndian<float>    m_start;        // +0x00
    BigEndian<float>    m_slope;        // +0x04  added in each step
    BigEndian<float>    m_slopeChange;  // +0x08  added to the slope in each step
    BigEndian<uint16_t> m_duration;     // +0x0C  in units of 5 ms
};

// Types 7 and 8, with repeats 0x10 and 0x11: volume or pitch. Follows the common part of EventData.
struct ParameterEventData {
    uint8_t m_event[7];
    uint8_t m_flags;  // +0x07  see kParameterRamps
    union {
        RampData    m_ramp;
        ValueChange m_change;
    };                // +0x08
    RepeatData m_repeats;  // +0x16  only in the types with repeats
};
static_assert(offsetof(ParameterEventData, m_repeats) == 0x16, "ParameterEventData is read from sound bank files");
constexpr uint8_t kParameterRamps = 0x01;

// Types 0xD and 0xF: a variable.
struct VariableEventData {
    uint8_t             m_event[7];
    BigEndian<uint16_t> m_variable;  // +0x07
    ValueChange         m_change;    // +0x09
    RepeatData          m_repeats;   // +0x12  only in the types with repeats
};
static_assert(offsetof(VariableEventData, m_repeats) == 0x12, "VariableEventData is read from sound bank files");

// Type 0.
struct StopEventData {
    uint8_t m_event[7];
    uint8_t m_flags;  // +0x07  see kStop*
};
constexpr uint8_t kStopEventImmediate = 0x01;
constexpr uint8_t kStopEventWholeCue  = 0x02;  // otherwise only the wave
#pragma pack(pop)

// ── events ──────────────────────────────────────────────────────────────────

struct Ramp {
    GuestPtr<const RampData> m_pData;      // +0x00
    float                    m_value;      // +0x04
    float                    m_slope;      // +0x08
    uint16_t                 m_stepsLeft;  // +0x0C

    void Start(const RampData* data);  // @ 0x8245FC40
    int32_t Step();                    // @ 0x8245FC80, 0 at the end
};
static_assert(sizeof(Ramp) == 0x10, "Ramp is overlaid on guest memory");

// Base class of the volume and the pitch event.
struct ParameterEvent : RepeatingEvent {
    Ramp m_ramp;  // +0x3C

    int32_t GetDuration();  // [3] of both tables @ 0x8245E538

protected:
    const ParameterEventData& Data() const { return *reinterpret_cast<const ParameterEventData*>(m_pData.Get()); }
    bool AdvanceRamp(float* value);
    void EndFire(bool isFinished);
    bool IsActiveAt(int32_t time, bool includesStart);
    uint16_t PrepareRepeats(int32_t time, Result* result);
};

// Changes the volume of the track, in 1/100 dB. Table at 0x82005638.
struct VolumeEvent : ParameterEvent {
    VolumeEvent* Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                           RepeatData* repeats);  // @ 0x8245DD88
    VolumeEvent* Delete(uint32_t flags);          // [0] @ 0x8245DDE0
    void Fire();                                  // [1] @ 0x8245DE50
    Result Prepare(int32_t time);                 // [2] @ 0x8245E000
};
static_assert(sizeof(VolumeEvent) == 0x4C, "VolumeEvent is overlaid on guest memory");

// Changes the pitch of the track, in 1/100 semitones. Table at 0x82005650.
struct PitchEvent : ParameterEvent {
    PitchEvent* Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                          RepeatData* repeats);  // @ 0x8245E290
    PitchEvent* Delete(uint32_t flags);          // [0] @ 0x8245E2E8
    void Fire();                                 // [1] @ 0x8245E358
    Result Prepare(int32_t time);                // [2] @ 0x8245E588
};
static_assert(sizeof(PitchEvent) == 0x4C, "PitchEvent is overlaid on guest memory");

// Changes a variable of the cue or of the engine. Table at 0x82005664.
struct SetVariableEvent : RepeatingEvent {
    int32_t m_isLocal;  // +0x3C  a variable of the cue

    SetVariableEvent* Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                                RepeatData* repeats);  // @ 0x8245E800
    SetVariableEvent* Delete(uint32_t flags);          // [0] @ 0x8245E848
    void Fire();                                       // [1] @ 0x8245E8B0
    Result Prepare(int32_t time);                      // [2] @ 0x8245E9D0

private:
    const VariableEventData& Data() const { return *reinterpret_cast<const VariableEventData*>(m_pData.Get()); }
    void GetVariable(float* value);
    void SetVariable(float value);
};
static_assert(sizeof(SetVariableEvent) == 0x40, "SetVariableEvent is overlaid on guest memory");

// Stops the wave or the cue. Table at 0x82005790.
struct StopEvent : ScheduledEvent {
    StopEvent* Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference);  // @ 0x8245F828
    StopEvent* Delete(uint32_t flags);                                                             // [0] @ 0x8245F868
    void Fire();                                                                                   // [1] @ 0x8245F8D0
};
static_assert(sizeof(StopEvent) == 0x30, "StopEvent is overlaid on guest memory");

// Does nothing when its time has come, and does not end either: the wave goes on until it is stopped. Table at 0x8200560C.
struct EmptyEvent : ScheduledEvent {
    EmptyEvent* Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference);  // @ 0x8245DA40
    EmptyEvent* Delete(uint32_t flags);                                                             // [0] @ 0x8245DA80
};
static_assert(sizeof(EmptyEvent) == 0x30, "EmptyEvent is overlaid on guest memory");

}  // namespace xact
