/**
 * sound_source.cpp — turns the packets of a voice into samples
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The numbers for XMA were measured with the waves of the game: the length that the decoder
 * gives is that of the sound bank, and what it gives after a reset is equal to the last bit to what it gives without one.
 */
#include "platform/sound_source.hpp"

#include <algorithm>
#include <cstring>

namespace {

constexpr uint32_t kFrameSamples = HOST_XMA_FRAME_SAMPLES;
constexpr uint32_t kSubframeSamples = kFrameSamples / 4;
constexpr uint32_t kEncoderDelay = 3 * kSubframeSamples;  // at the start of every wave, the decoder leaves it out

// A packet begins with 32 bits: 6 for the number of frames, 15 for the place of the first frame that begins in it.
constexpr uint32_t kPacketBits = HOST_XMA_PACKET_SIZE * 8;
constexpr uint32_t kPacketHeaderBits = 32;
constexpr uint32_t kFirstFrameAt = 6;
constexpr uint32_t kFrameLengthBits = 15;
constexpr uint32_t kNoFrame = 0x7FFF;

class XmaFrames {
public:
    XmaFrames(const uint8_t* data, uint32_t byteCount)
        : m_pData(data), m_endBit(byteCount / HOST_XMA_PACKET_SIZE * kPacketBits), m_frame(0) {
        m_bit = m_endBit != 0 ? FirstInPacket(0) : 0;
        SkipFiller();
    }

    bool     IsAtEnd() const { return m_bit >= m_endBit; }
    uint32_t GetBit() const { return m_bit; }
    uint32_t GetPacket() const { return m_bit / kPacketBits; }
    uint32_t GetFrame() const { return m_frame; }

    void Next() {
        uint32_t left = GetLength();
        ++m_frame;
        while (left != 0) {
            const uint32_t inPacket = kPacketBits - m_bit % kPacketBits;
            if (left < inPacket) {
                m_bit += left;
                break;
            }
            left -= inPacket;
            m_bit += inPacket + kPacketHeaderBits;
        }
        SkipFiller();
    }

private:
    uint32_t FirstInPacket(uint32_t packet) const {
        const uint32_t start = packet * kPacketBits;
        return start + kPacketHeaderBits + ReadBits(start + kFirstFrameAt, kFrameLengthBits);
    }

    uint32_t ReadBits(uint32_t bit, uint32_t count) const {
        uint32_t value = 0;
        for (uint32_t i = 0; i < count; ++i, ++bit) {
            value = value << 1 | (m_pData[bit / 8] >> (7 - bit % 8) & 1u);
        }
        return value;
    }

    // The length can go on in the next packet, behind its header.
    uint32_t GetLength() const {
        const uint32_t inPacket = kPacketBits - m_bit % kPacketBits;
        if (inPacket >= kFrameLengthBits) {
            return ReadBits(m_bit, kFrameLengthBits);
        }
        if (m_bit + inPacket >= m_endBit) {
            return kNoFrame;
        }
        const uint32_t rest = kFrameLengthBits - inPacket;
        return ReadBits(m_bit, inPacket) << rest | ReadBits(m_bit + inPacket + kPacketHeaderBits, rest);
    }

    // A packet can end with bits that belong to no frame.
    void SkipFiller() {
        while (m_bit < m_endBit) {
            const uint32_t length = GetLength();
            if (length != 0 && length != kNoFrame) {
                return;
            }
            const uint32_t next = GetPacket() + 1;
            m_bit = next * kPacketBits < m_endBit ? FirstInPacket(next) : m_endBit;
        }
    }

    const uint8_t* m_pData;
    uint32_t       m_endBit;
    uint32_t       m_bit;
    uint32_t       m_frame;
};

uint32_t WithoutDelay(uint32_t samples) {
    return samples > kEncoderDelay ? samples - kEncoderDelay : 0;
}

}  // namespace

bool SoundSource::Open(SampleFormat format, uint32_t channelCount, uint32_t sampleRate, const PacketEvents& events) {
    *this = {};
    if (channelCount == 0 || channelCount > kMaxChannels || sampleRate == 0) {
        return false;
    }
    m_format = format;
    m_channelCount = channelCount;
    m_sampleRate = sampleRate;
    m_events = events;
    if (format == SampleFormat::kXma) {
        // Without a decoder the voice exists and never gets to the end of a packet.
        m_pDecoder = hostXma_Open(channelCount, sampleRate);
    }
    return true;
}

void SoundSource::Close() {
    if (m_pDecoder != nullptr) {
        hostXma_Close(m_pDecoder);
    }
    *this = {};
}

/** Finds out which moments are meant by the places in the data. */
void SoundSource::FindLoop(Entry& entry) const {
    const SoundPacket& packet = entry.m_packet;
    const PacketLoop& loop = packet.m_loop;
    entry.m_hasLoop = false;
    if (packet.m_loopCount == 0) {
        return;
    }
    if (m_format != SampleFormat::kXma) {
        const uint32_t momentSize = m_channelCount * (m_format == SampleFormat::kPcm16 ? 2 : 1);
        entry.m_loopStart = loop.m_start / momentSize;
        entry.m_loopEnd = std::min(loop.m_end, packet.m_byteCount) / momentSize;
        entry.m_hasLoop = entry.m_loopEnd > entry.m_loopStart;
        return;
    }
    bool isStartKnown = false;
    for (XmaFrames frames(packet.m_pData, packet.m_byteCount); !frames.IsAtEnd(); frames.Next()) {
        const uint32_t samples = frames.GetFrame() * kFrameSamples;
        if (frames.GetBit() == loop.m_start) {
            isStartKnown = true;
            entry.m_loopStart = WithoutDelay(samples + loop.m_subframeSkip * kSubframeSamples);
        }
        if (frames.GetBit() == loop.m_end) {
            entry.m_loopEnd = WithoutDelay(samples + (loop.m_subframeEnd + 1u) * kSubframeSamples);
            entry.m_hasLoop = isStartKnown && entry.m_loopEnd > entry.m_loopStart;
            break;
        }
    }
    if (!entry.m_hasLoop) {
        return;
    }
    // After a reset the decoder begins with the first frame that begins in the packet it gets.
    uint32_t lastPacket = UINT32_MAX;
    for (XmaFrames frames(packet.m_pData, packet.m_byteCount); !frames.IsAtEnd(); frames.Next()) {
        const uint32_t samples = frames.GetFrame() * kFrameSamples;
        if (samples > entry.m_loopStart) {
            break;
        }
        if (frames.GetPacket() != lastPacket) {
            lastPacket = frames.GetPacket();
            entry.m_loopStartPacket = lastPacket;
            entry.m_loopStartSkip = entry.m_loopStart - samples;
        }
    }
}

bool SoundSource::Submit(const SoundPacket& packet) {
    if (m_packetCount == kMaxPackets) {
        return false;
    }
    Entry& entry = m_entries[(m_first + m_packetCount) % kMaxPackets];
    entry = {};
    entry.m_packet = packet;
    FindLoop(entry);
    if (m_packetCount++ == 0) {
        Begin();
    }
    return true;
}

void SoundSource::ExitLoop() {
    m_loopsLeft = 0;
}

/** Starts with the first packet. The decoder goes on: a packet of a streamed wave continues the one before. */
void SoundSource::Begin() {
    m_position = 0;
    m_nextPacket = 0;
    m_loopsLeft = m_entries[m_first].m_packet.m_loopCount;
    if (m_isFlushed) {
        hostXma_Reset(m_pDecoder);
        m_isFlushed = false;
    }
}

void SoundSource::FinishPacket() {
    const uint32_t context = m_entries[m_first].m_packet.m_context;
    m_first = (m_first + 1) % kMaxPackets;
    if (--m_packetCount != 0) {
        Begin();
    }
    m_events.m_played(context);
}

void SoundSource::Repeat() {
    const Entry& entry = m_entries[m_first];
    if (m_loopsLeft > 0) {
        --m_loopsLeft;
    }
    m_position = entry.m_loopStart;
    if (m_format == SampleFormat::kXma) {
        hostXma_Reset(m_pDecoder);
        m_isFlushed = false;
        m_nextPacket = entry.m_loopStartPacket;
        m_skip = entry.m_loopStartSkip;
    }
    m_events.m_looped(entry.m_packet.m_context);
}

uint32_t SoundSource::ReadPcm(float* samples, uint32_t frameCount) {
    const SoundPacket& packet = m_entries[m_first].m_packet;
    const uint32_t sampleSize = m_format == SampleFormat::kPcm16 ? 2 : 1;
    const uint32_t total = packet.m_byteCount / (sampleSize * m_channelCount);
    const uint32_t count = std::min(frameCount, total - std::min(total, m_position));
    const uint8_t* source = packet.m_pData + m_position * m_channelCount * sampleSize;
    for (uint32_t i = 0; i < count * m_channelCount; ++i) {
        if (sampleSize == 2) {
            samples[i] = static_cast<int16_t>(source[2 * i] << 8 | source[2 * i + 1]) / 32768.0f;
        } else {
            samples[i] = (source[i] - 128) / 128.0f;
        }
    }
    return count;
}

uint32_t SoundSource::ReadXma(float* samples, uint32_t frameCount) {
    const SoundPacket& packet = m_entries[m_first].m_packet;
    const uint32_t packetCount = packet.m_byteCount / HOST_XMA_PACKET_SIZE;
    for (;;) {
        uint32_t count = hostXma_Read(m_pDecoder, samples, m_skip != 0 ? std::min(m_skip, frameCount) : frameCount);
        if (count != 0) {
            if (m_skip == 0) {
                return count;
            }
            m_skip -= count;
        } else if (m_nextPacket < packetCount) {
            hostXma_Feed(m_pDecoder, packet.m_pData + m_nextPacket++ * HOST_XMA_PACKET_SIZE);
        } else {
            // The decoder keeps the end of a wave until it hears that nothing follows.
            const bool isEndOfWave = packet.m_isLast || (m_isEnded && m_packetCount == 1) || m_entries[m_first].m_hasLoop;
            if (!isEndOfWave || m_isFlushed) {
                return 0;
            }
            hostXma_Feed(m_pDecoder, nullptr);
            m_isFlushed = true;
        }
    }
}

uint32_t SoundSource::ReadPacket(float* samples, uint32_t frameCount) {
    return m_format == SampleFormat::kXma ? ReadXma(samples, frameCount) : ReadPcm(samples, frameCount);
}

uint32_t SoundSource::Read(float* samples, uint32_t frameCount) {
    if (m_format == SampleFormat::kXma && m_pDecoder == nullptr) {
        return 0;
    }
    uint32_t done = 0;
    while (done < frameCount && m_packetCount != 0) {
        const Entry& entry = m_entries[m_first];
        const bool isLooping = entry.m_hasLoop && m_loopsLeft != 0;
        uint32_t wanted = frameCount - done;
        if (isLooping) {
            wanted = std::min(wanted, entry.m_loopEnd - std::min(entry.m_loopEnd, m_position));
        }
        const uint32_t count = wanted != 0 ? ReadPacket(samples + done * m_channelCount, wanted) : 0;
        m_position += count;
        done += count;
        const bool isEmpty = count == 0 && m_position <= entry.m_loopStart;
        if (isLooping && !isEmpty && (count == 0 || m_position >= entry.m_loopEnd)) {
            Repeat();
        } else if (count == 0) {
            FinishPacket();
        }
    }
    return done;
}
