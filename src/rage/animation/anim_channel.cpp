/**
 * anim_channel.cpp - channels that store every key frame, or only one value
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_channel.hpp"

#include "rage/animation/anim_math.hpp"
#include "rage/fiStreamBuf.h"
#include "rage/io/fiSerialize.hpp"

#include <cmath>
#include <cstring>
#include <new>

namespace {

float Larger(float a, float b) {
    return a - b >= 0.0f ? a : b;
}

}  // namespace

// ── AnimArchive ─────────────────────────────────────────────────────────────

void AnimArchive::Byte(uint8_t& value) {
    if (IsLoading()) {
        fiStreamBuf_Read(m_stream, &value, 1);
    } else {
        fiStreamBuf_Write(m_stream, &value, 1);
    }
}

/** AnimArchive::Short @ 0x82244D38 | size: 0x80 */
void AnimArchive::Short(uint16_t& value) {
    if (IsLoading()) {
        rage::fiStreamBuf_ReadShorts(m_stream, &value, 1);
    } else {
        const uint8_t bytes[2] = {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8)};
        fiStreamBuf_Write(m_stream, bytes, 2);
    }
}

void AnimArchive::Int(uint32_t& value) {
    if (IsLoading()) {
        rage::fiStreamBuf_ReadInts(m_stream, &value, 1);
    } else {
        rage::fiStreamBuf_WriteInts(m_stream, &value, 1);
    }
}

void AnimArchive::Float(float& value) {
    if (IsLoading()) {
        rage::fiStreamBuf_ReadInts(m_stream, &value, 1);
    } else {
        rage::fiStreamBuf_WriteInts(m_stream, &value, 1);
    }
}

/** AnimArchive::Vector @ 0x82244DB8 | size: 0xE8 */
void AnimArchive::Vector(float* value) {
    for (int lane = 0; lane < 3; ++lane) {
        Float(value[lane]);
    }
}

/** AnimArchive::Quaternion @ 0x82244EA0 | size: 0x124 */
void AnimArchive::Quaternion(float* value) {
    for (int lane = 0; lane < 4; ++lane) {
        Float(value[lane]);
    }
}

// ── AnimChannel ─────────────────────────────────────────────────────────────

/** AnimChannel::Create @ 0x82244FC8 | size: 0x2B0 */
AnimChannel* AnimChannel::Create(uint8_t type) {
    switch (type) {
    case kRawFloat:
        return new AnimChannelRawFloat;
    case kRawVector:
        return new AnimChannelRawVector;
    case kRawQuaternion:
        return new AnimChannelRawQuaternion;
    case kStaticFloat:
        return new AnimChannelStaticFloat;
    case kCurveFloat:
        return new AnimChannelCurveFloat;
    case kQuantizeFloat:
        return new AnimChannelQuantizeFloat;
    case kRawInt:
        return new AnimChannelRawInt;
    case kRawBool:
        return new AnimChannelRawBool;
    case kStaticQuaternion:
        return new AnimChannelStaticQuaternion;
    default:
        return nullptr;
    }
}

/**
 * AnimChannel::Restore @ 0x82245278 | size: 0x250
 *
 * The vtable pointer of the loaded channel means nothing yet, so the class
 * follows from m_type.
 */
void AnimChannel::Restore(AnimChannel* channel, const rage::ResourceMap& map) {
    switch (channel->m_type) {
    case kRawFloat:
        new (channel) AnimChannelRawFloat(map);
        break;
    case kRawVector:
        new (channel) AnimChannelRawVector(map);
        break;
    case kRawQuaternion:
        new (channel) AnimChannelRawQuaternion(map);
        break;
    case kStaticFloat:
        new (channel) AnimChannelStaticFloat(map);
        break;
    case kCurveFloat:
        new (channel) AnimChannelCurveFloat(map);
        break;
    case kQuantizeFloat:
        new (channel) AnimChannelQuantizeFloat(map);
        break;
    case kRawInt:
        new (channel) AnimChannelRawInt(map);
        break;
    case kRawBool:
        new (channel) AnimChannelRawBool(map);
        break;
    case kStaticQuaternion:
        new (channel) AnimChannelStaticQuaternion(map);
        break;
    }
}

AnimKeyTime::AnimKeyTime(float time) {
    m_frame = static_cast<int>(static_cast<float>(std::floor(static_cast<double>(time))));
    m_fraction = time - static_cast<float>(m_frame);
    if (m_fraction > kAnimKeyAfter) {
        ++m_frame;
        m_fraction = 0.0f;
    }
}

// ── AnimChannelRawFloat ─────────────────────────────────────────────────────

/** AnimChannelRawFloat::RestoreInPlace @ 0x822454C8 | size: 0x58 [vtable slot 1] */
void AnimChannelRawFloat::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) AnimChannelRawFloat(map);
}

/** AnimChannelRawFloat::Clone @ 0x82244088 | size: 0xF8 [vtable slot 2] */
AnimChannel* AnimChannelRawFloat::Clone() const {
    return new AnimChannelRawFloat(*this);
}

/** AnimChannelRawFloat::GetFloat @ 0x82245520 | size: 0x130 [vtable slot 5] */
void AnimChannelRawFloat::GetFloat(float time, float* out) const {
    const AnimKeyTime key(time);
    const int count = m_values.GetCount();
    const float value = m_values[AnimKeyIndex(key.m_frame, count)];
    if (key.IsBetweenKeys()) {
        const float next = m_values[AnimKeyIndex(key.m_frame + 1, count)];
        *out = (next - value) * key.m_fraction + value;
    } else {
        *out = value;
    }
}

/** AnimChannelRawFloat::SetFloats @ 0x82245650 | size: 0x104 [vtable slot 8] */
bool AnimChannelRawFloat::SetFloats(const float* values, int count, int skip, float /*tolerance*/) {
    m_values.Reset();
    m_values.Resize(count);
    for (int i = 0; i < count; ++i) {
        m_values[i] = values[i * (skip + 1)];
    }
    return true;
}

/** AnimChannelRawFloat::Serialize @ 0x82245758 | size: 0xC8 [vtable slot 14] */
void AnimChannelRawFloat::Serialize(AnimArchive& archive) {
    uint16_t count = m_values.GetCount();
    archive.Short(count);
    if (archive.IsLoading()) {
        m_values.Resize(count);
    }
    for (uint16_t i = 0; i < count; ++i) {
        archive.Float(m_values[i]);
    }
}

// ── AnimChannelRawVector ────────────────────────────────────────────────────

/** AnimChannelRawVector::RestoreInPlace @ 0x82245820 | size: 0x58 [vtable slot 1] */
void AnimChannelRawVector::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) AnimChannelRawVector(map);
}

/** AnimChannelRawVector::Clone @ 0x822441F8 | size: 0xAC [vtable slot 2] */
AnimChannel* AnimChannelRawVector::Clone() const {
    return new AnimChannelRawVector(*this);
}

/** AnimChannelRawVector::GetVector @ 0x82245878 | size: 0x164 [vtable slot 3] */
void AnimChannelRawVector::GetVector(float time, float* out) const {
    const AnimKeyTime key(time);
    const int count = m_values.GetCount();
    const float* value = m_values[AnimKeyIndex(key.m_frame, count)].m_lanes;
    if (key.IsBetweenKeys()) {
        const float* next = m_values[AnimKeyIndex(key.m_frame + 1, count)].m_lanes;
        for (int lane = 0; lane < 3; ++lane) {
            out[lane] = (next[lane] - value[lane]) * key.m_fraction + value[lane];
        }
    } else {
        std::memcpy(out, value, sizeof(AnimChannelLanes));
    }
}

/** AnimChannelRawVector::SetVectors @ 0x822459E0 | size: 0x78 [vtable slot 9] */
bool AnimChannelRawVector::SetVectors(const float* values, int count, float /*tolerance*/) {
    m_values.Reset();
    m_values.Resize(count);
    for (int i = 0; i < count; ++i) {
        std::memcpy(m_values[i].m_lanes, &values[i * 4], sizeof(AnimChannelLanes));
    }
    return true;
}

/** AnimChannelRawVector::Serialize @ 0x82245A58 | size: 0x98 [vtable slot 14] */
void AnimChannelRawVector::Serialize(AnimArchive& archive) {
    uint16_t count = m_values.GetCount();
    archive.Short(count);
    if (archive.IsLoading()) {
        m_values.Resize(count);
    }
    for (uint16_t i = 0; i < count; ++i) {
        archive.Vector(m_values[i].m_lanes);
    }
}

// ── AnimChannelRawQuaternion ────────────────────────────────────────────────

/** AnimChannelRawQuaternion::RestoreInPlace @ 0x82245AF0 | size: 0x58 [vtable slot 1] */
void AnimChannelRawQuaternion::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) AnimChannelRawQuaternion(map);
}

/** AnimChannelRawQuaternion::Clone @ 0x82244320 | size: 0x78 [vtable slot 2] */
AnimChannel* AnimChannelRawQuaternion::Clone() const {
    return new AnimChannelRawQuaternion(*this);
}

/** AnimChannelRawQuaternion::GetQuaternion @ 0x82245B48 | size: 0x18C [vtable slot 4] */
void AnimChannelRawQuaternion::GetQuaternion(float time, float* out) const {
    const AnimKeyTime key(time);
    const int count = m_values.GetCount();
    const float* value = m_values[AnimKeyIndex(key.m_frame, count)].m_lanes;
    if (key.IsBetweenKeys()) {
        const float* next = m_values[AnimKeyIndex(key.m_frame + 1, count)].m_lanes;
        for (int lane = 0; lane < 4; ++lane) {
            out[lane] = (next[lane] - value[lane]) * key.m_fraction + value[lane];
        }
        Quat_Normalize(out);
    } else {
        std::memcpy(out, value, sizeof(AnimChannelLanes));
    }
}

/**
 * AnimChannelRawQuaternion::SetQuaternions @ 0x82245CD8 | size: 0x340 [vtable slot 10]
 *
 * Gives each quaternion the sign that is nearer to the one before.
 */
bool AnimChannelRawQuaternion::SetQuaternions(const float* values, int count, float /*tolerance*/) {
    m_values.Reset();
    m_values.Resize(count);
    for (int i = 0; i < count; ++i) {
        float* value = m_values[i].m_lanes;
        std::memcpy(value, &values[i * 4], sizeof(AnimChannelLanes));
        if (i == 0) {
            continue;
        }
        const float* previous = m_values[i - 1].m_lanes;
        const float dot = value[0] * previous[0] + (previous[3] * value[3] + (previous[1] * value[1] + previous[2] * value[2]));
        if (dot < 0.0f) {
            for (int lane = 0; lane < 4; ++lane) {
                value[lane] = -value[lane];
            }
        }
    }
    return true;
}

/** AnimChannelRawQuaternion::Serialize @ 0x82246028 | size: 0x98 [vtable slot 14] */
void AnimChannelRawQuaternion::Serialize(AnimArchive& archive) {
    uint16_t count = m_values.GetCount();
    archive.Short(count);
    if (archive.IsLoading()) {
        m_values.Resize(count);
    }
    for (uint16_t i = 0; i < count; ++i) {
        archive.Quaternion(m_values[i].m_lanes);
    }
}

// ── AnimChannelRawInt ───────────────────────────────────────────────────────

/** AnimChannelRawInt::RestoreInPlace @ 0x822460C0 | size: 0x58 [vtable slot 1] */
void AnimChannelRawInt::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) AnimChannelRawInt(map);
}

/** AnimChannelRawInt::Clone @ 0x822444F8 | size: 0xAC [vtable slot 2] */
AnimChannel* AnimChannelRawInt::Clone() const {
    return new AnimChannelRawInt(*this);
}

/** AnimChannelRawInt::GetInt @ 0x82246118 | size: 0x64 [vtable slot 6] */
void AnimChannelRawInt::GetInt(float time, int32_t* out) const {
    *out = m_values[AnimKeyIndex(static_cast<int>(time + 0.5f), m_values.GetCount())];
}

/** AnimChannelRawInt::SetInts @ 0x82246180 | size: 0x78 [vtable slot 11] */
bool AnimChannelRawInt::SetInts(const int32_t* values, int count) {
    m_values.Reset();
    m_values.Resize(count);
    for (int i = 0; i < count; ++i) {
        m_values[i] = values[i];
    }
    return true;
}

/** AnimChannelRawInt::Serialize [vtable slot 14]. The original shares 0x82245758 with AnimChannelRawFloat. */
void AnimChannelRawInt::Serialize(AnimArchive& archive) {
    uint16_t count = m_values.GetCount();
    archive.Short(count);
    if (archive.IsLoading()) {
        m_values.Resize(count);
    }
    for (uint16_t i = 0; i < count; ++i) {
        archive.Int(reinterpret_cast<uint32_t&>(m_values[i]));
    }
}

// ── AnimChannelRawBool ──────────────────────────────────────────────────────

/** AnimChannelRawBool::RestoreInPlace @ 0x82246208 | size: 0x58 [vtable slot 1] */
void AnimChannelRawBool::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) AnimChannelRawBool(map);
}

/** AnimChannelRawBool::Clone @ 0x82244620 | size: 0xF0 [vtable slot 2] */
AnimChannel* AnimChannelRawBool::Clone() const {
    return new AnimChannelRawBool(*this);
}

/**
 * AnimChannelRawBool::GetBool @ 0x82246260 | size: 0x64 [vtable slot 7]
 *
 * Errors of the original: the byte is masked with the number of the bit in
 * place of 1 << bit, and the largest index lies one after the array.
 */
void AnimChannelRawBool::GetBool(float time, bool* out) const {
    int frame = static_cast<int>(time + 0.5f);
    if (frame < 0) {
        frame = 0;
    }
    const int byte = frame >> 3;
    const int count = m_values.GetCount();
    *out = (m_values[byte < count ? byte : count] & frame & 7) != 0;
}

/**
 * AnimChannelRawBool::SetBools @ 0x822462C8 | size: 0x1D4 [vtable slot 12]
 *
 * The last value fills up the last byte.
 */
bool AnimChannelRawBool::SetBools(const bool* values, int count) {
    m_values.Reset();
    const int byteCount = static_cast<int>(static_cast<unsigned int>(count) >> 3) + ((count & 7) != 0 ? 1 : 0);
    if (byteCount <= 0) {
        return true;
    }
    m_values.Resize(byteCount);

    int frame = 0;
    for (int byte = 0; byte < byteCount; ++byte) {
        for (int bit = 0; bit < 8; ++bit) {
            if (values[frame]) {
                m_values[byte] |= static_cast<uint8_t>(1 << bit);
            } else {
                m_values[byte] &= static_cast<uint8_t>(~(1 << bit));
            }
            frame = frame + 1 < count - 1 ? frame + 1 : count - 1;
        }
    }
    return true;
}

/** AnimChannelRawBool::Serialize @ 0x822464B0 | size: 0xC4 [vtable slot 14] */
void AnimChannelRawBool::Serialize(AnimArchive& archive) {
    uint16_t count = m_values.GetCount();
    archive.Short(count);
    if (archive.IsLoading()) {
        m_values.Resize(count);
    }
    for (uint16_t i = 0; i < count; ++i) {
        archive.Byte(m_values[i]);
    }
}

// ── AnimChannelStaticFloat ──────────────────────────────────────────────────

/** AnimChannelStaticFloat::RestoreInPlace @ 0x82246578 | size: 0x18 [vtable slot 1] */
void AnimChannelStaticFloat::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) AnimChannelStaticFloat(map);
}

/** AnimChannelStaticFloat::Clone @ 0x82244788 | size: 0xA8 [vtable slot 2] */
AnimChannel* AnimChannelStaticFloat::Clone() const {
    return new AnimChannelStaticFloat(*this);
}

/** AnimChannelStaticFloat::SetFloats @ 0x822465A0 | size: 0x5C [vtable slot 8] */
bool AnimChannelStaticFloat::SetFloats(const float* values, int count, int skip, float tolerance) {
    m_value = values[0];
    for (int i = 1; i < count; ++i) {
        const float difference = m_value - values[i * (skip + 1)];
        if (difference * difference > tolerance * tolerance) {
            return false;
        }
    }
    return true;
}

/** AnimChannelStaticFloat::Serialize @ 0x82246600 | size: 0x3C [vtable slot 14] */
void AnimChannelStaticFloat::Serialize(AnimArchive& archive) {
    archive.Float(m_value);
}

// ── AnimChannelStaticQuaternion ─────────────────────────────────────────────

/** AnimChannelStaticQuaternion::RestoreInPlace @ 0x82246640 | size: 0x18 [vtable slot 1] */
void AnimChannelStaticQuaternion::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) AnimChannelStaticQuaternion(map);
}

/** AnimChannelStaticQuaternion::Clone @ 0x82244830 | size: 0xC8 [vtable slot 2] */
AnimChannel* AnimChannelStaticQuaternion::Clone() const {
    return new AnimChannelStaticQuaternion(*this);
}

/** AnimChannelStaticQuaternion::GetQuaternion @ 0x82246658 | size: 0x18 [vtable slot 4] */
void AnimChannelStaticQuaternion::GetQuaternion(float /*time*/, float* out) const {
    std::memcpy(out, m_value.m_lanes, sizeof(m_value));
}

/** AnimChannelStaticQuaternion::SetQuaternions @ 0x82246670 | size: 0xB0 [vtable slot 10] */
bool AnimChannelStaticQuaternion::SetQuaternions(const float* values, int count, float tolerance) {
    std::memcpy(m_value.m_lanes, values, sizeof(m_value));
    for (int i = 1; i < count; ++i) {
        float squares[4];
        for (int lane = 0; lane < 4; ++lane) {
            const float difference = m_value.m_lanes[lane] - values[i * 4 + lane];
            squares[lane] = difference * difference;
        }
        const float largest = Larger(Larger(squares[0], squares[1]), Larger(squares[2], squares[3]));
        if (largest > tolerance * tolerance) {
            return false;
        }
    }
    return true;
}

/** AnimChannelStaticQuaternion::Serialize @ 0x82246720 | size: 0x10 [vtable slot 14] */
void AnimChannelStaticQuaternion::Serialize(AnimArchive& archive) {
    archive.Quaternion(m_value.m_lanes);
}
