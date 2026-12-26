/**
 * xact_volumes.hpp — XACT: what the volumes of the banks mean
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cmath>
#include <cstdint>

namespace xact {

/** A table with one entry for each volume index, filled by the compiler. */
template <typename T>
struct VolumeTable {
    T m_values[256] = {};

    constexpr const T& operator[](int index) const { return m_values[index]; }
};

/** The gain of a volume index: its square, so that 255 is +6 dB. */
constexpr double VolumeGain(int index) {
    constexpr double kHighestGain = 1.9952623149688795;    // 10^(6 / 20)
    return index / 255.0 * (index / 255.0) * kHighestGain;
}

/** The logarithm to base 10 for values from 0 to 2, not 0 itself. The one of the library cannot run in the compiler. */
constexpr double CompileTimeLog10(double value) {
    constexpr double kLogOf2 = 0.69314718055994531;
    constexpr double kLogOf10 = 2.3025850929940457;

    double sum = 0.0;
    for (; value < 0.75; value *= 2.0) {
        sum -= kLogOf2;
    }
    // ln(x) = 2 * (y + y^3 / 3 + y^5 / 5 ...) with y = (x - 1) / (x + 1)
    const double ratio = (value - 1.0) / (value + 1.0);
    double power = ratio;
    for (int exponent = 1; exponent < 60; exponent += 2) {
        sum += 2.0 * power / exponent;
        power *= ratio * ratio;
    }
    return sum / kLogOf10;
}

constexpr VolumeTable<float> MakeTrackVolumes() {
    VolumeTable<float> table;
    for (int index = 0; index < 256; ++index) {
        // The original holds these numbers rounded to 9 decimals, the smallest one to 10.
        const double scale = index == 1 ? 1e10 : 1e9;
        table.m_values[index] =
            static_cast<float>(static_cast<double>(static_cast<int64_t>(VolumeGain(index) * scale + 0.5)) / scale);
    }
    return table;
}

constexpr VolumeTable<int32_t> MakeVolumeLevels() {
    constexpr int32_t kSilence = -9600;

    VolumeTable<int32_t> table;
    table.m_values[0] = kSilence;
    for (int index = 1; index < 256; ++index) {
        const double level = 2000.0 * CompileTimeLog10(VolumeGain(index));
        table.m_values[index] = static_cast<int32_t>(level < 0.0 ? level - 0.5 : level + 0.5);
    }
    return table;
}

/** Volume index to gain. The original has it three times: @ 0x820050A0 for tracks, @ 0x82004AB0 for sounds, @ 0x82003EC8 for categories. */
inline constexpr VolumeTable<float> kTrackVolumes = MakeTrackVolumes();

/** The same volumes in hundredths of a decibel, @ 0x82004610. An event that varies its volume does it with these. */
inline constexpr VolumeTable<int32_t> kVolumeLevels = MakeVolumeLevels();

/** 1/100 dB to a factor. The most is 64 dB. */
inline float LevelToFactor(float level) {
    constexpr int32_t kMaxLevel = 6400;

    int32_t hundredths = static_cast<int32_t>(level);
    if (hundredths > kMaxLevel) {
        hundredths = kMaxLevel;
    }
    return static_cast<float>(std::pow(10.0, hundredths * 0.0005));
}

/** 1/100 semitones to octaves, at most two up or down. */
inline float CentsToPitch(float cents) {
    constexpr int16_t kMaxCents = 2400;

    const auto rounded = static_cast<int16_t>(static_cast<int32_t>(cents));
    if (rounded >= kMaxCents) {
        return 2.0f;
    }
    if (rounded <= -kMaxCents) {
        return -2.0f;
    }
    return static_cast<float>(rounded) * (1.0f / 1200.0f);
}

/** Octaves to 1/100 semitones. */
uint16_t PitchToCents(float pitch);  // @ 0x82452278

}  // namespace xact
