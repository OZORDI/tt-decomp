/**
 * xact_varied_play_event.hpp — XACT: the event that plays one of several waves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from.
 */
#pragma once

#include "game/network/msg_xact_bank.hpp"
#include "xdk/xact/xact_parameter_event.hpp"

namespace xact {

#pragma pack(push, 1)
// The marker that a varied event makes for itself.
struct NextWaveMarkerData {
    BigEndian<uint32_t> m_header;       // +0x00
    BigEndian<uint16_t> m_randomDelay;  // +0x04
    uint8_t             m_separator;    // +0x06
    BigEndian<uint32_t> m_marker;       // +0x07
};
#pragma pack(pop)

// Chooses a wave when it is prepared and, if the bank asks for it, another one for every loop. Most of its table holds
// the functions of PlayEvent, which reach the wave instance with kPlayEventGetWaveInstance.
struct VariedPlayEvent : ScheduledEvent {
    int32_t                m_notifyOnLoop;    // +0x30
    VariationSelector      m_selector;        // +0x34
    uint8_t                m_loopCount;       // +0x44
    GuestPtr<WaveInstance> m_pWaveInstance;   // +0x48
    NextWaveMarkerData     m_nextWaveData;    // +0x4C
    int32_t                m_startTick;       // +0x58
    int32_t                m_releaseTick;     // +0x5C
    int32_t                m_waveStartTick;   // +0x60
    ScheduledMarker        m_nextWaveMarker;  // +0x64  tells the wave instance that it is time to prepare the next wave
    WaveEventLink          m_nextWaveLink;    // +0xAC

    VariedPlayEvent* Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference);  // @ 0x8245F420
    void Destroy();                                          // @ 0x8245F540

    // Virtual functions, with their places in the table at 0x82005710.
    VariedPlayEvent* Delete(uint32_t flags);                 // [0]  @ 0x8245F7D0
    void Fire();                                             // [1]  @ 0x8245EFC0
    Result Prepare(int32_t time);                            // [2]  @ 0x8245F5E8
    int32_t GetDuration();                                   // [3]  @ 0x8245F130
    int32_t GetTimeToLoopEnd();                              // [10] @ 0x8245F368
    uint8_t GetLoopCount();                                  // [12] @ 0x8245F4F0
    WaveInstance* GetWaveInstance();                         // [14] @ 0x824834D8
    Result Stop(int32_t immediate);                          // [15] @ 0x8245F1E8
    Result Pause(int32_t isPaused);                          // [21] @ 0x8245EF50
    const WaveVariation* GetVariation();                     // [22] @ 0x8245F520
    void BeforeNextWave();                                   // [24] @ 0x8245F288
    void SetWaveInstance(WaveInstance* instance);            // [25] @ 0x824834B8
    Result ChooseNextWave(uint16_t* index, uint8_t* bank);   // [26] @ 0x8245F038
    int32_t GetStartTick();                                  // [27] @ 0x8245F510
    int32_t GetReleaseTick();                                // [28] @ 0x8245F518
    void ContinueWith(WaveInstance* instance);               // [31] @ 0x8245F3C8
};
static_assert(sizeof(VariedPlayEvent) == 0xBC, "VariedPlayEvent is overlaid on guest memory");

WaveEventLink* DeleteWaveEventLink(WaveEventLink* link, uint32_t flags);  // table 0x8200570C [0] @ 0x8245F760

}  // namespace xact
