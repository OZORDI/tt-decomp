/**
 * anim_clip.cpp - sampling animation clips
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_frame.hpp"

/**
 * crAnimation::~crAnimation @ 0x82248438 | size: 0x7C
 */
crAnimation::~crAnimation() {
    Clear();
}

/**
 * crAnimation::Clear @ 0x82248720 | size: 0x108
 */
void crAnimation::Clear() {
    const int count = m_tracks.GetCount();
    for (int i = 0; i < count; ++i) {
        delete m_tracks[i];
        m_tracks[i] = nullptr;
    }
    m_tracks.Reset();
    delete[] m_name;
    m_name = nullptr;
}

/**
 * AnimClip_Sample @ 0x822488E0 | size: 0x214
 *
 * Walks the clip's tracks and the frame's dofs together, since both are
 * sorted by (type, id). Tracks that no dof asks for are skipped.
 */
bool AnimClip_Sample(const crAnimation* clip, float time, const crAnimFrame* frame,
                     bool wholeFrames, bool resetMissing) {
    const float framesPerSecond = (float)((int)clip->m_frameCount - 1) / clip->m_duration;
    float frameTime = framesPerSecond * time;
    if (wholeFrames) {
        frameTime = (float)(int)(frameTime + 0.5f);
    }

    const int dofCount = frame->m_dofs.m_count;
    const int trackCount = clip->m_tracks.GetCount();
    int trackIndex = 0;
    int matched = 0;

    for (int dofIndex = 0; dofIndex < dofCount; dofIndex++) {
        crAnimDof* dof = frame->m_dofs[dofIndex];
        const uint32_t dofKey = ((uint32_t)dof->m_type << 16) | dof->m_id;
        bool found = false;

        while (trackIndex < trackCount) {
            const AnimTrack* track = clip->m_tracks[trackIndex];
            const uint32_t trackKey = ((uint32_t)track->m_type << 16) | track->m_id;
            if (trackKey > dofKey) {
                break;
            }
            trackIndex++;
            if (trackKey == dofKey) {
                dof->SampleTrack(frameTime, track);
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
 * AnimClip_FindTrack @ 0x8224A390 | size: 0xA8
 */
AnimTrack* AnimClip_FindTrack(const crAnimation* clip, uint8_t type, uint16_t id, int32_t* outIndex) {
    const uint32_t key = ((uint32_t)type << 16) | id;
    int low = 0;
    int high = (int)clip->m_tracks.GetCount() - 1;

    while (low <= high) {
        const int middle = (low + high) / 2;
        AnimTrack* track = clip->m_tracks[middle];
        const uint32_t trackKey = ((uint32_t)track->m_type << 16) | track->m_id;

        *outIndex = middle;
        if (trackKey == key) {
            return track;
        }
        if (trackKey > key) {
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
bool AnimClip_SampleDof(const crAnimation* clip, float time, crAnimDof* dof) {
    int32_t trackIndex;
    if (!AnimClip_FindTrack(clip, dof->m_type, dof->m_id, &trackIndex)) {
        dof->SetToIdentity();
        return false;
    }
    const float framesPerSecond = (float)((int)clip->m_frameCount - 1) / clip->m_duration;
    dof->SampleTrack(framesPerSecond * time, clip->m_tracks[trackIndex]);
    return true;
}
