/**
 * x3daudio.cpp — X3DAudio: how loud a sound with a position is in each speaker
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library.
 */
#include "x3daudio.hpp"

#include <cfloat>
#include <cmath>
#include <cstring>

namespace rage {
namespace {

constexpr float kTwoPi = 6.28318530717958647692f;  // as the angle of a channel: it holds the low frequencies
constexpr int32_t kNoSpeaker = -1;

struct Settings {
    uint32_t m_speakers;      // +0x00
    uint32_t m_speakerCount;  // +0x04
    float    m_speedOfSound;  // +0x08
};
Settings s_settings;  // @ 0x825E7894

struct Limits {
    int32_t m_lowFrequencySpeaker;  // +0x00  index of the speaker, or kNoSpeaker
    float   m_highestVelocity;      // +0x04  just below the speed of sound
};
Limits s_limits = {kNoSpeaker, -1.0f};  // @ 0x825B2340

/** @ 0x82481A00 | size: 0x40 */
float Length(const x3dVector* v) {
    return static_cast<float>(std::sqrt(static_cast<double>(v->x) * v->x +
                                        (static_cast<double>(v->z) * v->z + static_cast<double>(v->y) * v->y)));
}

/** @ 0x82481A40 | size: 0x28 */
float Dot(const x3dVector* a, const x3dVector* b) {
    return a->x * b->x + (a->z * b->z + a->y * b->y);
}

/** @ 0x82481A68 | size: 0x38 */
void Subtract(const x3dVector* a, const x3dVector* b, x3dVector* out) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}

/** @ 0x82481AA0 | size: 0x58 */
void Cross(const x3dVector* a, const x3dVector* b, x3dVector* out) {
    out->x = a->y * b->z - a->z * b->y;
    out->y = a->z * b->x - a->x * b->z;
    out->z = a->x * b->y - a->y * b->x;
}

/** @ 0x82480820 | size: 0x100 — the value of the last point is kept behind it. */
float EvaluateCurve(const x3dDistanceCurve* curve, float distanceScaler, float distance) {
    const float x = distance / distanceScaler;
    for (uint32_t i = 1; i < curve->m_count; ++i) {
        const x3dCurvePoint& to = curve->m_pPoints[i];
        if (to.m_distance > x) {
            const x3dCurvePoint& from = curve->m_pPoints[i - 1];
            return (to.m_value - from.m_value) / (to.m_distance - from.m_distance) * (x - from.m_distance) + from.m_value;
        }
    }
    return curve->m_pPoints[curve->m_count - 1].m_value;
}

/** The value of one of the emitter's curves, or of a line from `nearValue` to `farValue` if it has none. */
inline float EvaluateDistance(const x3dEmitter* emitter, x3dCurveKind kind, float distance, float nearValue, float farValue) {
    const x3dDistanceCurve* const pCurve = emitter->m_apCurves[kind];
    if (pCurve != nullptr) {
        return EvaluateCurve(pCurve, emitter->m_curveDistanceScaler, distance);
    }
    const x3dCurvePoint aPoints[2] = {{0.0f, nearValue}, {1.0f, farValue}};
    const x3dDistanceCurve line = {aPoints, 2};
    return EvaluateCurve(&line, emitter->m_curveDistanceScaler, distance);
}

/** @ 0x82480920 | size: 0x2A0 — the volume goes to the first places of the matrix, one for each channel. */
void ApplyDistance(const x3dEmitter* emitter, uint32_t flags, x3dDspSettings* settings) {
    const float distance = settings->m_distance;
    if (flags & kX3dCalculateLowPassDirect) {
        settings->m_lowPassDirect = EvaluateDistance(emitter, kX3dCurveLowPassDirect, distance, 0.0f, 0.25f);
    }
    if (flags & kX3dCalculateLowPassReverb) {
        settings->m_lowPassReverb = EvaluateDistance(emitter, kX3dCurveLowPassReverb, distance, 0.25f, 0.25f);
    }
    if (flags & kX3dCalculateReverb) {
        settings->m_reverbLevel = EvaluateDistance(emitter, kX3dCurveReverb, distance, 1.0f, 0.0f);
    }
    if (!(flags & kX3dCalculateMatrix)) {
        return;
    }

    const float volume = EvaluateDistance(emitter, kX3dCurveVolume, distance, 1.0f, 0.0f);
    if (emitter->m_channelCount == 1) {
        settings->m_pMatrix[0] = volume;
        return;
    }
    uint32_t channel = 0;
    for (; channel < emitter->m_channelCount && emitter->m_pChannelAzimuths[channel] != kTwoPi; ++channel) {
        settings->m_pMatrix[channel] = volume;
    }
    if (channel < emitter->m_channelCount) {
        const float lowFrequencyVolume = EvaluateDistance(emitter, kX3dCurveLowFrequency, distance, 1.0f, 0.0f);
        settings->m_pMatrix[channel] = lowFrequencyVolume;
        for (++channel; channel < emitter->m_channelCount; ++channel) {
            settings->m_pMatrix[channel] =
                emitter->m_pChannelAzimuths[channel] == kTwoPi ? lowFrequencyVolume : volume;
        }
    }
}

/** Between the values for the inside (position 0) and the outside (1) of the cone. */
inline float Blend(float inner, float outer, float position) {
    if (position == 0.0f) {
        return inner;
    }
    return position == 1.0f ? outer : (outer - inner) * position + inner;
}

/** @ 0x82480BC0 | size: 0x2F8 */
void ApplyCone(const x3dListener* listener, const x3dEmitter* emitter, uint32_t flags, x3dDspSettings* settings) {
    const x3dCone& cone = *emitter->m_pCone;
    float position = 0.0f;
    if (cone.m_outerAngle == 0.0f) {
        position = 1.0f;
    } else if (cone.m_innerAngle != kTwoPi && !(settings->m_distance <= FLT_EPSILON)) {
        x3dVector toListener;
        Subtract(&listener->m_position, &emitter->m_position, &toListener);
        const float cosine = Dot(&toListener, &emitter->m_front) / settings->m_distance;
        const float innerCosine = static_cast<float>(std::cos(static_cast<double>(cone.m_innerAngle * 0.5f)));
        if (!(cosine >= innerCosine)) {
            const float outerCosine = static_cast<float>(std::cos(static_cast<double>(cone.m_outerAngle * 0.5f)));
            position = cosine <= outerCosine ? 1.0f : (cosine - innerCosine) / (outerCosine - innerCosine);
        }
    }

    if (flags & kX3dCalculateMatrix) {
        settings->m_pMatrix[0] *= Blend(cone.m_innerVolume, cone.m_outerVolume, position);
    }
    const float lowPass = Blend(cone.m_innerLowPass, cone.m_outerLowPass, position);
    if (flags & kX3dCalculateLowPassDirect) {
        settings->m_lowPassDirect *= lowPass;
    }
    if (flags & kX3dCalculateLowPassReverb) {
        settings->m_lowPassReverb *= lowPass;
    }
    if (flags & kX3dCalculateReverb) {
        settings->m_reverbLevel *= Blend(cone.m_innerReverb, cone.m_outerReverb, position);
    }
}

inline float ClampVelocity(float velocity) {
    if (velocity > s_limits.m_highestVelocity) {
        return s_limits.m_highestVelocity;
    }
    return velocity < -s_limits.m_highestVelocity ? -s_limits.m_highestVelocity : velocity;
}

/** @ 0x82480EB8 | size: 0xF8 */
void CalculateDoppler(const x3dListener* listener, const x3dEmitter* emitter, x3dDspSettings* settings) {
    float factor = 1.0f;
    float listenerVelocity = 0.0f;
    float emitterVelocity = 0.0f;
    if (settings->m_distance > FLT_EPSILON) {
        x3dVector toListener;
        Subtract(&listener->m_position, &emitter->m_position, &toListener);
        listenerVelocity = Dot(&toListener, &listener->m_velocity) / settings->m_distance;
        emitterVelocity = Dot(&toListener, &emitter->m_velocity) / settings->m_distance;
        const float listenerPart = ClampVelocity(emitter->m_dopplerScaler * listenerVelocity);
        const float emitterPart = ClampVelocity(emitter->m_dopplerScaler * emitterVelocity);
        factor = (s_settings.m_speedOfSound - listenerPart) / (s_settings.m_speedOfSound - emitterPart);
    }
    settings->m_dopplerFactor = factor;
    settings->m_listenerVelocity = listenerVelocity;
    settings->m_emitterVelocity = emitterVelocity;
}

/**
 * @ 0x82480FB0 | size: 0x440
 *
 * Shares the volume of a channel, which is in the first row of the matrix, between the two speakers around `angle`.
 */
void PanToSpeakers(float angle, x3dDspSettings* settings, uint32_t channel) {
    constexpr double kPi = 3.14159265358979323846f;
    constexpr double kHalfPi = 1.57079632679489661923f;
    constexpr double kQuarterPi = 0.78539816339744830962f;
    constexpr double kNoAngle = 42.0;    // for the low frequencies: far from every angle
    const double aStereo[2] = {-kHalfPi, kHalfPi};
    const double aSurround[6] = {-kQuarterPi, kQuarterPi, 0.0, kNoAngle, -3.0 * kQuarterPi, 3.0 * kQuarterPi};
    const uint32_t speakerCount = s_settings.m_speakerCount;
    const double* pAngles = nullptr;
    if (speakerCount == 2) {
        pAngles = aStereo;
    } else if (speakerCount == 6) {
        pAngles = aSurround;
    }

    int32_t left = kNoSpeaker;
    int32_t right = kNoSpeaker;
    double toLeft = -4.0;    // more than half a turn
    double toRight = 4.0;
    for (uint32_t i = 0; i < speakerCount; ++i) {
        double difference = angle - pAngles[i];
        if (difference > kPi) {
            difference -= 2.0 * kPi;
        } else if (difference < -kPi) {
            difference += 2.0 * kPi;
        }
        if (difference <= 0.0 && difference > toLeft) {
            left = static_cast<int32_t>(i);
            toLeft = difference;
        } else if (difference >= 0.0 && difference < toRight) {
            right = static_cast<int32_t>(i);
            toRight = difference;
        }
    }
    if (toLeft < 0.0) {
        toLeft = -toLeft;
    }
    if (toRight < 0.0) {
        toRight = -toRight;
    }
    if (left == kNoSpeaker || right == kNoSpeaker) {
        left = 0;
        right = 0;
    }

    const float volume = settings->m_pMatrix[channel];
    for (uint32_t i = 0; i < settings->m_destinationChannels; ++i) {
        settings->m_pMatrix[i * settings->m_sourceChannels + channel] = 0.0f;
    }
    if (toLeft < FLT_EPSILON) {
        settings->m_pMatrix[left * settings->m_sourceChannels + channel] = volume;
    } else if (toRight < FLT_EPSILON) {
        settings->m_pMatrix[right * settings->m_sourceChannels + channel] = volume;
    } else {
        const float ratio = static_cast<float>(std::tan(toLeft * kHalfPi / (toRight + toLeft)));
        const float leftVolume = volume / (ratio + 1.0f);
        settings->m_pMatrix[left * settings->m_sourceChannels + channel] = leftVolume;
        settings->m_pMatrix[right * settings->m_sourceChannels + channel] = ratio * leftVolume;
    }
}

inline bool IsNearZero(float value) {
    return value <= FLT_EPSILON && value >= -FLT_EPSILON;
}

/** The place of a channel: `offset`, turned by the angle of the channel around the emitter's top. */
inline x3dVector GetChannelPosition(const x3dEmitter* emitter, const x3dVector& offset, float azimuth) {
    const float cosine = static_cast<float>(std::cos(static_cast<double>(azimuth)));
    const float sine = static_cast<float>(std::sin(static_cast<double>(azimuth)));
    const float rest = 1.0f - cosine;
    const x3dVector& top = emitter->m_top;
    const float xy = top.y * top.x * rest;
    const float xz = top.x * top.z * rest;
    const float yz = top.y * top.z * rest;
    const float xSine = top.x * sine;
    const float ySine = top.y * sine;
    const float zSine = top.z * sine;
    return {(ySine + xz) * offset.z + ((top.x * top.x * rest + cosine) * offset.x + (xy - zSine) * offset.y) +
                emitter->m_position.x,
            (zSine + xy) * offset.x + ((top.y * top.y * rest + cosine) * offset.y + (yz - xSine) * offset.z) +
                emitter->m_position.y,
            (xz - ySine) * offset.x + ((top.z * top.z * rest + cosine) * offset.z + (xSine + yz) * offset.y) +
                emitter->m_position.z};
}

/** @ 0x824813F0 | size: 0x398 */
void CalculateMatrix(const x3dListener* listener, const x3dEmitter* emitter, x3dDspSettings* settings) {
    const x3dVector front = listener->m_front;
    x3dVector right;
    x3dVector top;    // not used
    Cross(&listener->m_top, &front, &right);
    Cross(&front, &right, &top);

    x3dVector offset = {0.0f, 0.0f, 0.0f};
    if (emitter->m_channelCount > 1) {
        offset.x = emitter->m_front.x * emitter->m_channelRadius;
        offset.y = emitter->m_front.y * emitter->m_channelRadius;
        offset.z = emitter->m_front.z * emitter->m_channelRadius;
    }

    for (uint32_t channel = 0; channel < emitter->m_channelCount; ++channel) {
        const int32_t lowFrequencySpeaker = s_limits.m_lowFrequencySpeaker;
        const bool hasAngle = emitter->m_channelCount > 1;
        if (hasAngle && emitter->m_pChannelAzimuths[channel] == kTwoPi) {
            const float volume = settings->m_pMatrix[channel];
            for (uint32_t i = 0; i < settings->m_destinationChannels; ++i) {
                settings->m_pMatrix[settings->m_sourceChannels * i + channel] = 0.0f;
            }
            if (lowFrequencySpeaker != kNoSpeaker) {
                settings->m_pMatrix[settings->m_sourceChannels * lowFrequencySpeaker + channel] = volume;
            }
            continue;
        }

        const x3dVector position =
            hasAngle ? GetChannelPosition(emitter, offset, emitter->m_pChannelAzimuths[channel]) : emitter->m_position;
        x3dVector direction;
        Subtract(&position, &listener->m_position, &direction);
        const float toRight = direction.x * right.x + (direction.z * right.z + direction.y * right.y);
        const float toFront = front.x * direction.x + (front.z * direction.z + front.y * direction.y);
        if (!IsNearZero(toRight) || !IsNearZero(toFront)) {
            PanToSpeakers(static_cast<float>(std::atan2(static_cast<double>(toRight), static_cast<double>(toFront))),
                          settings, channel);
            continue;
        }
        // At the listener, or straight above or below: the same in all speakers.
        uint32_t speakerCount = settings->m_destinationChannels;
        if (lowFrequencySpeaker != kNoSpeaker) {
            --speakerCount;
        }
        const float volume = settings->m_pMatrix[channel] / static_cast<float>(speakerCount);
        for (uint32_t i = 0; i < settings->m_destinationChannels; ++i) {
            settings->m_pMatrix[settings->m_sourceChannels * i + channel] =
                static_cast<int32_t>(i) == lowFrequencySpeaker ? 0.0f : volume;
        }
    }
}

/** @ 0x82481788 | size: 0x198 — how much later one ear hears the sound than the other; only for two speakers. */
void CalculateDelay(const x3dListener* listener, const x3dEmitter* emitter, x3dDspSettings* settings) {
    const x3dVector front = listener->m_front;
    x3dVector right;
    x3dVector top;    // not used
    Cross(&listener->m_top, &front, &right);
    Cross(&front, &right, &top);

    const x3dVector position = emitter->m_position;
    x3dVector direction;
    Subtract(&position, &listener->m_position, &direction);
    const float toRight = direction.x * right.x + (direction.z * right.z + direction.y * right.y);
    const float toFront = front.x * direction.x + (front.z * direction.z + front.y * direction.y);
    if (IsNearZero(toRight) && IsNearZero(toFront)) {
        settings->m_pDelayTimes[0] = 0.0f;
        settings->m_pDelayTimes[1] = 0.0f;
        return;
    }
    const float angle = static_cast<float>(std::atan2(static_cast<double>(toRight), static_cast<double>(toFront)));
    if (toRight > 0.0f) {
        settings->m_pDelayTimes[0] = static_cast<float>(std::sin(static_cast<double>(angle)));
        settings->m_pDelayTimes[1] = 0.0f;
    } else {
        settings->m_pDelayTimes[0] = 0.0f;
        settings->m_pDelayTimes[1] = static_cast<float>(std::sin(static_cast<double>(-angle)));
    }
}

}  // namespace

/** X3DAudioInitialize @ 0x824807A8 | size: 0x78 */
void x3dInitialize(uint32_t speakers, float speedOfSound) {
    constexpr uint32_t kLowFrequency = 0x8;
    s_settings.m_speakers = speakers;
    s_settings.m_speedOfSound = speedOfSound;
    s_limits.m_lowFrequencySpeaker = kNoSpeaker;
    if (speakers & kLowFrequency) {
        s_limits.m_lowFrequencySpeaker =
            static_cast<int32_t>((speakers >> 2 & 1) + (speakers >> 1 & 1) + (speakers & 1));
    }

    uint32_t count = 0;
    do {
        speakers &= speakers - 1;
        ++count;
    } while (speakers != 0);
    s_settings.m_speakerCount = count;

    // The next smaller number.
    uint32_t bits;
    std::memcpy(&bits, &speedOfSound, sizeof(bits));
    --bits;
    std::memcpy(&s_limits.m_highestVelocity, &bits, sizeof(bits));
}

/** X3DAudioCalculate @ 0x82481920 | size: 0xE0 */
void x3dCalculate(const x3dListener* listener, const x3dEmitter* emitter, uint32_t flags, x3dDspSettings* settings) {
    constexpr uint32_t kNeedsDistance =
        kX3dCalculateMatrix | kX3dCalculateLowPassDirect | kX3dCalculateLowPassReverb | kX3dCalculateReverb;
    x3dVector toListener;
    Subtract(&listener->m_position, &emitter->m_position, &toListener);
    settings->m_distance = Length(&toListener);
    if (flags & kNeedsDistance) {
        ApplyDistance(emitter, flags, settings);
        if (emitter->m_channelCount == 1 && emitter->m_pCone != nullptr) {
            ApplyCone(listener, emitter, flags, settings);
        }
        if (flags & kX3dCalculateMatrix) {
            CalculateMatrix(listener, emitter, settings);
        }
    }
    if (flags & kX3dCalculateDelay) {
        CalculateDelay(listener, emitter, settings);
    }
    if (flags & kX3dCalculateDoppler) {
        CalculateDoppler(listener, emitter, settings);
    }
}

}  // namespace rage
