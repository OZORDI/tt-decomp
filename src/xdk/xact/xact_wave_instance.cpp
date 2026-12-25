/**
 * xact_wave_instance.cpp — XACT: one wave being played, and the kind that lies in memory
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from.
 */
#include "xdk/xact/xact_voice.hpp"

#include <cstring>

namespace xact {
namespace {

constexpr uint32_t kVtableListNode             = 0x82003DC8;
constexpr uint32_t kVtableWaveInstance         = 0x82003E2C;
constexpr uint32_t kVtableWaveInstanceObserver = 0x82003E28;
constexpr uint32_t kVtableMemoryWaveInstance   = 0x820054C0;

constexpr uint32_t kMemTagMemoryWaveInstance = 0x2084801A;
constexpr uint32_t kMemTagWaveInstanceBase   = 0x20848066;

constexpr uint32_t kSlotDelete              = 0x00;  // the first function of every list node
constexpr uint32_t kSlotInstancePrepare     = 0x04;
constexpr uint32_t kSlotInstancePlay        = 0x08;
constexpr uint32_t kSlotObservableDetach    = 0x04;
constexpr uint32_t kSlotBankPrepareWave     = 0x24;

constexpr uint8_t kLoopForever = 0xFF;

// Clears a flag that an interrupt sets, and says whether it was set.
bool TakeFlag(int32_t* flag) {
    int32_t expected = 1;
    return __atomic_compare_exchange_n(flag, &expected, 0, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED);
}

Sound* SoundOf(ScheduledEvent* event) {
    return event->m_pWave->m_pTrack->m_pSound;
}

// A part of WaveEntry::m_format.
uint32_t BytesPerSample(uint32_t format) { return (format & 0x80000000) != 0 ? 2 : 1; }
uint32_t SampleRate(uint32_t format) { return format >> 4 & 0x7FFFFFF; }
uint32_t ChannelCount(uint32_t format) { return format >> 1 & 7; }
bool     IsXma(uint32_t format) { return (format & 1) == kFormatXma; }

}  // namespace

// ── life ────────────────────────────────────────────────────────────────────

/** WaveInstanceBase::Detach @ 0x8244AE38 | size: 0xE0 — leaves the bank and gives back the voice. */
void WaveInstanceBase::Detach() {
    m_flags |= kWaveDetached;
    if (m_link.IsLinked()) {
        m_link.Unlink();
    }
    if (m_pNextWave != nullptr) {
        CallSlot(m_pNextWave, kSlotDelete, 1u);
    }
    if (m_pPlayEvent != nullptr) {
        CallSlot(m_pPlayEvent, kPlayEventForgetWaveInstance);
    }
    if (m_pVoice != nullptr) {
        CallSlot(m_pEngine->m_pRenderer, kRendererDeleteVoice, m_pVoice.Get());
    }
    CallSlot(&m_pBank->m_observable, kSlotObservableDetach, static_cast<void*>(&m_observer));
}

/** WaveInstanceBase::DestroyBase @ 0x8244AF18 | size: 0x60 */
void WaveInstanceBase::DestroyBase() {
    m_link.m_vtable = kVtableWaveInstance;
    m_observer = kVtableWaveInstanceObserver;
    if ((m_flags & kWaveDetached) == 0) {
        Detach();
    }
    m_link.m_vtable = kVtableListNode;
}

/** WaveInstanceBase::DeleteBase @ 0x8244AF78 | size: 0x90 */
WaveInstance* WaveInstanceBase::DeleteBase(uint32_t flags) {
    DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagWaveInstanceBase);
    }
    return static_cast<WaveInstance*>(this);
}

/** WaveInstanceObserver_OnBankDestroyed @ 0x8244AA30 | size: 0x28 */
void WaveInstanceObserver_OnBankDestroyed(void* observer, void* source) {
    CallSlot(source, kSlotObservableDetach, observer);
}

// ── state ───────────────────────────────────────────────────────────────────

/** WaveInstanceBase::PostNotification @ 0x8244A6C8 | size: 0x130 */
void WaveInstanceBase::PostNotification(NotificationType type) {
    Notification notification = {};
    notification.m_type = type;
    if (m_pBank == nullptr) {
        return;
    }
    Cue* cue = nullptr;
    SoundBank* soundBank = nullptr;
    uint16_t cueIndex = kInvalidIndex;
    if (m_pPlayEvent != nullptr) {
        cue = SoundOf(m_pPlayEvent)->m_pCue;
        soundBank = cue->m_pBank;
        if (soundBank == nullptr) {
            return;
        }
        cueIndex = cue->m_index;
    }
    notification.m_wave.m_pWaveBank = m_pBank.m_address;
    notification.m_wave.m_waveIndex = m_waveIndex;
    notification.m_wave.m_cueIndex = cueIndex;
    notification.m_wave.m_pSoundBank = ToGuest(soundBank);
    notification.m_wave.m_pCue = ToGuest(cue);
    xact::PostNotification(m_pEngine, notification);
}

/** WaveInstanceBase::SetState @ 0x8244AA58 | size: 0x90 — also tells the game when the wave starts and stops. */
void WaveInstanceBase::SetState(int32_t state) {
    if (state == kWavePlaying) {
        if (m_state < kWavePlaying) {
            m_state = kWavePlaying;
            PostNotification(kNotifyWavePlay);
        }
    } else if (state == kWaveStopped) {
        if (m_state >= kWavePlaying && m_state < kWaveStopped) {
            m_state = kWaveStopped;
            PostNotification(kNotifyWaveStop);
        }
    }
    m_state = state;
}

/**
 * WaveInstanceBase::UpdateBase @ 0x8244ACD8 | size: 0x160
 * Prepares the wave that follows, if each loop is a wave of its own.
 */
void WaveInstanceBase::UpdateBase() {
    if ((m_flags & kWaveNeedsNextWave) == 0) {
        return;
    }
    m_flags &= static_cast<uint8_t>(~kWaveNeedsNextWave);
    if (m_loopCount == 0) {
        return;
    }
    uint16_t waveIndex;
    uint8_t bankIndex;
    if (CallSlot<Result>(m_pPlayEvent, kPlayEventChooseNextWave, &waveIndex, &bankIndex) < 0) {
        return;
    }
    WaveBank* bank = SoundOf(m_pPlayEvent)->m_pCue->m_pBank->GetWaveBank(bankIndex);
    if (bank == nullptr) {
        return;
    }
    GuestPtr<ListNode> next;
    if (CallSlot<Result>(bank, kSlotBankPrepareWave, waveIndex, m_pPlayEvent.Get(), &next) < 0) {
        return;
    }
    const uint8_t loopsLeft = m_loopCount == kLoopForever ? m_loopCount : static_cast<uint8_t>(m_loopCount - 1);
    if (CallSlot<Result>(next, kSlotInstancePrepare, loopsLeft, loopsLeft != 0 ? 1 : 0, 0) >= 0) {
        m_pNextWave = next;
        next->InsertBefore(&bank->m_preparedWaves);
    } else if (next != nullptr) {
        CallSlot(next, kSlotDelete, 1u);
    }
}

/** WaveInstanceBase::CheckEnd @ 0x8244AAE8 | size: 0x1F0 — sees what the voice has reported since the last call. */
void WaveInstanceBase::CheckEnd() {
    if ((m_flags & kWaveDetached) != 0 || (m_flags & kWaveReleased) != 0) {
        return;
    }
    if (TakeFlag(&m_hasEnded)) {
        if (m_state == kWaveStopped) {
            return;
        }
        SetState(kWaveStopped);
        ListNode* next = m_pNextWave;
        if (next != nullptr) {
            m_pNextWave = nullptr;
            CallSlot(m_pPlayEvent, kPlayEventSetWaveInstance, next);
            m_pPlayEvent = nullptr;
            CallSlot(next, kSlotInstancePlay, 0, 0);
            ReleasePlayEvent();
            return;
        }
    } else {
        if (TakeFlag(&m_hasLooped) && m_pPlayEvent != nullptr) {
            CallSlot(m_pPlayEvent, kPlayEventOnWaveLooped);
        }
        if (m_pVoice == nullptr || (m_state != kWavePlaying && m_state != kWaveStopping)) {
            return;
        }
        int32_t isStopped;
        if (CallSlot<Result>(m_pVoice, kVoiceGetState, &isStopped) < 0 || isStopped == 0 ||
            (m_flags & kWavePaused) != 0) {
            return;
        }
        SetState(kWaveStopped);
    }
    if (m_pPlayEvent != nullptr) {
        m_pPlayEvent->Finish();
    } else {
        ReleasePlayEvent();
    }
}

/** WaveInstanceBase::Pause @ 0x8244A578 | size: 0xF8 */
Result WaveInstanceBase::Pause(int32_t isPaused) {
    if (isPaused == ((m_flags & kWavePaused) != 0 ? 1 : 0)) {
        return kOk;
    }
    m_flags = static_cast<uint8_t>((m_flags & ~kWavePaused) | (isPaused != 0 ? kWavePaused : 0));
    if (m_pVoice == nullptr) {
        return kOk;
    }
    if (isPaused != 0) {
        return CallSlot<Result>(m_pVoice, kVoiceStop, 1);
    }
    Result result = kOk;
    if ((m_flags & kWaveStarted) != 0) {
        result = CallSlot<Result>(m_pVoice, kVoiceStart);
        if (result >= 0 && (m_flags & kWaveStreamEnded) != 0) {
            result = CallSlot<Result>(m_pVoice, kVoiceEndStream);
        }
    }
    return result;
}

// ── settings of the voice ───────────────────────────────────────────────────

/** WaveInstanceBase::SetVolume @ 0x8244A3F0 | size: 0x20 */
void WaveInstanceBase::SetVolume(float volume) {
    if (m_pVoice != nullptr) {
        CallSlot(m_pVoice, kVoiceSetVolume, volume);
    }
}

/** WaveInstanceBase::SetReverbSend @ 0x8244A410 | size: 0x48 */
void WaveInstanceBase::SetReverbSend(float volume) {
    if (m_pVoice != nullptr) {
        CallSlot(m_pVoice, kVoiceSetReverbSend, static_cast<const float*>(&volume), 1);
    }
}

/** WaveInstanceBase::SetPitch @ 0x8244A458 | size: 0x20 */
void WaveInstanceBase::SetPitch(float pitch) {
    if (m_pVoice != nullptr) {
        CallSlot(m_pVoice, kVoiceSetPitch, pitch);
    }
}

/** WaveInstanceBase::SetChannelMatrix @ 0x8244A478 | size: 0x20 */
void WaveInstanceBase::SetChannelMatrix(ChannelMatrix* matrix) {
    if (m_pVoice != nullptr) {
        CallSlot(m_pVoice, kVoiceSetChannelMatrix, matrix);
    }
}

/** WaveInstanceBase::UpdateChannelMatrix @ 0x8244A498 | size: 0x20 */
void WaveInstanceBase::UpdateChannelMatrix(ChannelMatrix* matrix) {
    if (m_pVoice != nullptr) {
        CallSlot(m_pVoice, kVoiceUpdateChannelMatrix, matrix);
    }
}

/** WaveInstanceBase::SetChannelMap @ 0x8244A4B8 | size: 0x20 */
void WaveInstanceBase::SetChannelMap(ChannelVolumes* map) {
    if (m_pVoice != nullptr) {
        CallSlot(m_pVoice, kVoiceSetChannelMap, map);
    }
}

/** WaveInstanceBase::SetChannelVolumes @ 0x8244A4D8 | size: 0x20 */
void WaveInstanceBase::SetChannelVolumes(ChannelVolumes* volumes) {
    if (m_pVoice != nullptr) {
        CallSlot(m_pVoice, kVoiceSetChannelVolumes, volumes);
    }
}

// ── a wave in memory ────────────────────────────────────────────────────────

/** MemoryWaveInstance::Construct @ 0x8245B570 | size: 0x70 */
MemoryWaveInstance* MemoryWaveInstance::Construct(Engine* engine, WaveBank* bank, uint16_t waveIndex,
                                                  ScheduledEvent* playEvent) {
    ConstructBase(engine, bank, waveIndex, playEvent);
    m_link.m_vtable = kVtableMemoryWaveInstance;
    m_observer = kVtableWaveInstanceObserver;
    for (PacketContext& context : m_contexts) {
        context.m_pWaveInstance = nullptr;
        context.m_pState = nullptr;
        context.m_isLast = 0;
    }
    m_contexts[0].m_pWaveInstance = this;
    m_contexts[1].m_pWaveInstance = this;
    return this;
}

/** MemoryWaveInstance::Delete @ 0x8245B5E0 | size: 0x70 */
MemoryWaveInstance* MemoryWaveInstance::Delete(uint32_t flags) {
    m_link.m_vtable = kVtableMemoryWaveInstance;
    m_observer = kVtableWaveInstanceObserver;
    DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagMemoryWaveInstance);
    }
    return this;
}

/**
 * MemoryWaveInstance::Prepare @ 0x8245BA50 | size: 0x4F0
 *
 * Creates the voice and gives it the samples. startMs is a position in the wave as it is heard, loops included; only a PCM
 * wave can start there. If that is inside the loop, the rest of this pass is a packet of its own.
 */
Result MemoryWaveInstance::Prepare(uint8_t loopCount, int32_t choosesNextWave, uint32_t startMs) {
    m_hasData = 0;
    SetState(kWavePreparing);
    m_loopCount = loopCount;
    m_flags = static_cast<uint8_t>((m_flags & ~kWaveChoosesNextWave) |
                                   (choosesNextWave != 0 ? kWaveChoosesNextWave : 0));
    uint32_t format;
    m_pBank->GetWaveFormat(m_waveIndex, &format);
    int32_t isMusic = 0;
    if (m_pPlayEvent != nullptr) {
        isMusic = m_pEngine->IsBackgroundMusic(SoundOf(m_pPlayEvent)->m_pData->m_category);
    }
    WaveBuffer packet;
    std::memset(&packet, 0, kWavePacketSize);
    Result result = CallSlot<Result>(m_pBank, kSlotReadWaveData, m_waveIndex, &packet);
    if (result < 0) {
        return result;
    }

    const uint32_t data = packet.m_pData;
    const uint32_t byteCount = packet.m_byteCount;
    const uint32_t blockSize = ChannelCount(format) * BytesPerSample(format);
    uint32_t start = SampleRate(format) / 1000 * blockSize * startMs / blockSize * blockSize;
    uint32_t loopStart = packet.m_loops[0].m_start;
    uint32_t loopLength = packet.m_loops[0].m_length;
    uint32_t loopEnd = loopStart + loopLength;
    if (IsXma(format)) {  // positions in bits
        loopStart = packet.m_loops[0].m_start >> 3;
        loopEnd = packet.m_loops[0].m_length >> 3;
        loopLength = loopEnd - loopStart;
    }

    // Takes the loops that are over before the start from the count.
    uint32_t loops = 0;
    bool startsInLoop = false;
    if ((m_flags & kWaveChoosesNextWave) == 0) {
        loops = m_loopCount;
        const uint32_t loopsEnd = loops * loopLength + loopStart;
        if (loops == kLoopForever) {
            if (start > loopStart) {
                start = (start - loopStart) % loopLength + loopStart;
            }
        } else if (loops != 0) {
            if (start > loopStart && start < loopsEnd) {
                loops -= (start - loopStart) / loopLength;
                start = (start - loopStart) % loopLength + loopStart;
            } else if (start > loopsEnd) {
                start = loopEnd - loopsEnd + start;
                loops = 0;
            }
        }
        startsInLoop = loops != 0 && start > loopStart && start < loopEnd;
    }

    float reverbSend = 1.0f;
    SubmixVoice* reverb = nullptr;
    int32_t reverbCount = 0;
    if (m_pPlayEvent != nullptr && (SoundOf(m_pPlayEvent)->m_pData->m_flags & kSoundHasDsp) != 0) {
        reverbCount = 1;
        reverb = m_pEngine->m_pSettings->m_pEffect;
        reverbSend = SoundOf(m_pPlayEvent)->m_rpcReverbSend;
    }
    GuestPtr<Voice> voice = {};
    result = CallSlot<Result>(m_pEngine->m_pRenderer, kRendererCreateVoice, static_cast<const uint32_t*>(&format),
                              static_cast<uint8_t>(startsInLoop ? 2 : 1), isMusic, &reverb,
                              static_cast<const float*>(&reverbSend), reverbCount, &voice);
    if (result < 0) {
        return result;
    }
    SetVoice(voice);
    if (start >= byteCount) {
        return kInvalidArg;
    }

    int32_t isXma = 0;
    PacketContext* context = &m_contexts[0];
    if (IsXma(format)) {
        packet.m_loopCount = loops;
        isXma = 1;
    } else if (startsInLoop) {
        packet.m_pData = data + start;
        packet.m_byteCount = loopEnd - start;
        packet.m_loopCount = 0;
        packet.m_loops[0].m_start = 0;
        packet.m_loops[0].m_length = 0;
        context->m_isLast = 0;
        packet.m_pContext = ToGuest(context);
        result = CallSlot<Result>(m_pVoice, kVoiceSubmitBuffer, &packet, 0);
        if (result < 0) {
            return result;
        }
        packet.m_pData = data + loopStart;
        packet.m_byteCount = byteCount - loopStart;
        packet.m_loopCount = loops == kLoopForever ? kLoopForever : loops - 1;
        packet.m_loops[0].m_start = 0;
        packet.m_loops[0].m_length = loopLength;
        m_contexts[1] = m_contexts[0];
        context = &m_contexts[1];
    } else {
        packet.m_pData = data + start;
        packet.m_byteCount = byteCount - start;
        packet.m_loopCount = start > loopStart ? 0 : loops;
        packet.m_loops[0].m_start = packet.m_loopCount != 0 ? loopStart : 0;
        packet.m_loops[0].m_length = packet.m_loopCount != 0 ? loopLength : 0;
    }
    context->m_isLast = 1;
    packet.m_pContext = ToGuest(context);
    result = CallSlot<Result>(m_pVoice, kVoiceSubmitBuffer, &packet, isXma);
    if (result >= 0) {
        m_hasData = 1;
        SetState(kWavePrepared);
        if (m_pPlayEvent != nullptr && m_pVoice != nullptr) {
            CallSlot(m_pVoice, kVoiceSetVolume, m_pPlayEvent->m_pWave->m_pTrack->GetVolume());
            CallSlot(m_pVoice, kVoiceSetPitch, m_pPlayEvent->m_pWave->m_pTrack->GetPitch());
        }
    }
    return result;
}

/** MemoryWaveInstance::Play @ 0x8245B6F8 | size: 0xD8 */
Result MemoryWaveInstance::Play() {
    if (m_pPlayEvent != nullptr) {
        if ((m_flags & kWaveChoosesNextWave) != 0 && m_loopCount != 0) {
            CallSlot(m_pPlayEvent, kPlayEventBeforeNextWave);
        }
        CallSlot(m_pPlayEvent, kPlayEventVary);
    }
    if ((m_flags & kWavePaused) == 0) {
        const Result result = CallSlot<Result>(m_pVoice, kVoiceStart);
        if (result < 0) {
            return result;
        }
        m_flags |= kWaveStarted;
    }
    SetState(kWavePlaying);
    m_flags |= kWaveStreamEnded;
    return CallSlot<Result>(m_pVoice, kVoiceEndStream);
}

/**
 * MemoryWaveInstance::Stop @ 0x8245B7D0 | size: 0xE8
 * atLoopEnd 1 lets the wave play to its end without another loop.
 */
Result MemoryWaveInstance::Stop(uint32_t atLoopEnd) {
    if (m_state == kWaveStopped || (m_state == kWaveStopping && (m_isStoppingImmediately != 0 || atLoopEnd != 0))) {
        return kOk;
    }
    if (m_state != kWavePlaying && m_state != kWaveStopping) {
        SetState(kWaveStopped);
        return kOk;
    }
    if (atLoopEnd == 0) {
        m_isStoppingImmediately = 1;
        SetState(kWaveStopping);
        return CallSlot<Result>(m_pVoice, kVoiceStop, 1);
    }
    if (atLoopEnd != 1) {
        return kOk;
    }
    SetState(kWaveStopping);
    m_loopCount = 0;
    return CallSlot<Result>(m_pVoice, kVoiceExitLoop);
}

/** MemoryWaveInstance::Update @ 0x8245B650 | size: 0xA8 */
void MemoryWaveInstance::Update() {
    UpdateBase();
    if ((m_flags & kWaveReleased) != 0) {
        CallSlot(this, kSlotDelete, 1u);
        return;
    }
    if (m_pVoice != nullptr && m_state == kWaveStopped) {
        CallSlot(m_pEngine->m_pRenderer, kRendererDeleteVoice, m_pVoice.Get());
        SetVoice(nullptr);
    }
}

/** MemoryWaveInstance::GetLoopEndMs @ 0x8245B8B8 | size: 0xE0 — 0 for a wave that does not loop. */
int32_t MemoryWaveInstance::GetLoopEndMs() {
    uint32_t format;
    m_pBank->GetWaveFormat(m_waveIndex, &format);
    WaveBuffer packet;
    std::memset(&packet, 0, kWavePacketSize);
    if (CallSlot<Result>(m_pBank, kSlotReadWaveData, m_waveIndex, &packet) < 0 || m_loopCount == 0) {
        return 0;
    }
    const uint32_t end = IsXma(format) ? packet.m_loops[0].m_length >> 3
                                       : packet.m_loops[0].m_start + packet.m_loops[0].m_length;
    return static_cast<int32_t>(end / BytesPerSample(format) * 1000 / SampleRate(format));
}

/** MemoryWaveInstance::GetDurationMs @ 0x8245B998 | size: 0xB8 — without loops; takes XMA data for samples too. */
int32_t MemoryWaveInstance::GetDurationMs() {
    uint32_t format;
    m_pBank->GetWaveFormat(m_waveIndex, &format);
    WaveBuffer packet;
    std::memset(&packet, 0, kWavePacketSize);
    if (CallSlot<Result>(m_pBank, kSlotReadWaveData, m_waveIndex, &packet) < 0) {
        return 0;
    }
    return static_cast<int32_t>(packet.m_byteCount / BytesPerSample(format) * 1000 / SampleRate(format));
}

}  // namespace xact
