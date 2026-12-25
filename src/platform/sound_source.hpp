/**
 * sound_source.hpp — turns the packets of a voice into samples
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A packet is a piece of a wave in the bytes of the sound bank, PCM or XMA. The data stays
 * where it is until the packet has been played. Nothing is locked here: the mixer calls every function under its own lock.
 */
#pragma once

#include <cstdint>

#include "platform/host_xma.h"

enum class SampleFormat : uint8_t { kPcm16, kPcm8, kXma };

/** Which part of a packet is repeated. PCM: in bytes. XMA: in bits, both ends are the first bit of a frame. */
struct PacketLoop {
    uint32_t m_start;
    uint32_t m_end;
    uint8_t  m_subframeEnd;   // XMA: last quarter of the last frame, 0 to 3
    uint8_t  m_subframeSkip;  // XMA: quarters of the first frame that are left out, 1 to 4
};

struct SoundPacket {
    static constexpr int32_t kLoopForever = -1;

    const uint8_t* m_pData;
    uint32_t       m_byteCount;
    int32_t        m_loopCount;
    PacketLoop     m_loop;
    uint32_t       m_context;  // the owner of the voice gets it back
    bool           m_isLast;   // what follows does not continue the wave
};

/** Told about the packets. Called in the thread of the mixer, in the middle of its work: only set a flag. */
struct PacketEvents {
    void (*m_played)(uint32_t context);
    void (*m_looped)(uint32_t context);
};

class SoundSource {
public:
    static constexpr uint32_t kMaxChannels = HOST_XMA_MAX_CHANNELS;

    /** False: this kind of sound cannot be played. PCM of more than one byte has the byte order of the console. */
    bool Open(SampleFormat format, uint32_t channelCount, uint32_t sampleRate, const PacketEvents& events);
    void Close();

    bool Submit(const SoundPacket& packet);
    /** No packet will follow. */
    void EndStream() { m_isEnded = true; }
    /** The current packet, or the next one, goes on after its loop. */
    void ExitLoop();

    /** Writes up to frameCount moments. Less: the packets are used up. */
    uint32_t Read(float* samples, uint32_t frameCount);
    bool IsFinished() const { return m_isEnded && m_packetCount == 0; }

    SampleFormat GetFormat() const { return m_format; }
    uint32_t GetChannelCount() const { return m_channelCount; }
    uint32_t GetSampleRate() const { return m_sampleRate; }

private:
    static constexpr uint32_t kMaxPackets = 8;

    struct Entry {
        SoundPacket m_packet;
        uint32_t    m_loopStart;        // in moments from the start of the packet
        uint32_t    m_loopEnd;
        uint32_t    m_loopStartPacket;  // XMA: where to begin to decode for the loop
        uint32_t    m_loopStartSkip;    // and what to leave out then
        bool        m_hasLoop;
    };

    void FindLoop(Entry& entry) const;
    void Begin();
    void FinishPacket();
    void Repeat();
    uint32_t ReadPacket(float* samples, uint32_t frameCount);
    uint32_t ReadPcm(float* samples, uint32_t frameCount);
    uint32_t ReadXma(float* samples, uint32_t frameCount);

    SampleFormat m_format;
    uint32_t     m_channelCount;
    uint32_t     m_sampleRate;
    PacketEvents m_events;
    HostXma*     m_pDecoder;
    bool         m_isEnded;

    Entry    m_entries[kMaxPackets];
    uint32_t m_first;
    uint32_t m_packetCount;

    // In the first packet.
    uint32_t m_position;      // moments that were read
    int32_t  m_loopsLeft;
    uint32_t m_nextPacket;    // XMA: the next 2048 bytes for the decoder
    uint32_t m_skip;          // XMA: decoded moments that are left out
    bool     m_isFlushed;     // XMA: the decoder gave everything back
};
