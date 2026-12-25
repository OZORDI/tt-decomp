/**
 * xact_play_event.cpp — XACT: the events of a wave, and the one that plays it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from.
 */
#include <cmath>

#include "game/network/msg_xact_bank.hpp"
#include "xdk/xact/xact_volumes.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableListNode      = 0x82003DC8;
constexpr uint32_t kVtablePlayEventBase = 0x82005510;
constexpr uint32_t kVtablePlayEvent     = 0x82005590;

constexpr uint32_t kMemTagScheduledEvent = 0x2084805E;
constexpr uint32_t kMemTagPlayEvent      = 0x2084800D;
constexpr uint32_t kMemTagPlayEventBase = 0x20848063;

constexpr uint32_t kSlotEventSetScheduled = 0x10;
constexpr uint32_t kSlotBankPrepareWave   = 0x24;

// Virtual functions of a wave instance.
enum WaveInstanceSlot : uint32_t {
    kInstanceDelete       = 0x00,
    kInstancePrepare      = 0x04,
    kInstancePlay         = 0x08,
    kInstanceStop         = 0x0C,
    kInstanceIsBusy       = 0x14,
    kInstanceGetLoopEndMs = 0x1C,
    kInstanceGetDurationMs = 0x20,
    kInstancePause        = 0x24,
};

// In ScheduledEvent::m_flags.
constexpr uint8_t kEventInWaveList = 0x08;
constexpr uint8_t kEventHasVaried  = 0x10;
constexpr uint8_t kEventEndedEarly = 0x40;
constexpr uint8_t kEventFired      = 0x80;

constexpr Result kNoWaveBank = static_cast<Result>(0x8AC70013);
constexpr int32_t kEndless = 0x7FFFFFFF;

// What the data of an event that plays one wave has after EventData.
constexpr uint32_t kPlayDataWaveIndex = 0x07;
constexpr uint32_t kPlayDataWaveBank  = 0x09;
constexpr uint32_t kPlayDataLoopCount = 0x0A;

const uint8_t* DataOf(const ScheduledEvent* event) {
    return reinterpret_cast<const uint8_t*>(event->m_pData.Get());
}

WaveBank* BankOf(PlayEvent* event) {
    return event->m_pWave->m_pTrack->m_pSound->m_pCue->m_pBank->GetWaveBank(DataOf(event)[kPlayDataWaveBank]);
}

WaveInstance* InstanceOf(PlayEvent* event) {
    return CallSlot<WaveInstance*>(event, kPlayEventGetWaveInstance);
}

}  // namespace

/** PitchToCents @ 0x82452278 | size: 0x58 — a signed number, but the original gives back the 16 bits without the sign. */
uint16_t PitchToCents(float pitch) {
    if (pitch >= 2.0f) {
        return 2400;
    }
    if (pitch <= -2.0f) {
        return static_cast<uint16_t>(-2400);
    }
    return static_cast<uint16_t>(static_cast<int32_t>(pitch * 1200.0f));
}

// ── every event ─────────────────────────────────────────────────────────────

/** ScheduledEvent::DestroyBase @ 0x824522D0 | size: 0x10 */
void ScheduledEvent::DestroyBase() {
    m_link.m_vtable = kVtableListNode;
}

/** ScheduledEvent::Delete @ 0x82452770 | size: 0x50 */
ScheduledEvent* ScheduledEvent::Delete(uint32_t flags) {
    DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagScheduledEvent);
    }
    return this;
}

/** ScheduledEvent::Fire @ 0x824522E0 | size: 0x98 */
void ScheduledEvent::Fire() {
    if ((m_flags & kEventFired) == 0) {
        m_flags |= kEventFired;
        if ((m_flags & kEventInWaveList) == 0) {
            m_pWave->m_countedEvents++;
        }
    }
    CallSlot(this, kSlotEventSetScheduled, 0);
    if ((m_flags & kEventInWaveList) == 0) {
        m_pWave->m_activeEvents--;
    }
}

/** ScheduledEvent::Prepare @ 0x82452760 | size: 0x10 */
Result ScheduledEvent::Prepare(int32_t time) {
    m_startTime = time;
    return kOk;
}

/** ScheduledEvent::SetScheduled @ 0x82452740 | size: 0x20 */
void ScheduledEvent::SetScheduled(int32_t isScheduled) {
    m_flags = static_cast<uint8_t>((m_flags & ~kEventScheduled) | (isScheduled != 0 ? kEventScheduled : 0));
}

/** ScheduledEvent::Reset @ 0x82452250 | size: 0x28 — the event can happen again. */
void ScheduledEvent::Reset() {
    m_time = 0;
    m_earlyEndTime = 0;
    m_startTime = 0;
    m_endTime = 0;
    m_flags &= kEventInWaveList;
}

/** ScheduledEvent::Finish @ 0x82452378 | size: 0x88 */
void ScheduledEvent::Finish() {
    if ((m_flags & kEventInWaveList) != 0) {
        m_pWave->RemoveEventLink(this);
        return;
    }
    m_flags |= kEventEndedEarly;
    m_pWave->m_countedEvents--;
    m_earlyEndTime = static_cast<int32_t>(GetTickCount());
    m_pWave->StopWhenFinished();
}

/**
 * ScheduledEvent::Vary @ 0x82452400 | size: 0x2E8
 * Gives the track another pitch and volume, as the author of the bank allowed.
 */
void ScheduledEvent::Vary(const WaveVariation* variation) {
    constexpr float kPercentFactor = 0.01f;
    constexpr int32_t kMaxCents = 2400;
    constexpr int32_t kMaxLevel = 6400;  // 64 dB
    constexpr double kLevelsOfFactorTen = 2000.0;

    Track* track = m_pWave->m_pTrack;
    const uint8_t flags = variation->m_flags;
    if ((flags & kVaryPitch) != 0 && ((flags & kVaryPitchEachLoop) != 0 || (m_flags & kEventHasVaried) == 0)) {
        auto cents = static_cast<int16_t>(m_pEngine->Random(variation->m_minPitch, variation->m_maxPitch));
        switch (variation->PitchMode()) {
            case WaveVariation::kAdd:
                cents = static_cast<int16_t>(PitchToCents(track->m_pitch) + cents);
                break;
            case WaveVariation::kSubtract:
                cents = static_cast<int16_t>(PitchToCents(track->m_pitch) - cents);
                break;
            case WaveVariation::kPercent:
                cents = static_cast<int16_t>(static_cast<int32_t>(
                    static_cast<float>(static_cast<int16_t>(PitchToCents(track->m_pitch))) * static_cast<float>(cents) *
                    kPercentFactor));
                break;
            default:
                break;
        }
        float pitch;
        if (cents >= kMaxCents) {
            pitch = 2.0f;
        } else if (cents <= -kMaxCents) {
            pitch = -2.0f;
        } else {
            pitch = static_cast<float>(cents) * (1.0f / 1200.0f);
        }
        track->SetPitch(pitch);
    }
    if ((flags & kVaryVolume) != 0 && ((flags & kVaryVolumeEachLoop) != 0 || (m_flags & kEventHasVaried) == 0)) {
        int32_t level = kVolumeLevels[m_pEngine->Random(variation->m_minVolume, variation->m_maxVolume) & 0xFF];
        switch (variation->VolumeMode()) {
            case WaveVariation::kAdd:
                level -= static_cast<int32_t>(std::log10(track->m_volume) * -kLevelsOfFactorTen);
                break;
            case WaveVariation::kSubtract:
                level = -level - static_cast<int32_t>(std::log10(track->m_volume) * -kLevelsOfFactorTen);
                break;
            case WaveVariation::kPercent:
                level = static_cast<int32_t>(
                    static_cast<float>(static_cast<int32_t>(std::log10(track->m_volume) * kLevelsOfFactorTen)) *
                    static_cast<float>(level) * kPercentFactor);
                break;
            default:
                break;
        }
        if (level > kMaxLevel) {
            level = kMaxLevel;
        }
        track->SetVolume(static_cast<float>(std::pow(10.0, static_cast<double>(level) * 0.0005)));
    }
    m_flags |= kEventHasVaried;
}

/** Sound::OnWaveLooped @ 0x82454300 | size: 0x18 */
void Sound::OnWaveLooped() {
    CallSlot(m_pCue, kSlotOnSoundLooped, this);
}

// ── life of the event that plays ────────────────────────────────────────────

/** PlayEvent::Delete @ 0x8245D780 | size: 0x98 */
PlayEvent* PlayEvent::Delete(uint32_t flags) {
    m_link.m_vtable = kVtablePlayEvent;
    if (m_pWaveInstance != nullptr) {
        CallSlot(m_pWaveInstance, kInstanceDelete, 1u);
    }
    m_link.m_vtable = kVtablePlayEventBase;
    DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagPlayEvent);
    }
    return this;
}

/** PlayEvent::DeleteBase @ 0x8245D718 | size: 0x68 */
PlayEvent* PlayEvent::DeleteBase(uint32_t flags) {
    m_link.m_vtable = kVtablePlayEventBase;
    DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagPlayEventBase);
    }
    return this;
}

/** PlayEvent::Prepare @ 0x8245D818 | size: 0x148 — time is how far into the wave it starts. */
Result PlayEvent::Prepare(int32_t time) {
    WaveBank* bank = BankOf(this);
    if (bank == nullptr) {
        return kNoWaveBank;
    }
    if (bank->m_isPrepared == 0) {
        return kBankNotPrepared;
    }
    GuestPtr<WaveInstance> instance;
    Result result = CallSlot<Result>(bank, kSlotBankPrepareWave,
                                     ReadBigEndian<uint16_t>(DataOf(this) + kPlayDataWaveIndex), this, &instance);
    if (result < 0) {
        return result;
    }
    const uint8_t loopCount = CallSlot<uint8_t>(this, kPlayEventGetLoopCount);
    result = CallSlot<Result>(instance, kInstancePrepare, loopCount, 0, time);
    if (result >= 0) {
        CallSlot(this, kPlayEventSetWaveInstance, instance.Get());
        instance->m_link.InsertBefore(&bank->m_preparedWaves);
    } else if (instance != nullptr) {
        CallSlot(instance, kInstanceDelete, 1u);
    }
    return result;
}

/** PlayEvent::Fire @ 0x8245D460 | size: 0x80 */
void PlayEvent::Fire() {
    ScheduledEvent::Fire();
    if (InstanceOf(this) != nullptr) {
        CallSlot(InstanceOf(this), kInstancePlay, 0, 0);
    }
    m_startTick = static_cast<int32_t>(GetTickCount());
}

/** PlayEvent::Stop @ 0x8245D4E0 | size: 0xA0 */
Result PlayEvent::Stop(int32_t immediate) {
    if (immediate == 0) {
        m_releaseTick = static_cast<int32_t>(GetTickCount());
    }
    if (InstanceOf(this) == nullptr) {
        return kOk;
    }
    return CallSlot<Result>(InstanceOf(this), kInstanceStop, immediate == 0 ? 1u : 0u, 0, 0);
}

/** PlayEvent::Pause @ 0x8245D308 | size: 0x80 */
Result PlayEvent::Pause(int32_t isPaused) {
    return InstanceOf(this) != nullptr ? CallSlot<Result>(InstanceOf(this), kInstancePause, isPaused) : kOk;
}

/** PlayEvent::OnWaveLooped @ 0x8245D630 | size: 0x58 */
void PlayEvent::OnWaveLooped() {
    CallSlot(this, kPlayEventVary);
    if (m_notifyOnLoop != 0) {
        m_pWave->m_pTrack->m_pSound->OnWaveLooped();
    }
}

/** PlayEvent::GetVariation @ 0x8245DA10 | size: 0x30 */
const WaveVariation* PlayEvent::GetVariation() {
    switch (m_pData->Type()) {
        case 4:
            return reinterpret_cast<const WaveVariation*>(DataOf(this) + 0x0B);
        case 5:
            return reinterpret_cast<const WaveVariation*>(DataOf(this) + 0x0F);
        default:
            return nullptr;
    }
}

/** PlayEvent::Vary @ 0x8245D388 | size: 0x50 */
void PlayEvent::Vary() {
    const auto* variation = CallSlot<const WaveVariation*>(this, kPlayEventGetVariation);
    if (variation != nullptr) {
        ScheduledEvent::Vary(variation);
    }
}

/** PlayEvent::ChooseNextWave @ 0x8245D3D8 | size: 0x10 — an event with only one wave has none. */
Result PlayEvent::ChooseNextWave(uint16_t*, uint8_t*) {
    return kNoNextWave;
}

// ── state ───────────────────────────────────────────────────────────────────

/** PlayEvent::SetScheduled @ 0x8245D5F0 | size: 0x40 */
void PlayEvent::SetScheduled(int32_t isScheduled) {
    ScheduledEvent::SetScheduled(isScheduled);
    m_flags = static_cast<uint8_t>((m_flags & ~kEventEndedEarly) |
                                   (m_pWaveInstance->m_hasData == 0 ? kEventEndedEarly : 0));
}

/** PlayEvent::GetDuration @ 0x8245D960 | size: 0xB0 — in ms with all loops. */
int32_t PlayEvent::GetDuration() {
    WaveBank* bank = BankOf(this);
    if (bank == nullptr) {
        return 0;
    }
    if (DataOf(this)[kPlayDataLoopCount] == 0xFF) {
        return kEndless;
    }
    int32_t totalMs;
    int32_t loopMs;
    if (bank->GetWaveDuration(ReadBigEndian<uint16_t>(DataOf(this) + kPlayDataWaveIndex), &totalMs, &loopMs) < 0) {
        return 0;
    }
    return DataOf(this)[kPlayDataLoopCount] * loopMs + totalMs;
}

/** PlayEvent::IsPrepared @ 0x8245F040 | size: 0x68 */
int32_t PlayEvent::IsPrepared() {
    return InstanceOf(this) != nullptr && InstanceOf(this)->m_state >= kWavePrepared ? 1 : 0;
}

/** PlayEvent::HasStarted @ 0x8245F0A8 | size: 0x88 */
int32_t PlayEvent::HasStarted() {
    return InstanceOf(this) != nullptr && InstanceOf(this)->m_state >= kWavePlaying &&
           InstanceOf(this)->m_state <= kWaveStopped ? 1 : 0;
}

/** PlayEvent::GetTimeToLoopEnd @ 0x8245D688 | size: 0x90 — in ms; after the first loop, to the end of the wave. */
int32_t PlayEvent::GetTimeToLoopEnd() {
    const auto now = static_cast<int32_t>(GetTickCount());
    const int32_t loopEnd = m_time + CallSlot<int32_t>(InstanceOf(this), kInstanceGetLoopEndMs);
    if (loopEnd >= now) {
        return loopEnd - now;
    }
    return m_time - now + CallSlot<int32_t>(InstanceOf(this), kInstanceGetDurationMs);
}

/** PlayEvent::IsBusy @ 0x8245EED0 | size: 0x80 */
int32_t PlayEvent::IsBusy() {
    return InstanceOf(this) != nullptr ? CallSlot<int32_t>(InstanceOf(this), kInstanceIsBusy) : 0;
}

/** PlayEvent::GetLoopCount @ 0x8245D458 | size: 0x8 */
uint8_t PlayEvent::GetLoopCount() {
    return m_loopCount;
}

/** PlayEvent::GetWaveBank @ 0x8245D580 | size: 0x70 */
WaveBank* PlayEvent::GetWaveBank() {
    return InstanceOf(this) != nullptr ? InstanceOf(this)->m_pBank.Get() : nullptr;
}

/** PlayEvent::GetWaveInstance @ 0x820F0730 | size: 0x8 */
WaveInstance* PlayEvent::GetWaveInstance() {
    return m_pWaveInstance;
}

/** PlayEvent::SetWaveInstance @ 0x824834A0 | size: 0x8 */
void PlayEvent::SetWaveInstance(WaveInstance* instance) {
    m_pWaveInstance = instance;
}

/** PlayEvent::ForgetWaveInstance @ 0x8245F4F8 | size: 0x18 */
void PlayEvent::ForgetWaveInstance() {
    CallSlot(this, kPlayEventSetWaveInstance, static_cast<WaveInstance*>(nullptr));
}

/** PlayEvent::SetNotifyOnLoop @ 0x82488828 | size: 0x8 */
void PlayEvent::SetNotifyOnLoop(int32_t notifyOnLoop) {
    m_notifyOnLoop = notifyOnLoop;
}

/** PlayEvent::GetStartTick @ 0x82483350 | size: 0x8 */
int32_t PlayEvent::GetStartTick() {
    return m_startTick;
}

/** PlayEvent::GetReleaseTick @ 0x8248DBC8 | size: 0x8 */
int32_t PlayEvent::GetReleaseTick() {
    return m_releaseTick;
}

// ── settings that go to the voice ───────────────────────────────────────────

/** PlayEvent::SetVolume @ 0x8245D030 | size: 0x68 */
void PlayEvent::SetVolume(float volume) {
    if (InstanceOf(this) != nullptr) {
        InstanceOf(this)->SetVolume(volume);
    }
}

/** PlayEvent::SetReverbSend @ 0x8245D098 | size: 0x68 */
void PlayEvent::SetReverbSend(float volume) {
    if (InstanceOf(this) != nullptr) {
        InstanceOf(this)->SetReverbSend(volume);
    }
}

/** PlayEvent::SetPitch @ 0x8245D100 | size: 0x68 */
void PlayEvent::SetPitch(float pitch) {
    if (InstanceOf(this) != nullptr) {
        InstanceOf(this)->SetPitch(pitch);
    }
}

/** PlayEvent::SetChannelMatrix @ 0x8245D168 | size: 0x68 */
void PlayEvent::SetChannelMatrix(ChannelMatrix* matrix) {
    if (InstanceOf(this) != nullptr) {
        InstanceOf(this)->SetChannelMatrix(matrix);
    }
}

/** PlayEvent::UpdateChannelMatrix @ 0x8245D1D0 | size: 0x68 */
void PlayEvent::UpdateChannelMatrix(ChannelMatrix* matrix) {
    if (InstanceOf(this) != nullptr) {
        InstanceOf(this)->UpdateChannelMatrix(matrix);
    }
}

/** PlayEvent::SetChannelMap @ 0x8245D238 | size: 0x68 */
void PlayEvent::SetChannelMap(ChannelVolumes* map) {
    if (InstanceOf(this) != nullptr) {
        InstanceOf(this)->SetChannelMap(map);
    }
}

/** PlayEvent::SetChannelVolumes @ 0x8245D2A0 | size: 0x68 */
void PlayEvent::SetChannelVolumes(ChannelVolumes* volumes) {
    if (InstanceOf(this) != nullptr) {
        InstanceOf(this)->SetChannelVolumes(volumes);
    }
}

}  // namespace xact
