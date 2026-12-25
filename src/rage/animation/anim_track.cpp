/**
 * anim_track.cpp - the tracks of a clip, and the choice of channels for them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_dof.hpp"

namespace {

void Negate(float* quaternion) {
    for (int lane = 0; lane < 4; ++lane) {
        quaternion[lane] = -quaternion[lane];
    }
}

}  // namespace

/**
 * AnimTrack::CreateFloatChannel @ 0x8224D850 | size: 0x230
 *
 * The smallest channel for some numbers. skip is the number of floats
 * between two values. A raw channel is the last resort; curves are never
 * tried.
 */
crAnimChannel* AnimTrack::CreateFloatChannel(const float* values, int count, int skip, float tolerance) const {
    crAnimChannel* channel = new crAnimChannelStaticFloat;
    if (channel->SetFloats(values, count, skip, tolerance)) {
        return channel;
    }
    delete channel;

    crAnimChannel* quantized = new crAnimChannelQuantizeFloat;
    if (!quantized->SetFloats(values, count, skip, tolerance)) {
        delete quantized;
        quantized = nullptr;
    }
    channel = new crAnimChannelRawFloat;
    channel->SetFloats(values, count, skip, tolerance);
    if (quantized != nullptr) {
        if (quantized->GetSize() < channel->GetSize()) {
            delete channel;
            channel = quantized;
        } else {
            delete quantized;
        }
    }
    return channel;
}

void rage::ConstructInResource(crAnimChannel* channel, const rage::ResourceMap& map) {
    channel->RestoreInPlace(map);
}

AnimTrack::AnimTrack(const AnimTrack& other) : m_type(other.m_type), m_format(other.m_format), m_id(other.m_id) {
    m_channels.Create(other.m_channels.GetCount());
    for (int i = 0; i < other.m_channels.GetCount(); ++i) {
        crAnimChannel* channel = other.m_channels[i]->Clone();
        m_channels.Append(16) = channel;
    }
}

AnimTrack::AnimTrack(const rage::ResourceMap& map)
    : m_type(m_type), m_format(m_format), m_id(m_id), m_channels(map) {
    for (int i = 0; i < m_channels.GetCount(); ++i) {
        crAnimChannel* channel = m_channels[i];
        rage::Relocate(channel, map);
        crAnimChannel::Restore(channel, map);
        m_channels[i] = channel;
    }
}

/** Inlined wherever the original deletes a track. */
AnimTrack::~AnimTrack() {
    Clear();
}

/**
 * AnimTrack::Clear @ 0x8224D5B8 | size: 0xB4
 */
void AnimTrack::Clear() {
    const int count = m_channels.GetCount();
    for (int i = 0; i < count; ++i) {
        delete m_channels[i];
        m_channels[i] = nullptr;
    }
    m_channels.Reset();
}

/** Expanded inline. */
void AnimTrack::SetFloats(uint8_t type, uint16_t id, const atArray<float>& values, float tolerance) {
    Clear();
    m_type = type;
    m_id = id;
    m_format = kOneChannel | kAnimDofFloat;
    crAnimChannel* channel = CreateFloatChannel(values.begin(), values.GetCount(), 0, tolerance);
    m_channels.Append(1) = channel;
}

/** AnimTrack::SetVectors @ 0x8224DA80 | size: 0xD0 */
void AnimTrack::SetVectors(uint8_t type, uint16_t id, const atArray<AnimChannelLanes>& values,
                           float tolerance) {
    Clear();
    m_type = type;
    m_id = id;
    m_format = kChannelPerLane | kAnimDofVector;
    m_channels.Create(3);
    for (int lane = 0; lane < 3; ++lane) {
        crAnimChannel* channel =
            CreateFloatChannel(&values[0].m_lanes[lane], values.GetCount(), 3, tolerance);
        m_channels.Append(16) = channel;
    }
}

/**
 * AnimTrack::SetQuaternions @ 0x8224DB50 | size: 0x294
 *
 * Gives every quaternion the sign that is nearer to the one before. If w
 * stays positive then, it need not be stored.
 */
void AnimTrack::SetQuaternions(uint8_t type, uint16_t id, atArray<AnimChannelLanes>& values, float tolerance) {
    Clear();
    m_type = type;
    m_id = id;
    m_format = kOneChannel | kAnimDofQuaternion;
    crAnimChannel* constant = new crAnimChannelStaticQuaternion;
    if (constant->SetQuaternions(values[0].m_lanes, values.GetCount(), tolerance)) {
        m_channels.Append(1) = constant;
        return;
    }
    delete constant;

    float* first = values[0].m_lanes;
    if (first[3] < 0.0f) {
        Negate(first);
    }
    bool hasNegativeW = false;
    for (int i = 1; i < values.GetCount(); ++i) {
        float* value = values[i].m_lanes;
        const float* previous = values[i - 1].m_lanes;
        const float dot =
            value[0] * previous[0] + (previous[3] * value[3] + (previous[1] * value[1] + previous[2] * value[2]));
        if (dot < 0.0f) {
            Negate(value);
        }
        hasNegativeW = hasNegativeW || value[3] < 0.0f;
    }

    const int channelCount = hasNegativeW ? 4 : 3;
    m_format |= hasNegativeW ? kChannelPerLane : kChannelsWithoutW;
    m_channels.Create(channelCount);
    for (int lane = 0; lane < channelCount; ++lane) {
        crAnimChannel* channel =
            CreateFloatChannel(&values[0].m_lanes[lane], values.GetCount(), 3, tolerance);
        m_channels.Append(16) = channel;
    }
}

/** AnimTrack::Serialize @ 0x8224D670 | size: 0x1DC */
void AnimTrack::Serialize(AnimArchive& archive) {
    archive.Byte(m_type);
    archive.Byte(m_format);
    archive.Short(m_id);
    uint16_t count = m_channels.GetCount();
    archive.Short(count);
    if (archive.IsLoading()) {
        m_channels.Create(count);
    }
    for (int i = 0; i < count; ++i) {
        crAnimChannel* channel = nullptr;
        uint8_t channelType;
        if (archive.IsStoring()) {
            channel = m_channels[i];
            channelType = channel->m_type;
        }
        archive.Byte(channelType);
        if (archive.IsLoading()) {
            channel = crAnimChannel::Create(channelType);
            m_channels.Append() = channel;
        }
        channel->Serialize(archive);
    }
}
