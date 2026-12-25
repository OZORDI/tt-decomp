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
        fiStream_Read(m_stream, &value, 1);
    } else {
        fiStream_Write(m_stream, &value, 1);
    }
}

/** AnimArchive::Short @ 0x82244D38 | size: 0x80 */
void AnimArchive::Short(uint16_t& value) {
    if (IsLoading()) {
        rage::fiStream_ReadShorts(m_stream, &value, 1);
    } else {
        const uint8_t bytes[2] = {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8)};
        fiStream_Write(m_stream, bytes, 2);
    }
}

void AnimArchive::Int(uint32_t& value) {
    if (IsLoading()) {
        rage::fiStream_ReadInts(m_stream, &value, 1);
    } else {
        rage::fiStream_WriteInts(m_stream, &value, 1);
    }
}

void AnimArchive::Float(float& value) {
    if (IsLoading()) {
        rage::fiStream_ReadInts(m_stream, &value, 1);
    } else {
        rage::fiStream_WriteInts(m_stream, &value, 1);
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

// ── crAnimChannel ─────────────────────────────────────────────────────────────

/** crAnimChannel::Create @ 0x82244FC8 | size: 0x2B0 */
crAnimChannel* crAnimChannel::Create(uint8_t type) {
    switch (type) {
    case kRawFloat:
        return new crAnimChannelRawFloat;
    case kRawVector:
        return new crAnimChannelRawVector3;
    case kRawQuaternion:
        return new crAnimChannelRawQuaternion;
    case kStaticFloat:
        return new crAnimChannelStaticFloat;
    case kCurveFloat:
        return new crAnimChannelCurveFloat;
    case kQuantizeFloat:
        return new crAnimChannelQuantizeFloat;
    case kRawInt:
        return new crAnimChannelRawInt;
    case kRawBool:
        return new crAnimChannelRawBool;
    case kStaticQuaternion:
        return new crAnimChannelStaticQuaternion;
    default:
        return nullptr;
    }
}

/**
 * crAnimChannel::Restore @ 0x82245278 | size: 0x250
 *
 * The vtable pointer of the loaded channel means nothing yet, so the class
 * follows from m_type.
 */
void crAnimChannel::Restore(crAnimChannel* channel, const rage::ResourceMap& map) {
    switch (channel->m_type) {
    case kRawFloat:
        new (channel) crAnimChannelRawFloat(map);
        break;
    case kRawVector:
        new (channel) crAnimChannelRawVector3(map);
        break;
    case kRawQuaternion:
        new (channel) crAnimChannelRawQuaternion(map);
        break;
    case kStaticFloat:
        new (channel) crAnimChannelStaticFloat(map);
        break;
    case kCurveFloat:
        new (channel) crAnimChannelCurveFloat(map);
        break;
    case kQuantizeFloat:
        new (channel) crAnimChannelQuantizeFloat(map);
        break;
    case kRawInt:
        new (channel) crAnimChannelRawInt(map);
        break;
    case kRawBool:
        new (channel) crAnimChannelRawBool(map);
        break;
    case kStaticQuaternion:
        new (channel) crAnimChannelStaticQuaternion(map);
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

// ── crAnimChannelRawFloat ─────────────────────────────────────────────────────

/** crAnimChannelRawFloat::RestoreInPlace @ 0x822454C8 | size: 0x58 [vtable slot 1] */
void crAnimChannelRawFloat::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) crAnimChannelRawFloat(map);
}

/** crAnimChannelRawFloat::Clone @ 0x82244088 | size: 0xF8 [vtable slot 2] */
crAnimChannel* crAnimChannelRawFloat::Clone() const {
    return new crAnimChannelRawFloat(*this);
}

/** crAnimChannelRawFloat::GetFloat @ 0x82245520 | size: 0x130 [vtable slot 5] */
void crAnimChannelRawFloat::GetFloat(float time, float* out) const {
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

/** crAnimChannelRawFloat::SetFloats @ 0x82245650 | size: 0x104 [vtable slot 8] */
bool crAnimChannelRawFloat::SetFloats(const float* values, int count, int skip, float /*tolerance*/) {
    m_values.Reset();
    m_values.Resize(count);
    for (int i = 0; i < count; ++i) {
        m_values[i] = values[i * (skip + 1)];
    }
    return true;
}

/** crAnimChannelRawFloat::Serialize @ 0x82245758 | size: 0xC8 [vtable slot 14] */
void crAnimChannelRawFloat::Serialize(AnimArchive& archive) {
    uint16_t count = m_values.GetCount();
    archive.Short(count);
    if (archive.IsLoading()) {
        m_values.Resize(count);
    }
    for (uint16_t i = 0; i < count; ++i) {
        archive.Float(m_values[i]);
    }
}

// ── crAnimChannelRawVector3 ────────────────────────────────────────────────────

/** crAnimChannelRawVector3::RestoreInPlace @ 0x82245820 | size: 0x58 [vtable slot 1] */
void crAnimChannelRawVector3::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) crAnimChannelRawVector3(map);
}

/** crAnimChannelRawVector3::Clone @ 0x822441F8 | size: 0xAC [vtable slot 2] */
crAnimChannel* crAnimChannelRawVector3::Clone() const {
    return new crAnimChannelRawVector3(*this);
}

/** crAnimChannelRawVector3::GetVector @ 0x82245878 | size: 0x164 [vtable slot 3] */
void crAnimChannelRawVector3::GetVector(float time, float* out) const {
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

/** crAnimChannelRawVector3::SetVectors @ 0x822459E0 | size: 0x78 [vtable slot 9] */
bool crAnimChannelRawVector3::SetVectors(const float* values, int count, float /*tolerance*/) {
    m_values.Reset();
    m_values.Resize(count);
    for (int i = 0; i < count; ++i) {
        std::memcpy(m_values[i].m_lanes, &values[i * 4], sizeof(AnimChannelLanes));
    }
    return true;
}

/** crAnimChannelRawVector3::Serialize @ 0x82245A58 | size: 0x98 [vtable slot 14] */
void crAnimChannelRawVector3::Serialize(AnimArchive& archive) {
    uint16_t count = m_values.GetCount();
    archive.Short(count);
    if (archive.IsLoading()) {
        m_values.Resize(count);
    }
    for (uint16_t i = 0; i < count; ++i) {
        archive.Vector(m_values[i].m_lanes);
    }
}

// ── crAnimChannelRawQuaternion ────────────────────────────────────────────────

/** crAnimChannelRawQuaternion::RestoreInPlace @ 0x82245AF0 | size: 0x58 [vtable slot 1] */
void crAnimChannelRawQuaternion::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) crAnimChannelRawQuaternion(map);
}

/** crAnimChannelRawQuaternion::Clone @ 0x82244320 | size: 0x78 [vtable slot 2] */
crAnimChannel* crAnimChannelRawQuaternion::Clone() const {
    return new crAnimChannelRawQuaternion(*this);
}

/** crAnimChannelRawQuaternion::GetQuaternion @ 0x82245B48 | size: 0x18C [vtable slot 4] */
void crAnimChannelRawQuaternion::GetQuaternion(float time, float* out) const {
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
 * crAnimChannelRawQuaternion::SetQuaternions @ 0x82245CD8 | size: 0x340 [vtable slot 10]
 *
 * Gives each quaternion the sign that is nearer to the one before.
 */
bool crAnimChannelRawQuaternion::SetQuaternions(const float* values, int count, float /*tolerance*/) {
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

/** crAnimChannelRawQuaternion::Serialize @ 0x82246028 | size: 0x98 [vtable slot 14] */
void crAnimChannelRawQuaternion::Serialize(AnimArchive& archive) {
    uint16_t count = m_values.GetCount();
    archive.Short(count);
    if (archive.IsLoading()) {
        m_values.Resize(count);
    }
    for (uint16_t i = 0; i < count; ++i) {
        archive.Quaternion(m_values[i].m_lanes);
    }
}

// ── crAnimChannelRawInt ───────────────────────────────────────────────────────

/** crAnimChannelRawInt::RestoreInPlace @ 0x822460C0 | size: 0x58 [vtable slot 1] */
void crAnimChannelRawInt::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) crAnimChannelRawInt(map);
}

/** crAnimChannelRawInt::Clone @ 0x822444F8 | size: 0xAC [vtable slot 2] */
crAnimChannel* crAnimChannelRawInt::Clone() const {
    return new crAnimChannelRawInt(*this);
}

/** crAnimChannelRawInt::GetInt @ 0x82246118 | size: 0x64 [vtable slot 6] */
void crAnimChannelRawInt::GetInt(float time, int32_t* out) const {
    *out = m_values[AnimKeyIndex(static_cast<int>(time + 0.5f), m_values.GetCount())];
}

/** crAnimChannelRawInt::SetInts @ 0x82246180 | size: 0x78 [vtable slot 11] */
bool crAnimChannelRawInt::SetInts(const int32_t* values, int count) {
    m_values.Reset();
    m_values.Resize(count);
    for (int i = 0; i < count; ++i) {
        m_values[i] = values[i];
    }
    return true;
}

/** crAnimChannelRawInt::Serialize [vtable slot 14]. The original shares 0x82245758 with crAnimChannelRawFloat. */
void crAnimChannelRawInt::Serialize(AnimArchive& archive) {
    uint16_t count = m_values.GetCount();
    archive.Short(count);
    if (archive.IsLoading()) {
        m_values.Resize(count);
    }
    for (uint16_t i = 0; i < count; ++i) {
        archive.Int(reinterpret_cast<uint32_t&>(m_values[i]));
    }
}

// ── crAnimChannelRawBool ──────────────────────────────────────────────────────

/** crAnimChannelRawBool::RestoreInPlace @ 0x82246208 | size: 0x58 [vtable slot 1] */
void crAnimChannelRawBool::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) crAnimChannelRawBool(map);
}

/** crAnimChannelRawBool::Clone @ 0x82244620 | size: 0xF0 [vtable slot 2] */
crAnimChannel* crAnimChannelRawBool::Clone() const {
    return new crAnimChannelRawBool(*this);
}

/**
 * crAnimChannelRawBool::GetBool @ 0x82246260 | size: 0x64 [vtable slot 7]
 *
 * Errors of the original: the byte is masked with the number of the bit in
 * place of 1 << bit, and the largest index lies one after the array.
 */
void crAnimChannelRawBool::GetBool(float time, bool* out) const {
    int frame = static_cast<int>(time + 0.5f);
    if (frame < 0) {
        frame = 0;
    }
    const int byte = frame >> 3;
    const int count = m_values.GetCount();
    *out = (m_values[byte < count ? byte : count] & frame & 7) != 0;
}

/**
 * crAnimChannelRawBool::SetBools @ 0x822462C8 | size: 0x1D4 [vtable slot 12]
 *
 * The last value fills up the last byte.
 */
bool crAnimChannelRawBool::SetBools(const bool* values, int count) {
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

/** crAnimChannelRawBool::Serialize @ 0x822464B0 | size: 0xC4 [vtable slot 14] */
void crAnimChannelRawBool::Serialize(AnimArchive& archive) {
    uint16_t count = m_values.GetCount();
    archive.Short(count);
    if (archive.IsLoading()) {
        m_values.Resize(count);
    }
    for (uint16_t i = 0; i < count; ++i) {
        archive.Byte(m_values[i]);
    }
}

// ── crAnimChannelStaticFloat ──────────────────────────────────────────────────

/** crAnimChannelStaticFloat::RestoreInPlace @ 0x82246578 | size: 0x18 [vtable slot 1] */
void crAnimChannelStaticFloat::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) crAnimChannelStaticFloat(map);
}

/** crAnimChannelStaticFloat::Clone @ 0x82244788 | size: 0xA8 [vtable slot 2] */
crAnimChannel* crAnimChannelStaticFloat::Clone() const {
    return new crAnimChannelStaticFloat(*this);
}

/** crAnimChannelStaticFloat::SetFloats @ 0x822465A0 | size: 0x5C [vtable slot 8] */
bool crAnimChannelStaticFloat::SetFloats(const float* values, int count, int skip, float tolerance) {
    m_value = values[0];
    for (int i = 1; i < count; ++i) {
        const float difference = m_value - values[i * (skip + 1)];
        if (difference * difference > tolerance * tolerance) {
            return false;
        }
    }
    return true;
}

/** crAnimChannelStaticFloat::Serialize @ 0x82246600 | size: 0x3C [vtable slot 14] */
void crAnimChannelStaticFloat::Serialize(AnimArchive& archive) {
    archive.Float(m_value);
}

// ── crAnimChannelStaticQuaternion ─────────────────────────────────────────────

/** crAnimChannelStaticQuaternion::RestoreInPlace @ 0x82246640 | size: 0x18 [vtable slot 1] */
void crAnimChannelStaticQuaternion::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) crAnimChannelStaticQuaternion(map);
}

/** crAnimChannelStaticQuaternion::Clone @ 0x82244830 | size: 0xC8 [vtable slot 2] */
crAnimChannel* crAnimChannelStaticQuaternion::Clone() const {
    return new crAnimChannelStaticQuaternion(*this);
}

/** crAnimChannelStaticQuaternion::GetQuaternion @ 0x82246658 | size: 0x18 [vtable slot 4] */
void crAnimChannelStaticQuaternion::GetQuaternion(float /*time*/, float* out) const {
    std::memcpy(out, m_value.m_lanes, sizeof(m_value));
}

/** crAnimChannelStaticQuaternion::SetQuaternions @ 0x82246670 | size: 0xB0 [vtable slot 10] */
bool crAnimChannelStaticQuaternion::SetQuaternions(const float* values, int count, float tolerance) {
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

/** crAnimChannelStaticQuaternion::Serialize @ 0x82246720 | size: 0x10 [vtable slot 14] */
void crAnimChannelStaticQuaternion::Serialize(AnimArchive& archive) {
    archive.Quaternion(m_value.m_lanes);
}
