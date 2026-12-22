/**
 * anim_clip.cpp - sampling animation clips
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_frame.hpp"

/**
 * AnimClip_Sample @ 0x822488E0 | size: 0x214
 *
 * Walks the clip's channels and the frame's dofs together, since both are
 * sorted by (type, id). Channels that no dof asks for are skipped.
 */
bool AnimClip_Sample(const AnimClip* clip, float time, const AnimFrame* frame,
                     bool wholeFrames, bool resetMissing) {
    const float framesPerSecond = (float)((int)clip->m_frameCount - 1) / clip->m_duration;
    float frameTime = framesPerSecond * time;
    if (wholeFrames) {
        frameTime = (float)(int)(frameTime + 0.5f);
    }

    const int dofCount = frame->m_dofs.m_count;
    const int channelCount = clip->m_channelCount;
    int channelIndex = 0;
    int matched = 0;

    for (int dofIndex = 0; dofIndex < dofCount; dofIndex++) {
        AnimDof* dof = frame->m_dofs[dofIndex];
        const uint32_t dofKey = ((uint32_t)dof->m_type << 16) | dof->m_id;
        bool found = false;

        while (channelIndex < channelCount) {
            const AnimChannel* channel = clip->m_channels[channelIndex];
            const uint32_t channelKey = ((uint32_t)channel->m_type << 16) | channel->m_id;
            if (channelKey > dofKey) {
                break;
            }
            channelIndex++;
            if (channelKey == dofKey) {
                dof->SampleChannel(frameTime, channel);
                matched++;
                found = true;
                break;
            }
        }
        if (!found && resetMissing) {
            dof->SetToIdentity();
        }
    }
    return matched == dofCount;
}

/**
 * AnimClip_FindChannel @ 0x8224A390 | size: 0xA8
 */
AnimChannel* AnimClip_FindChannel(const AnimClip* clip, uint8_t type, uint16_t id, int32_t* outIndex) {
    const uint32_t key = ((uint32_t)type << 16) | id;
    int low = 0;
    int high = (int)clip->m_channelCount - 1;

    while (low <= high) {
        const int middle = (low + high) / 2;
        AnimChannel* channel = clip->m_channels[middle];
        const uint32_t channelKey = ((uint32_t)channel->m_type << 16) | channel->m_id;

        *outIndex = middle;
        if (channelKey == key) {
            return channel;
        }
        if (channelKey > key) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    }
    *outIndex = low;
    return nullptr;
}

/**
 * AnimClip_SampleDof @ 0x82248828 | size: 0xB4
 */
bool AnimClip_SampleDof(const AnimClip* clip, float time, AnimDof* dof) {
    int32_t channelIndex;
    if (!AnimClip_FindChannel(clip, dof->m_type, dof->m_id, &channelIndex)) {
        dof->SetToIdentity();
        return false;
    }
    const float framesPerSecond = (float)((int)clip->m_frameCount - 1) / clip->m_duration;
    dof->SampleChannel(framesPerSecond * time, clip->m_channels[channelIndex]);
    return true;
}
