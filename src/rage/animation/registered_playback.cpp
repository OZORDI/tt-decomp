/**
 * registered_playback.cpp - plays a set of similar clips as one
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "registered_playback.hpp"

#include "anim_math.hpp"
#include "rage/debug_log.h"
#include "rage/time_manager.hpp"

#include <algorithm>
#include <cmath>

extern void* AnimSkeletonData_FindBone(void* skeletonData, const char* boneName, unsigned int unused1,
                                       unsigned int unused2);  // @ 0x8214B8D8


namespace rage {

namespace {

constexpr uint8_t kEventDof = 3;  // type of the dofs that UpdateEvents sets; the id is that of the event

const mfMatrix kIdentity = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0}};

bool s_printsPlayback = false;  // @ 0x826064E3
bool s_onlyMovesRoot = false;   // @ 0x82606560  takes every bone but the root out of the pose

void SetToIdentity(crAnimFrame* frame) {
    for (int i = 0; i < frame->m_dofs.m_count; ++i) {
        frame->m_dofs[i]->SetToIdentity();
    }
}

}  // namespace

/** mfRegisteredPlayback::mfRegisteredPlayback @ 0x8222B1E8 | size: 0x3D8 */
mfRegisteredPlayback::mfRegisteredPlayback(mfRegistrationCurveData* curve, std::vector<mfMotionClipRAGE*>* clips)
    : m_curve(curve), m_frame(&m_ownFrame), m_clips(clips) {
    m_mover.SetIdentity();
    m_root.SetIdentity();
    m_masterRoot.SetIdentity();
    AnimFrame_InitFromClip(m_frame, (*m_clips)[0]->m_animation);
    SetToIdentity(m_frame);

    m_clipMatrices.resize(m_clips->size());
    m_controllers.resize(m_clips->size(), nullptr);
    for (size_t i = 0; i < m_clips->size(); ++i) {
        m_controllers[i] = new mfNativeAnimationController((*m_clips)[i]);
        m_clipMatrices[i].SetIdentity();
    }
    m_registeredRoot = new mfRegisteredRoot(curve, m_clips);
}

/** mfRegisteredPlayback::mfRegisteredPlayback(map) @ 0x8222AF98 | size: 0x250. The label starts over. */
mfRegisteredPlayback::mfRegisteredPlayback(const ResourceMap& map)
    : m_curve(m_curve),
      m_ownFrame(map),
      m_frame(&m_ownFrame),
      m_clips(m_clips),
      m_controllers(RestoreVector(m_controllers, map)),
      m_u(m_u),
      m_hasLooped(m_hasLooped),
      m_isLooping(m_isLooping),
      m_isFinished(m_isFinished),
      m_lastWeights(RestoreVector(m_lastWeights, map)),
      m_registeredRoot(m_registeredRoot),
      m_keepsRootOnLoop(m_keepsRootOnLoop),
      m_startsAtMover(m_startsAtMover),
      m_clipMatrices(RestoreVector(m_clipMatrices, map)),
      m_nextU(m_nextU),
      m_leftTime(m_leftTime) {
    Relocate(m_clips, map);
    Relocate(m_curve, map);
    for (size_t i = 0; i < m_controllers.size(); ++i) {
        RelocateObject(m_controllers[i], map);
    }
    RelocateObject(m_registeredRoot, map);
}

/** mfRegisteredPlayback::~mfRegisteredPlayback @ 0x8222B5C0 | size: 0x178 */
mfRegisteredPlayback::~mfRegisteredPlayback() {
    AnimFrame_Clear(m_frame);
    for (mfNativeAnimationController* controller : m_controllers) {
        delete controller;
    }
    delete m_registeredRoot;
}

/** mfRegisteredPlayback::Reset @ 0x8222B738 | size: 0xB0 */
void mfRegisteredPlayback::Reset() {
    m_u = 0.0f;
    m_nextU = 0.0f;
    m_registeredRoot->Reset(m_curve->GetRootOffsets(0.0f));
}

/** mfRegisteredPlayback::Update @ 0x8222B7E8 | size: 0x110 */
void mfRegisteredPlayback::Update(float timeStep, const std::vector<float>& weights) {
    if (m_isLooping) {
        if (m_nextU > 1.0f) {
            // The last step went past the end: play the rest of this round,
            // then the time that was left over.
            m_u = 0.0f;
            Advance(1.0f, weights);
            SetPosition(m_mover, m_lastWeights, 0.0f);
            Update(m_leftTime, m_lastWeights);
            m_hasLooped = true;
        } else {
            m_hasLooped = false;
        }
    }

    m_u = m_nextU;
    Evaluate(weights);
    if (timeStep > kMinClipWeight) {
        m_nextU = m_u + m_registeredRoot->GetStep(m_u, timeStep, weights);
        CheckEnd(timeStep, weights);
    }
}

/** For an event of the curve. The original evaluates the curve, too, but does not use the frames or the name. */
static void DebugPrintEvent(const mfRegistrationCurveData& curve, const std::string& /*name*/, float u) {
    curve.GetFrames(u);
}

/** mfRegisteredPlayback::DebugPrint @ 0x8222B8F8 | size: 0x5D0 */
void mfRegisteredPlayback::DebugPrint(const std::vector<float>& weights, const std::vector<float>& frames) const {
    if (!s_printsPlayback) {
        return;
    }
    rage_DebugLog("time: %f ", g_timeManager.m_time);
    rage_DebugLog("u %f ", m_u);

    crSkeletonData* bones = (*m_clips)[0]->m_hierarchy->m_skeleton->m_data;
    const crBoneData* hips = static_cast<const crBoneData*>(AnimSkeletonData_FindBone(bones, "Hips", 0, 0));
    AnimSkeleton skeleton;
    AnimSkeleton_Construct(&skeleton, bones->m_boneCount, 1);
    AnimSkeleton_Init(&skeleton, bones, nullptr);
    AnimSkeleton_ApplyFrame(&skeleton, m_frame);
    AnimSkeleton_CalcBoneMatrices(&skeleton);
    const float* matrix = skeleton.m_boneMatrices[hips->m_index];
    const float position[3] = {matrix[12], matrix[13], matrix[14]};
    AnimSkeleton_Destroy(&skeleton);

    rage_DebugLog(" %20s ", m_label.m_text.c_str());
    rage_DebugLog(" g %6.4f %6.4f %6.4f", position[0], position[1], position[2]);
    rage_DebugLog("   w");
    for (size_t i = 0; i < weights.size(); ++i) {
        rage_DebugLog(" %6.4f", weights[i]);
    }
    rage_DebugLog("   f");
    for (size_t i = 0; i < m_clips->size(); ++i) {
        rage_DebugLog(" %6.4f", frames[i]);
    }

    if (m_curve->m_masterClock != nullptr && m_curve->m_masterClockFrames > 0) {
        const float masterFrame = m_curve->GetFrames(m_u)[m_curve->m_masterClip];
        const float clock = m_curve->m_masterClock->Find(masterFrame).m_y;
        const int round = (int)(clock / ((float)m_curve->m_masterClockFrames - 1.0f));
        if (round >= 0) {
            rage_DebugLog(" MCM %1d %6.4f ", round,
                          (float)std::fmod((double)clock, (double)m_curve->m_masterClockFrames));
        }
    }
    DebugPrintEvent(*m_curve, "no_masterclock", m_u);
    DebugPrintEvent(*m_curve, "no_interrupt", m_u);
    rage_DebugLog("\n");
}

/** mfRegisteredPlayback::SampleClips @ 0x8222BEC8 | size: 0xC8 */
void mfRegisteredPlayback::SampleClips(const std::vector<float>& weights, const std::vector<float>& frames) {
    for (size_t i = 0; i < m_clips->size(); ++i) {
        if (weights[i] < kMinClipWeight) {
            continue;
        }
        m_controllers[i]->m_clip->SetTime(frames[i] / (float)(*m_clips)[i]->m_frameRate);
    }
}

namespace {

/** Finds the event number `index` of those with this id. Inline in the original. */
bool FindEvent(const std::vector<mfRegistrationCurveData::Event>& events, int id, int index, float* begin, float* end) {
    int found = 0;
    for (const mfRegistrationCurveData::Event& event : events) {
        if (event.m_id == id) {
            if (found == index) {
                *begin = event.m_begin;
                *end = event.m_end;
                return true;
            }
            ++found;
        }
    }
    return false;
}

void SetEventDof(crAnimFrame* frame, uint16_t id, float value) {
    if (crAnimDof* dof = AnimFrame_FindDof(frame, kEventDof, id)) {
        dof->SetFloat(value);
    }
}

}  // namespace

/** mfRegisteredPlayback::UpdateEvents @ 0x8222BF90 | size: 0x198 */
void mfRegisteredPlayback::UpdateEvents() {
    const int count = (*m_clips)[0]->GetBoneCount();
    for (uint16_t id = 0; id < count; ++id) {
        crAnimFrame* const frame = m_frame;
        if (AnimFrame_FindDof(frame, kEventDof, id) == nullptr) {
            continue;
        }
        SetEventDof(frame, id, 0.0f);
        float begin;
        float end;
        for (int i = 0; FindEvent(m_curve->m_events, id, i, &begin, &end); ++i) {
            if (m_u >= begin && m_u <= end) {
                SetEventDof(m_frame, id, 1.0f);
                break;
            }
        }
    }
}

/** mfRegisteredPlayback::Evaluate @ 0x8222C128 | size: 0x60 */
void mfRegisteredPlayback::Evaluate(const std::vector<float>& weights) {
    EvaluateFrames(weights, m_registeredRoot->UpdateFrames(m_u));
}

void mfRegisteredPlayback::EvaluateFrames(const std::vector<float>& weights, const std::vector<float>& frames) {
    SampleClips(weights, frames);
    BlendPoses(weights);
    UpdateEvents();
    DebugPrint(weights, frames);
}

/** mfRegisteredPlayback::SetPosition @ 0x8222C188 | size: 0x268 */
void mfRegisteredPlayback::SetPosition(const float* mover, const std::vector<float>& weights, float u) {
    m_u = u;
    m_nextU = u;
    if (u > 1.0f) {
        m_nextU -= (float)std::floor((double)u);
        Restart(weights);
    }

    m_registeredRoot->Reset(m_curve->GetRootOffsets(u));
    const mfMatrix root = m_registeredRoot->GetRoot(u, weights);
    const mfMatrix target = Matrix_FlattenY(mover);
    m_registeredRoot->Align(Matrix_FlattenY(root), target);
    for (size_t i = 0; i < m_clips->size(); ++i) {
        Matrix_PreMultiply(m_clipMatrices[i], (*m_clips)[i]->m_displacement);
    }

    std::copy(mover, mover + 16, m_mover.m_values);
    AnimFrame_SetMoverMatrix(m_frame, m_mover, true);
    Evaluate(weights);
    DebugPrint(weights, m_registeredRoot->UpdateFrames(m_u));
}

/** mfRegisteredPlayback::BlendPoses @ 0x8222C3F0 | size: 0x428 (memory of blendFrames: 0x821CF178) */
void mfRegisteredPlayback::BlendPoses(const std::vector<float>& weights) {
    std::vector<crAnimFrame*> frames(m_clips->size(), nullptr);
    for (size_t i = 0; i < m_clips->size(); ++i) {
        frames[i] = &(*m_clips)[i]->m_frame;
    }
    m_registeredRoot->Update(m_curve->GetRootOffsets(m_u), weights, frames);
    mfMatrix matrix;
    AnimFrame_GetMatrix(frames[m_curve->m_masterClip], kAnimDofTranslation, kAnimDofRotation, 0, matrix);
    m_masterRoot = matrix;

    atArray<float> blendWeights;
    blendWeights.Resize((uint16_t)weights.size());
    for (int i = 0; i < blendWeights.GetCount(); ++i) {
        blendWeights[i] = weights[i];
    }
    atArray<crAnimFrame*> blendFrames(static_cast<uint32_t>(m_clips->size()), static_cast<uint32_t>(m_clips->size()));
    for (size_t i = 0; i < m_clips->size(); ++i) {
        blendFrames[i] = &(*m_clips)[i]->m_frame;
    }
    AnimFrame_BlendMany(m_frame, blendFrames, nullptr, nullptr, blendWeights, 1, AnimDof_BlendCallback, 0);

    if (s_onlyMovesRoot) {
        QuatPose root;
        QuatPose mover;
        AnimFrame_GetPose(m_frame, kAnimDofTranslation, kAnimDofRotation, 0, &root);
        AnimFrame_GetPose(m_frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &mover);
        SetToIdentity(m_frame);
        AnimFrame_SetPose(m_frame, kAnimDofTranslation, kAnimDofRotation, 0, &root);
        AnimFrame_SetPose(m_frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &mover);
    }

    AnimFrame_GetMatrix(m_frame, kAnimDofTranslation, kAnimDofRotation, 0, matrix);
    m_root = matrix;
    AnimFrame_GetMoverMatrix(matrix, m_frame);
    m_mover = matrix;
    m_lastWeights = weights;
}

/** mfRegisteredPlayback::GetTimeLeft @ 0x8222C818 | size: 0x88 */
float mfRegisteredPlayback::GetTimeLeft(const std::vector<float>& weights) const {
    if (m_u > 1.0f) {
        rage_DebugLog("uAtEnd %f >= mCurrentU %f", 1.0, m_u);
    }
    return m_registeredRoot->GetTime(m_u, 1.0f - m_u, weights);
}

/** mfRegisteredPlayback::Restart @ 0x8222C8A0 | size: 0x148 */
void mfRegisteredPlayback::Restart(const std::vector<float>& weights) {
    if (!m_curve->m_isLooping) {
        rage_DebugLog("looping disabled for this mfRegisteredPlayback");
        m_nextU = 1.0f;
        return;
    }
    m_hasLooped = true;
    if (m_keepsRootOnLoop) {
        return;
    }
    if (m_startsAtMover) {
        m_registeredRoot->Align(m_registeredRoot->GetRoot(0.0f, weights), m_mover);
        m_registeredRoot->m_offsets = m_curve->GetRootOffsets(0.0f);
    } else {
        m_registeredRoot->Reset(m_curve->GetRootOffsets(0.0f));
    }
}

/** mfRegisteredPlayback::CheckEnd @ 0x8222C9E8 | size: 0xD0 */
void mfRegisteredPlayback::CheckEnd(float timeStep, const std::vector<float>& weights) {
    if (!(m_nextU > 1.0f)) {
        return;
    }
    if (!m_isLooping) {
        m_nextU = 1.0f;
        return;
    }
    float leftTime = timeStep;
    if (m_u < 1.0f) {
        const float timeToEnd = GetTimeLeft(weights);
        if (timeToEnd <= 0.0f) {
            rage_DebugLog("elapsedT is invalid: %f", timeToEnd);
        }
        leftTime = timeStep - timeToEnd;
    }
    m_lastWeights = weights;
    m_leftTime = leftTime;
}

/** mfRegisteredPlayback::Advance @ 0x8222CAB8 | size: 0xB8 */
void mfRegisteredPlayback::Advance(float step, const std::vector<float>& weights) {
    m_isFinished = false;
    if (!(step > kMinClipWeight)) {
        return;
    }
    const float stepToEnd = 1.0f - m_u;
    float rest = 0.0f;
    if (stepToEnd < step) {
        rest = step - stepToEnd;
        step = stepToEnd;
        if (!m_isLooping) {
            m_isFinished = true;
        }
    }
    m_u += step;
    Evaluate(weights);
    AdvanceRest(weights, rest);
}

/** mfRegisteredPlayback::AdvanceRest @ 0x8222CB70 | size: 0xE0 */
void mfRegisteredPlayback::AdvanceRest(const std::vector<float>& weights, float step) {
    if (!m_isLooping) {
        if (step > kMinClipWeight && m_u != 1.0f) {
            m_u = 1.0f;
            Evaluate(weights);
        }
        m_hasLooped = false;
        return;
    }
    if (step > kMinClipWeight) {
        SetPosition(m_mover, weights, 0.0f);
        m_u = 0.0f;
        Advance(step, weights);
        m_hasLooped = true;
    } else {
        m_hasLooped = false;
    }
}

}  // namespace rage
