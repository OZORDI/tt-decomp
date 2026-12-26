/**
 * voice_codec.hpp - makes voices small enough for the network
 * Rockstar Presents Table Tennis
 *
 * IMA ADPCM: 4 bits for each of 16000 samples per second. The console uses a codec of its own, whose chips and tables are
 * not here; the game only carries the packets. Every packet can be decoded without the others.
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace xlive::voice {

constexpr size_t kPacketSamples = 192;                          // 12 ms
constexpr size_t kPacketHeaderSize = 4;                         // the first sample (2), the step, 0
constexpr size_t kPacketSize = kPacketHeaderSize + kPacketSamples / 2;     // what the game takes from the engine at once

using Samples = std::array<int16_t, kPacketSamples>;
using Packet = std::array<uint8_t, kPacketSize>;

class Encoder {
public:
    Packet Encode(const Samples& samples);

private:
    int m_value = 0;
    int m_step = 0;             // index into the table
};

/** False if the header makes no sense. */
bool Decode(const uint8_t* packet, Samples* samples);

}  // namespace xlive::voice
