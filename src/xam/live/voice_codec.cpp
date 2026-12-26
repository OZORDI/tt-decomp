/**
 * voice_codec.cpp - makes voices small enough for the network
 * Rockstar Presents Table Tennis
 */
#include "xam/live/voice_codec.hpp"

#include <algorithm>

namespace xlive::voice {
namespace {

constexpr int kStepCount = 89;

/** The steps of IMA ADPCM: each is a tenth larger than the one before. */
const std::array<int, kStepCount>& GetSteps() {
    static const std::array<int, kStepCount> s_steps = {
        7,    8,    9,    10,   11,   12,   13,   14,    16,    17,    19,    21,    23,    25,    28,    31,    34,   37,
        41,   45,   50,   55,   60,   66,   73,   80,    88,    97,    107,   118,   130,   143,   157,   173,   190,  209,
        230,  253,  279,  307,  337,  371,  408,  449,   494,   544,   598,   658,   724,   796,   876,   963,   1060, 1166,
        1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894, 6484,
        7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    return s_steps;
}

/** What both sides do with a code of 4 bits. */
void Apply(uint8_t code, int& value, int& step) {
    constexpr int kChanges[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
    const int size = GetSteps()[static_cast<size_t>(step)];
    const int difference = (size >> 3) + ((code & 4) != 0 ? size : 0) + ((code & 2) != 0 ? size >> 1 : 0) +
                           ((code & 1) != 0 ? size >> 2 : 0);
    value = std::clamp((code & 8) != 0 ? value - difference : value + difference, -32768, 32767);
    step = std::clamp(step + kChanges[code & 7], 0, kStepCount - 1);
}

uint8_t GetCode(int sample, int value, int step) {
    int size = GetSteps()[static_cast<size_t>(step)];
    int difference = sample - value;
    uint8_t code = 0;
    if (difference < 0) {
        code = 8;
        difference = -difference;
    }
    for (uint8_t bit = 4; bit != 0; bit >>= 1, size >>= 1) {
        if (difference >= size) {
            code |= bit;
            difference -= size;
        }
    }
    return code;
}

}  // namespace

Packet Encoder::Encode(const Samples& samples) {
    Packet packet = {};
    m_value = samples[0];
    packet[0] = static_cast<uint8_t>(m_value);
    packet[1] = static_cast<uint8_t>(m_value >> 8);
    packet[2] = static_cast<uint8_t>(m_step);
    for (size_t i = 0; i < samples.size(); ++i) {
        const uint8_t code = GetCode(samples[i], m_value, m_step);
        Apply(code, m_value, m_step);
        packet[kPacketHeaderSize + i / 2] |= static_cast<uint8_t>(i % 2 == 0 ? code : code << 4);
    }
    return packet;
}

bool Decode(const uint8_t* packet, Samples* samples) {
    int value = static_cast<int16_t>(packet[0] | packet[1] << 8);
    int step = packet[2];
    if (step >= kStepCount) {
        return false;
    }
    for (size_t i = 0; i < samples->size(); ++i) {
        const uint8_t codes = packet[kPacketHeaderSize + i / 2];
        Apply(i % 2 == 0 ? codes & 0xF : codes >> 4, value, step);
        (*samples)[i] = static_cast<int16_t>(value);
    }
    return true;
}

}  // namespace xlive::voice
