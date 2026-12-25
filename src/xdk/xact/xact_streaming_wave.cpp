/**
 * xact_streaming_wave.cpp — XACT: a wave that is read from the file while it plays
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from. Two buffers take turns: one plays while
 * the other one is read. A loop needs its first part again at once, so that part stays in a buffer of its own, which
 * all waves with the same number share.
 */

#include <algorithm>

#include "xdk/xact/xact_voice.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableListNode              = 0x82003DC8;
constexpr uint32_t kVtableTrack                 = 0x820054A0;
constexpr uint32_t kVtableStreamingWaveInstance = 0x820054E8;
constexpr uint32_t kVtableWaveInstanceObserver  = 0x82003E28;

constexpr uint32_t kMemTagWaveInstance = 0x2084801B;
constexpr uint32_t kMemTagWaveBuffer   = 0x20848024;

constexpr uint32_t kSlotSettingsIsBackgroundMusic = 0x20;

uint32_t SampleRateOf(uint32_t format) {
    return (format >> 4) & 0x7FFFFFF;
}

uint32_t BytesPerSampleOf(uint32_t format) {
    return (format & 0x80000000) != 0 ? 2 : 1;
}

/** As in the original, which does not divide by the number of the channels. */
uint32_t BytesToMs(uint32_t bytes, uint32_t format) {
    return bytes / BytesPerSampleOf(format) * 1000 / SampleRateOf(format);
}

}  // namespace

// ── wave entries ────────────────────────────────────────────────────────────

/** WaveEntry::MsToSamples @ 0x82451E18 | size: 0x44 */
uint32_t WaveEntry::MsToSamples(uint32_t time) const {
    return static_cast<uint32_t>(static_cast<uint64_t>(SampleRateOf(m_format)) * time / 1000);
}

/** WaveEntry::GetLoopStartInSamples @ 0x82451E60 | size: 0x74 */
uint32_t WaveEntry::GetLoopStartInSamples() const {
    return GetLoopStart() / GetBytesPerSample();
}

/** WaveEntry::GetLoopStartSample @ 0x82452048 | size: 0xA8 */
uint32_t WaveEntry::GetLoopStartSample() const {
    return GetLoopStartInSamples();
}

/** WaveEntry::SamplesToBytes @ 0x82451F60 | size: 0x6C */
uint32_t WaveEntry::SamplesToBytes(uint32_t samples, uint32_t* remainder) const {
    const uint32_t bytes = IsPcm() ? GetBytesPerSample() * samples : 0;
    if (remainder != nullptr) {
        *remainder = 0;
    }
    return bytes;
}

// ── tracks ──────────────────────────────────────────────────────────────────

/** Track::GetVolume @ 0x82459A50 | size: 0x48 */
float Track::GetVolume() {
    return m_rpcVolume * m_volume * m_pSound->GetVolume();
}

/** Track::GetPitch @ 0x82459A98 | size: 0x48 */
float Track::GetPitch() {
    return m_rpcPitch + m_pitch + m_pSound->GetPitch();
}

/** Track::Destroy @ 0x82459988 | size: 0xBC */
void Track::Destroy() {
    m_link.m_vtable = kVtableTrack;
    if (m_pNextWave != nullptr) {
        CallSlot(m_pNextWave, 0, 1u);
    }
    if (m_pWave != nullptr) {
        CallSlot(m_pWave, 0, 1u);
    }
    if (m_pRpcInstances != nullptr) {
        uint32_t* count = reinterpret_cast<uint32_t*>(m_pRpcInstances.Get()) - 1;
        if (*count != 0) {
            // Deletes the whole array: bit 0 frees it, bit 1 marks an array.
            CallSlot(&m_pRpcInstances->m_link, 0, 3u);
        } else {
            rage_free(count);
        }
    }
    m_link.m_vtable = kVtableListNode;
}

/** Engine::IsBackgroundMusic @ 0x82448CD0 | size: 0x24 */
bool Engine::IsBackgroundMusic(uint16_t category) {
    return m_pSettings != nullptr && CallSlot<bool>(m_pSettings, kSlotSettingsIsBackgroundMusic, category);
}

// ── buffers ─────────────────────────────────────────────────────────────────

/**
 * WaveBuffer::SetDataFromRead @ 0x8245C030 | size: 0x44
 * Leaves out what was read only because reads start on a sector. Returns the number of bytes of the wave.
 */
uint32_t WaveBuffer::SetDataFromRead(uint32_t bytesRead) {
    if (bytesRead <= m_alignmentOffset) {
        return 0;
    }
    const uint32_t available = bytesRead - m_alignmentOffset;
    m_pData = m_pMemory.m_address + m_alignmentOffset;
    m_byteCount = std::min(available, m_bytesToRead);
    return m_byteCount;
}

// ── shared by all waves ─────────────────────────────────────────────────────

/** WaveInstanceBase::CountLoop @ 0x8244A380 | size: 0x20 */
void WaveInstanceBase::CountLoop() {
    if (m_loopCount != kLoopForever && m_loopCount != 0) {
        --m_loopCount;
    }
}

/**
 * WaveInstanceBase::SetVoice @ 0x8244A4F8 | size: 0x7C
 * A new voice gets the volumes that the game has set for the channels of the cue.
 */
void WaveInstanceBase::SetVoice(Voice* voice) {
    m_pVoice = voice;
    if (voice == nullptr || m_pPlayEvent == nullptr) {
        return;
    }
    Cue* cue = m_pPlayEvent->m_pWave->m_pTrack->m_pSound->m_pCue;
    if (cue->m_hasChannelMatrix != 0) {
        CallSlot<Result>(voice, kVoiceSetChannelMatrix, &cue->m_channelMatrix);
    } else if (cue->m_hasChannelMap != 0) {
        CallSlot<Result>(voice, kVoiceSetChannelMap, &cue->m_channelVolumes);
    }
}

/**
 * WaveInstanceBase::FindStartSample @ 0x8244A7F8 | size: 0x178
 * The sample that plays `startTime` ms after the start. The loops before it are taken off m_loopCount. A time behind the
 * end is an error, but gives a sample all the same.
 */
Result WaveInstanceBase::FindStartSample(const WaveEntry* entry, int32_t startTime, uint32_t* startSample) {
    if (startSample == nullptr) {
        return kInvalidArg;
    }
    Result result = kOk;
    uint32_t sample = entry->MsToSamples(startTime);
    const uint32_t sampleCount = entry->GetSampleCount();
    uint32_t loopStart = 0;
    uint32_t loopLength = 0;
    uint32_t loopEnd = 0;
    if (m_loopCount != 0) {
        loopStart = entry->GetLoopStartSample();
        loopLength = entry->GetLoopSampleCount();
        loopEnd = loopStart + loopLength;
    }

    if (m_loopCount == 0) {
        if (sample > sampleCount) {
            result = kInvalidArg;
        }
    } else if (m_loopCount == kLoopForever) {
        if (sample > loopStart) {
            sample = loopStart + (sample - loopStart) % loopLength;
        }
    } else {
        const uint32_t lastLoopEnd = loopStart + m_loopCount * loopLength;
        if (sample > loopStart && sample < lastLoopEnd) {
            const uint32_t loops = (sample - loopStart) / loopLength;
            sample = loopStart + (sample - loopStart - loops * loopLength);
            m_loopCount = static_cast<uint8_t>(m_loopCount - loops);
        } else if (sample > lastLoopEnd && sample < sampleCount) {
            m_loopCount = 0;
            sample += loopEnd - lastLoopEnd;
        } else if (sample > sampleCount) {
            result = kInvalidArg;
        }
    }
    *startSample = sample;
    return result;
}

/** WaveInstance::StopCue @ 0x8245C200 | size: 0x34 */
Result WaveInstance::StopCue(int32_t immediate) {
    Cue* cue = m_pPlayEvent->m_pWave->m_pTrack->m_pSound->m_pCue;
    return CallSlot<Result>(cue, kSlotStop, immediate != 0 ? 1u : 0u);
}

// ── the public side of a streamed wave ──────────────────────────────────────

// Expanded inline in the original.
void WaveInstance::ReleaseBuffers() {
    for (GuestPtr<WaveBuffer>& buffer : m_pBuffers) {
        if (buffer != nullptr) {
            buffer->FreeMemory();
            XMemFree(buffer, kMemTagWaveBuffer);
            buffer = nullptr;
        }
    }
    if (m_pLoopBuffer != nullptr) {
        m_pBank->ReleaseLoopBuffer(m_waveIndex);
        m_pLoopBuffer = nullptr;
    }
}

// Expanded inline in the original.
Result WaveInstance::CreateVoice(uint8_t bufferCount) {
    int32_t isMusic = 0;
    if (m_pPlayEvent != nullptr) {
        isMusic = m_pEngine->IsBackgroundMusic(m_pPlayEvent->m_pWave->m_pTrack->m_pSound->m_pData->m_category);
    }
    GuestPtr<Voice> voice = {0};
    uint32_t format;
    m_pBank->GetWaveFormat(m_waveIndex, &format);

    SubmixVoice* reverb = nullptr;
    float reverbSend = 1.0f;
    int32_t reverbCount = 0;
    if (m_pPlayEvent != nullptr) {
        const Sound* sound = m_pPlayEvent->m_pWave->m_pTrack->m_pSound;
        if ((sound->m_pData->m_flags & kSoundHasDsp) != 0) {
            reverbCount = 1;
            reverb = m_pEngine->m_pSettings->m_pEffect;
            reverbSend = sound->m_rpcReverbSend;
        }
    }
    const Result result =
        CallSlot<Result>(m_pEngine->m_pRenderer, kRendererCreateVoice, static_cast<const uint32_t*>(&format),
                         bufferCount, isMusic, &reverb, static_cast<const float*>(&reverbSend), reverbCount, &voice);
    if (result < 0) {
        return result;
    }
    SetVoice(voice);
    if (m_pPlayEvent != nullptr) {
        const float volume = m_pPlayEvent->m_pWave->m_pTrack->GetVolume();
        CallSlot<Result>(m_pVoice, kVoiceSetVolume, volume);
        const float pitch = m_pPlayEvent->m_pWave->m_pTrack->GetPitch();
        CallSlot<Result>(m_pVoice, kVoiceSetPitch, pitch);
    }
    return result;
}

// Expanded inline in the original.
Result WaveInstance::ReadFirstPart(uint32_t startOffset, uint32_t loopEnd) {
    const uint32_t sectorOffset = m_pBank->RoundDownToSector(startOffset);
    WaveBuffer* buffer = m_pBuffers[0];
    buffer->m_fileOffset = sectorOffset;
    buffer->m_fileOffsetHigh = 0;
    buffer->m_alignmentOffset = startOffset - sectorOffset;
    m_readEnd = RepeatsItself() ? loopEnd + m_loopStart : m_endOffset;
    buffer->m_bytesToRead = std::min(buffer->m_capacity, m_readEnd) - buffer->m_alignmentOffset;
    buffer->m_state = 1;
    const Result result = CallSlot<Result>(m_pBank, kSlotReadWaveData, m_waveIndex, buffer);
    if (result >= 0) {
        m_readOffset += sectorOffset;
    }
    m_hasData = 1;
    m_pReadBuffer = m_pBuffers[0];
    m_pPlayBuffer = m_pBuffers[0];
    return result;
}

/**
 * WaveInstance::PrepareStreaming @ 0x8245CB18 | size: 0x48C
 * Gets the buffers and a voice and starts the first read.
 */
Result WaveInstance::PrepareStreaming(uint8_t loopCount, int32_t choosesNextWave, int32_t startTime) {
    WaveReference wave;
    wave.m_entry.Clear();
    wave.m_pBank = nullptr;
    wave.m_index = 0;
    m_pBank->GetWave(m_waveIndex, &wave);
    SetState(kWavePreparing);
    m_loopCount = loopCount;
    m_flags = static_cast<uint8_t>((m_flags & ~kWaveChoosesNextWave) |
                                   (choosesNextWave != 0 ? kWaveChoosesNextWave : 0));

    uint32_t startSample;
    Result result = FindStartSample(&wave.m_entry, startTime, &startSample);
    uint32_t remainder;
    const uint32_t startOffset = wave.m_entry.SamplesToBytes(startSample, &remainder);
    m_endOffset = wave.m_entry.GetPlayLength();
    uint32_t loopEnd = wave.m_entry.GetLoopEnd();
    m_loopStart = wave.m_entry.GetLoopStart();
    if (wave.m_entry.GetFormatTag() == kFormatXma) {
        loopEnd = m_endOffset;
        m_loopStart = 0;
    }
    if (result < 0) {
        ReleaseBuffers();
        return result;
    }

    const uint32_t loops = (m_flags & kWaveChoosesNextWave) != 0 ? 0 : m_loopCount;
    result = CallSlot<Result>(m_pBank, kSlotAllocateStreamBuffers, m_waveIndex, &m_pBuffers[0], &m_pBuffers[1], loops);
    if (result < 0) {
        ReleaseBuffers();
        return result;
    }
    uint8_t bufferCount = 1;
    m_pBuffers[0]->m_pWaveInstance = ToGuest(this);
    if (m_pBuffers[1] != nullptr) {
        bufferCount = 2;
        m_pBuffers[1]->m_pWaveInstance = ToGuest(this);
    }
    if (bufferCount == 1 && (m_flags & kWaveChoosesNextWave) == 0) {
        m_loopCount = 0;  // the voice repeats the only buffer by itself
    } else if (RepeatsItself()) {
        result = CallSlot<Result>(m_pBank, kSlotGetLoopBuffer, m_waveIndex, &m_pLoopBuffer);
        if (result < 0) {
            ReleaseBuffers();
            return result;
        }
        ++bufferCount;
        if (!wave.m_entry.IsPcm() && m_pLoopBuffer->m_bytesToRead == loopEnd) {
            // The whole loop is in its buffer, and the voice repeats it.
            WaveBuffer* packet = reinterpret_cast<WaveBuffer*>(m_loopPacket);
            packet->m_loopCount = m_loopCount;
            packet->m_loops[0].m_start = 0;
        }
    }

    result = CreateVoice(bufferCount);
    if (result >= 0 && startOffset < loopEnd) {
        result = ReadFirstPart(startOffset, loopEnd);
    }
    if (result < 0) {
        ReleaseBuffers();
    }
    return result;
}

/** WaveInstance::StartVoice @ 0x8245C350 | size: 0xCC */
Result WaveInstance::StartVoice() {
    if (m_pPlayEvent != nullptr) {
        if ((m_flags & kWaveChoosesNextWave) != 0 && m_loopCount != 0) {
            CallSlot(m_pPlayEvent, kPlayEventBeforeNextWave);
        }
        CallSlot(m_pPlayEvent, kPlayEventVary);
    }
    Result result = kOk;
    if ((m_flags & kWavePaused) == 0) {
        result = CallSlot<Result>(m_pVoice, kVoiceStart);
        if (result < 0) {
            return result;
        }
        m_flags |= kWaveStarted;
    }
    SetState(kWavePlaying);
    return result;
}

/** WaveInstance::PlayStreaming @ 0x8245CFA8 | size: 0x2C */
Result WaveInstance::PlayStreaming() {
    if (m_state == kWavePrepared) {
        return StartVoice();
    }
    m_streamFlags |= kStreamPlayWhenPrepared;
    return kOk;
}

/**
 * WaveInstance::StopStreaming @ 0x8245C108 | size: 0xF8
 * A wave that is stopping already can only be stopped at once.
 */
Result WaveInstance::StopStreaming(uint32_t mode) {
    if (m_state == kWaveStopped) {
        return kOk;
    }
    if (m_state == kWaveStopping && (m_isStoppingImmediately != 0 || mode != kWaveStopNow)) {
        return kOk;
    }
    if (m_state != kWavePlaying && m_state != kWaveStopping) {
        SetState(kWaveStopped);
        return kOk;
    }
    if (mode == kWaveStopNow) {
        m_isStoppingImmediately = 1;
        m_streamFlags |= kStreamNothingToRead;
        SetState(kWaveStopping);
        return CallSlot<Result>(m_pVoice, kVoiceStop, 1);
    }
    if (mode == kWaveStopAfterLoop) {
        SetState(kWaveStopping);
        m_loopCount = 0;
        CallSlot<Result>(m_pVoice, kVoiceExitLoop);
    }
    return kOk;
}

/**
 * WaveInstance::GetLoopEndTime @ 0x8245C420 | size: 0xC8
 * ms from the start to the end of the first loop, 0 without loops. Like the original it makes the whole wave the loop of
 * an entry that has none, in the bank itself.
 */
uint32_t WaveInstance::GetLoopEndTime() {
    WaveEntry* entry = CallSlot<WaveEntry*>(m_pBank, kSlotGetWaveEntry, m_waveIndex);
    if (entry->m_loopStart == 0 && entry->m_loopLength == 0) {
        entry->m_loopLength = entry->m_playLength;
    }
    uint32_t format;
    m_pBank->GetWaveFormat(m_waveIndex, &format);
    return m_loopCount != 0 ? BytesToMs(entry->m_loopStart + entry->m_loopLength, format) : 0;
}

/** WaveInstance::GetEndTime @ 0x8245C4E8 | size: 0x74 */
uint32_t WaveInstance::GetEndTime() {
    const WaveEntry* entry = CallSlot<const WaveEntry*>(m_pBank, kSlotGetWaveEntry, m_waveIndex);
    return BytesToMs(entry->m_playOffset + entry->m_playLength, entry->m_format);
}

// ── reading ─────────────────────────────────────────────────────────────────

// Expanded inline in the original.
bool WaveInstance::IsBeingRead(WaveBuffer* buffer) {
    uint32_t bytesRead;
    return buffer != nullptr && buffer->m_state == 1 &&
           CallSlot<int32_t>(m_pBank, kSlotGetReadResult, m_waveIndex, buffer->m_overlapped, &bytesRead) == 0;
}

/** WaveInstance::IsReading @ 0x8245C238 | size: 0x118 */
int32_t WaveInstance::IsReading() {
    return IsBeingRead(m_pBuffers[0]) || IsBeingRead(m_pBuffers[1]) ||
           (m_pLoopBuffer != nullptr && (m_streamFlags & kStreamLoopIsRead) == 0 && IsBeingRead(m_pLoopBuffer));
}

/** Expanded inline in the original. Makes the packet for the loop once its buffer is read; false as long as it is not. */
bool WaveInstance::QueueLoopBuffer() {
    if (m_pLoopBuffer->m_state == 1) {
        uint32_t bytesRead;
        if (CallSlot<int32_t>(m_pBank, kSlotGetReadResult, m_waveIndex, m_pLoopBuffer->m_overlapped, &bytesRead) == 0) {
            return false;
        }
        m_pLoopBuffer->SetDataFromRead(bytesRead);
        m_pLoopBuffer->m_state = 0;
    }
    WaveBuffer* packet = reinterpret_cast<WaveBuffer*>(m_loopPacket);
    packet->m_pData = m_pLoopBuffer->m_pData;
    packet->m_byteCount = m_pLoopBuffer->m_byteCount;
    packet->m_loops[0].m_length = m_pLoopBuffer->m_byteCount;
    packet->m_pContext = ToGuest(m_loopPacketContext);
    m_loopPacketContext[0] = 0;
    m_loopPacketContext[1] = ToGuest(&m_loopPacketState);
    m_loopPacketContext[2] = 0;
    m_streamFlags |= kStreamLoopIsRead;
    return true;
}

/** Expanded inline in the original. Hands the buffer that was read last to the voice. */
void WaveInstance::SubmitPlayBuffer() {
    uint32_t bytesRead;
    if (m_pPlayBuffer->m_state != 1 ||
        CallSlot<int32_t>(m_pBank, kSlotGetReadResult, m_waveIndex, m_pPlayBuffer->m_overlapped, &bytesRead) == 0) {
        return;
    }
    bytesRead = m_pPlayBuffer->SetDataFromRead(bytesRead);
    if (bytesRead != 0) {
        m_readOffset += bytesRead;
        m_pPlayBuffer->m_state = 2;
        const int32_t isLast = m_pBuffers[1] == nullptr ? 1 : 0;
        if (CallSlot<Result>(m_pVoice, kVoiceSubmitBuffer, m_pPlayBuffer.Get(), isLast) >= 0) {
            m_pLastBuffer = m_pPlayBuffer.Get();
        } else {
            m_pPlayBuffer->m_state = 0;
        }
        if (m_state == kWavePreparing) {
            SetState(kWavePrepared);
        }
    } else {
        m_pPlayBuffer->m_state = 0;
    }
    const auto takeOtherBuffer = [this](GuestPtr<WaveBuffer>& buffer) {
        if (buffer != m_pBuffers[0]) {
            buffer = m_pBuffers[0].Get();
        } else if (m_pBuffers[1] != nullptr) {
            buffer = m_pBuffers[1].Get();
        }
    };
    takeOtherBuffer(m_pPlayBuffer);
    takeOtherBuffer(m_pReadBuffer);
}

/** Expanded inline in the original. At the end of the loop its first part is queued again, and reading goes on behind it. */
void WaveInstance::Repeat() {
    if (m_loopPacketState != 0) {
        return;
    }
    WaveBuffer* packet = reinterpret_cast<WaveBuffer*>(m_loopPacket);
    if (packet->m_byteCount != 0) {
        m_loopPacketState = 2;
        if (CallSlot<Result>(m_pVoice, kVoiceSubmitBuffer, packet, 0) < 0) {
            m_loopPacketState = 0;
        }
    }
    if (packet->m_loopCount != 0) {
        m_loopCount = static_cast<uint8_t>(m_loopCount - packet->m_loopCount);
    } else {
        CountLoop();
    }
    m_readOffset = packet->m_byteCount + m_loopStart;
}

// Expanded inline in the original.
void WaveInstance::ReadNextPart() {
    m_pReadBuffer->m_state = 1;
    const uint32_t sectorOffset = m_pBank->RoundDownToSector(m_readOffset);
    m_pReadBuffer->m_fileOffset = sectorOffset;
    m_pReadBuffer->m_fileOffsetHigh = 0;
    m_pReadBuffer->m_alignmentOffset = m_readOffset - sectorOffset;
    const uint32_t bytesLeft = (RepeatsItself() ? m_readEnd : m_endOffset) - m_readOffset;
    m_pReadBuffer->m_bytesToRead = std::min(bytesLeft, m_pReadBuffer->m_capacity - m_pReadBuffer->m_alignmentOffset);
    if (CallSlot<Result>(m_pBank, kSlotReadWaveData, m_waveIndex, m_pReadBuffer.Get()) < 0) {
        m_pReadBuffer->m_state = 0;
    }
}

/** WaveInstance::UpdateStreaming @ 0x8245C638 | size: 0x4E0 */
void WaveInstance::UpdateStreaming() {
    UpdateBase();
    if ((m_flags & kWaveReleased) != 0) {
        CallSlot(this, 0, 1u);
        return;
    }
    if ((m_streamFlags & kStreamPlayWhenPrepared) != 0 && m_state == kWavePrepared) {
        m_streamFlags &= ~kStreamPlayWhenPrepared;
        if (StartVoice() < 0) {
            CallSlot(this, 0, 1u);
            return;
        }
    }
    if (m_pVoice != nullptr && m_state == kWaveStopped) {
        CallSlot(m_pEngine->m_pRenderer, kRendererDeleteVoice, m_pVoice.Get());
        SetVoice(nullptr);
        return;
    }
    if ((m_streamFlags & kStreamNothingToRead) != 0) {
        return;
    }
    if (m_pLoopBuffer != nullptr && (m_streamFlags & kStreamLoopIsRead) == 0 && !QueueLoopBuffer()) {
        return;
    }
    SubmitPlayBuffer();
    if (RepeatsItself() && m_readOffset >= m_readEnd) {
        Repeat();
        return;
    }
    if (m_readOffset >= m_endOffset) {
        if (m_pLastBuffer != nullptr) {
            m_pLastBuffer->m_isLast = 1;
        }
        m_flags |= kWaveStreamEnded;
        CallSlot<Result>(m_pVoice, kVoiceEndStream);
        m_streamFlags |= kStreamNothingToRead;
        return;
    }
    if (m_pReadBuffer->m_state == 0) {
        ReadNextPart();
    }
}

// ── destruction ─────────────────────────────────────────────────────────────

/** WaveInstance::DestroyStreaming @ 0x8245C560 | size: 0xD4 */
void WaveInstance::DestroyStreaming() {
    m_link.m_vtable = kVtableStreamingWaveInstance;
    m_observer = kVtableWaveInstanceObserver;
    m_streamFlags |= kStreamNothingToRead;
    while (IsReading() != 0) {
    }
    Detach();
    for (const GuestPtr<WaveBuffer>& buffer : m_pBuffers) {
        if (buffer != nullptr) {
            buffer->FreeMemory();
            XMemFree(buffer, kMemTagWaveBuffer);
        }
    }
    if (m_pLoopBuffer != nullptr) {
        m_pBank->ReleaseLoopBuffer(m_waveIndex);
    }
    DestroyBase();
}

/** DeleteStreamingWave @ 0x8245CFD8 | size: 0x58 */
WaveInstance* DeleteStreamingWave(WaveInstance* wave, uint32_t flags) {
    wave->DestroyStreaming();
    if ((flags & 1) != 0) {
        XMemFree(wave, kMemTagWaveInstance);
    }
    return wave;
}

}  // namespace xact
