/**
 * locomotion_state.cpp - LocomotionState, LocomotionStateAnim and the lifted part of LocomotionStateMf
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "locomotion_state.hpp"

#include "globals.h"
#include "rage/animation/anim_math.hpp"
#include "rage/fiAsciiTokenizer.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0, empty in the retail build
/** Consumes the next token and returns non-zero if it equals name, else leaves it unread. */
extern int fiAsciiTokenizer_CheckTokenNoCase(void* tokenizer, const char* name, int consume);  // @ 0x822E59C8 (was ph_59C8)
/** Reads a word; returns its length, 0 for an empty one. */
extern "C" int util_5A70(void* tokenizer, void* buffer, int maxLength, int delimiter, int skipBlanks);
extern void* AnimSkeletonData_FindBone(void* skeletonData, const char* boneName, unsigned int, unsigned int);

uint32_t g_locomotionRngState[2] = {1, 65537};

namespace {

const char* const kStanceNames[4] = {"normal", "high", "fh", "bh"};        // @ 0x825C9B90
const char* const kSpeedNames[4]  = {"slow", "medium", "fast", "hyper"};   // @ 0x825C9BA0

constexpr int   kMaxCandidates = 10;
constexpr float kRandomScale   = 1.0f / 8388608.0f;  // @ 0x82079E68

/** Multiply-with-carry step; returns 23 random bits as a float. */
float NextRandomBits() {
    const uint64_t sum = (uint64_t)g_locomotionRngState[0] * 0x5CDCFAA7u + g_locomotionRngState[1];
    g_locomotionRngState[0] = (uint32_t)sum;
    g_locomotionRngState[1] = (uint32_t)(sum >> 32);
    return (float)((uint32_t)sum & 0x7FFFFF);
}

void SetIdentity(float* matrix) {
    std::memset(matrix, 0, 16 * sizeof(float));
    matrix[0] = matrix[5] = matrix[10] = 1.0f;
}

void CopyMatrix(float* out, const float* matrix) {
    std::memcpy(out, matrix, 16 * sizeof(float));
}

bool MatchToken(rage::fiAsciiTokenizer* tokenizer, const char* name) {
    return (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, name, 1) & 0xFF) != 0;
}

void ReadName(rage::fiAsciiTokenizer* tokenizer, char (&name)[256]) {
    while (util_5A70(tokenizer, name, 255, '\n', 1) == 0) {
    }
}

/** Position of the next token in a list of names; an unlisted token is left unread and gives 0. */
int MatchName(rage::fiAsciiTokenizer* tokenizer, const char* const (&names)[4]) {
    for (int index = 0; index < 4; index++) {
        if (MatchToken(tokenizer, names[index])) {
            return index;
        }
    }
    return 0;
}

/** Keeps v within [0, 1]; NaN gives 0. */
float ClampUnit(float v) {
    return v >= 0.0f ? (v >= 1.0f ? 1.0f : v) : 0.0f;
}

}  // namespace

// ── LocomotionState ─────────────────────────────────────────────────────────

/** LocomotionState::~LocomotionState @ 0x820DF648 | body @ 0x820DF870, size: 0x98 */
LocomotionState::~LocomotionState() {
    AnimFrame_Delete(m_frame);
    AnimFrame_Delete(m_blendFrame);
    m_blendFrom = nullptr;
}

/** LocomotionState::Start @ 0x8212B088 [vtable slot 1] */
void LocomotionState::Start(const float* /*world*/) {
    Stop();
}

/** LocomotionState::ClearClips @ 0x820DF908 [vtable slot 2] */
void LocomotionState::ClearClips() {
    m_blendFrom = nullptr;
}

/**
 * LocomotionState::Load @ 0x820DF918 | size: 0x29C [vtable slot 3]
 *
 * Reads the settings every state accepts and stops at the first other token.
 */
bool LocomotionState::Load(rage::fiAsciiTokenizer* tokenizer) {
    char name[256];

    for (;;) {
        if (MatchToken(tokenizer, "looping")) {
            m_looping = tokenizer->GetInt() != 0;
        } else if (MatchToken(tokenizer, "earlyroot")) {
            m_earlyRoot = tokenizer->GetInt() != 0;
        } else if (MatchToken(tokenizer, "timewarp")) {
            tokenizer->GetFloat();  // the value is ignored
        } else if (MatchToken(tokenizer, "speedup")) {
            m_speedup = tokenizer->GetFloat();
        } else if (MatchToken(tokenizer, "fullmagnitude")) {
            m_fullMagnitude = tokenizer->GetInt() != 0;
        } else if (MatchToken(tokenizer, "overlay")) {
            if (MatchToken(tokenizer, "anim")) {
                ReadName(tokenizer, name);
                m_overlayClip = m_owner->m_animSource->FindClip(name);
            } else if (MatchToken(tokenizer, "bone")) {
                ReadName(tokenizer, name);
                AnimSkeletonData* skeletonData = m_owner->m_animSource->m_skeletonData;
                m_firstOverlayBone = (AnimBone*)AnimSkeletonData_FindBone(skeletonData, name, 0, 0);
                if (m_firstOverlayBone) {
                    // The range ends at the last bone below the named one.
                    AnimBoneIterator iterator = {m_firstOverlayBone, m_firstOverlayBone};
                    do {
                        m_lastOverlayBone = iterator.m_current;
                    } while (iterator.Advance());
                }
            }
        } else {
            return true;
        }
    }
}

/**
 * LocomotionState::Update @ 0x820DFBB8 | size: 0x98 [vtable slot 4]
 *
 * Runs the outgoing state until the blend is over, then stops it.
 */
void LocomotionState::Update(float timeStep) {
    if (!m_blendFrom) {
        return;
    }

    m_blendTimeLeft -= m_speedup * m_rateScale * timeStep;
    if (m_blendTimeLeft <= 0.0f) {
        m_blendFrom->Stop();
        m_blendTimeLeft = 0.0f;
        m_blendFrom = nullptr;
    } else {
        m_blendFrom->Update(timeStep);
    }
}

/** LocomotionState::Stop @ 0x820DFEB8 [vtable slot 5] */
void LocomotionState::Stop() {
    if (m_blendFrom) {
        m_blendFrom->Stop();
    }
    m_blendFrom = nullptr;
    m_blendTimeLeft = 0.0f;
    m_rateScale = 1.0f;
}

/**
 * LocomotionState::BlendFrom @ 0x820DFD60 [vtable slot 6]
 *
 * A negative duration means "for as long as the old state has left".
 */
void LocomotionState::BlendFrom(LocomotionState* from, float duration, float /*phase*/) {
    m_blendFrom = from;
    if (!(duration >= 0.0f)) {
        duration = from->GetTimeRemaining();
    }
    m_blendDuration = duration;
    m_blendTimeLeft = duration;
    from->GetRootMatrix(m_blendFromMatrix);
}

/** LocomotionState::Evaluate @ 0x820DFC50 [vtable slot 7] */
bool LocomotionState::Evaluate(AnimFrame* frame) {
    return m_blendFrom ? m_blendFrom->Evaluate(frame) : false;
}

/** LocomotionState::GetRootMatrix @ 0x820DFDE0 [vtable slot 8] */
bool LocomotionState::GetRootMatrix(float* matrix) {
    Evaluate(m_frame);
    AnimFrame_GetMatrix(m_frame, kAnimDofTranslation, kAnimDofRotation, 0, matrix);
    return true;
}

/** LocomotionState::GetLoopRootMatrix @ 0x820DFE48 [vtable slot 9] */
bool LocomotionState::GetLoopRootMatrix(float* matrix) {
    if (m_blendFrom) {
        return m_blendFrom->GetLoopRootMatrix(matrix);
    }
    SetIdentity(matrix);
    return false;
}

/** LocomotionState::GetProgress @ 0x820DF138 [vtable slot 12] */
float LocomotionState::GetProgress() {
    if (!(GetDuration() > 0.0f)) {
        return 0.0f;
    }
    const float duration = GetDuration();
    const float elapsed = duration - GetTimeRemaining();
    return ClampUnit(elapsed / GetDuration());
}

/** LocomotionState::ApplyOverlay @ 0x820DFC78 */
void LocomotionState::ApplyOverlay(AnimFrame* frame) {
    if (!m_overlayClip || !m_firstOverlayBone || !m_lastOverlayBone) {
        return;
    }

    AnimClip_Sample(m_overlayClip, 0.0f, m_blendFrame, true, true);

    AnimBoneRangeFilter range = {};
    range.m_skeleton = m_owner->m_animSource->m_skeletonData;
    range.m_firstBone = m_firstOverlayBone->m_index;
    range.m_lastBone = m_lastOverlayBone->m_index;
    AnimFrame_Blend(frame, m_blendFrame, nullptr, AnimFilter_BoneRange, &range, 1.0f,
                    AnimDof_BlendCallback, 0);
}

// ── LocomotionStateAnim::ClipList ───────────────────────────────────────────

/**
 * LocomotionStateAnim::ClipList::Resize @ 0x820E73E0 | size: 0xD8
 *
 * Memory is allocated on the first call only; later calls just set the count.
 */
void LocomotionStateAnim::ClipList::Resize(int count) {
    if (m_capacity == 0) {
        m_capacity = (uint16_t)count;
        m_choices = count ? new ClipChoice[(size_t)count] : nullptr;
    }
    m_count = (uint16_t)count;
}

/** Inlined in the LocomotionStateAnim destructor. */
void LocomotionStateAnim::ClipList::Free() {
    delete[] m_choices;
    m_choices = nullptr;
    m_count = 0;
    m_capacity = 0;
}

// ── LocomotionStateAnim ─────────────────────────────────────────────────────

/** LocomotionStateAnim::~LocomotionStateAnim @ 0x820DFF20 | body @ 0x820DFF70, size: 0xD4 */
LocomotionStateAnim::~LocomotionStateAnim() {
    m_blendFrom = nullptr;
    m_clip = nullptr;
    m_startClip = nullptr;
    m_baseClips.Free();
    m_alternativeClips.Free();
}

/** Inlined wherever a base clip starts. */
float LocomotionStateAnim::RandomAlternativeDelay() const {
    const float random = NextRandomBits() * kRandomScale;
    return random * (m_maxAlternativeDelay - m_minAlternativeDelay) + m_minAlternativeDelay;
}

/**
 * LocomotionStateAnim::Start @ 0x820E0048 | size: 0x12C [vtable slot 1]
 *
 * Starts at the given place, or where the owner is when world is nullptr.
 */
void LocomotionStateAnim::Start(const float* world) {
    Stop();

    LocomotionAnimSource* source = m_owner->m_animSource;
    m_clip = SelectClip(&m_baseClips, source->GetSpeedIndex(), source->m_stanceIndex);
    m_startClip = m_clip;
    m_playingBase = true;
    m_alternativeDelay = RandomAlternativeDelay();

    PlaceMover(world ? world : m_owner->m_matrix);
    CopyMatrix(m_startMatrix, m_moverMatrix);
}

/** LocomotionStateAnim::ClearClips @ 0x820E0178 [vtable slot 2] */
void LocomotionStateAnim::ClearClips() {
    m_blendFrom = nullptr;
    m_clip = nullptr;
    m_startClip = nullptr;
}

/** LocomotionStateAnim::LoadChoice @ 0x820E0190 | size: 0x148 */
bool LocomotionStateAnim::LoadChoice(ClipChoice* choice, rage::fiAsciiTokenizer* tokenizer) {
    char name[256];

    choice->m_weight = tokenizer->GetFloat();
    choice->m_stanceIndex = MatchName(tokenizer, kStanceNames);
    choice->m_speedIndex = MatchName(tokenizer, kSpeedNames);

    ReadName(tokenizer, name);
    AnimClip* clip = m_owner->m_animSource->FindClip(name);
    if (!clip) {
        nop_8240E6D0("LocomotionStateAnim::Load - failed to load alternative anim file '%s%s", "", name);
        return false;
    }
    choice->m_clip = clip;
    return true;
}

/** LocomotionStateAnim::Load @ 0x820E02D8 | size: 0x320 [vtable slot 3] */
bool LocomotionStateAnim::Load(rage::fiAsciiTokenizer* tokenizer) {
    if (!LocomotionState::Load(tokenizer)) {
        return false;
    }

    char name[256];
    for (;;) {
        if (MatchToken(tokenizer, "anim")) {
            ReadName(tokenizer, name);
            m_baseClips.Resize(1);
            AnimClip* clip = m_owner->m_animSource->FindClip(name);
            if (!clip) {
                nop_8240E6D0("LocomotionStateAnim::Load - failed to load anim file '%s%s", "", name);
                return false;
            }
            m_baseClips.m_choices[0].m_clip = clip;
        } else if (MatchToken(tokenizer, "numanims")) {
            m_baseClips.Resize(tokenizer->GetInt());
            for (int i = 0; i < m_baseClips.m_count; i++) {
                std::snprintf(name, sizeof(name), "anim%d", i);
                if (!MatchToken(tokenizer, name)) {
                    nop_8240E6D0("LocomotionStateAnim::Load - missing base animation '%d'", i);
                    return false;
                }
                if (!LoadChoice(&m_baseClips.m_choices[i], tokenizer)) {
                    return false;
                }
            }
        } else if (MatchToken(tokenizer, "numalternatives")) {
            m_alternativeClips.Resize(tokenizer->GetInt());
            for (int i = 0; i < m_alternativeClips.m_count; i++) {
                std::snprintf(name, sizeof(name), "alternative%d", i);
                if (!MatchToken(tokenizer, name)) {
                    nop_8240E6D0("LocomotionStateAnim::Load - missing alt animation '%d'", i);
                    return false;
                }
                if (!LoadChoice(&m_alternativeClips.m_choices[i], tokenizer)) {
                    return false;
                }
            }
        } else if (MatchToken(tokenizer, "alternativedelay")) {
            m_minAlternativeDelay = tokenizer->GetFloat();
            m_maxAlternativeDelay = tokenizer->GetFloat();
        } else {
            break;
        }
    }

    if (m_baseClips.m_count == 0) {
        nop_8240E6D0("LocomotionStateAnim::Load - failed to find anim");
        return false;
    }
    return true;
}

/**
 * LocomotionStateAnim::Update @ 0x820E05F8 | size: 0x418 [vtable slot 4]
 *
 * A looping base clip wraps and may hand over to an alternative clip once the
 * delay has run out. An alternative clip plays once and returns to a base clip.
 */
void LocomotionStateAnim::Update(float timeStep) {
    LocomotionState::Update(timeStep);

    LocomotionAnimSource* source = m_owner->m_animSource;
    const float step = m_rateScale * m_speedup * timeStep;
    float root[16];

    if (m_looping && m_playingBase) {
        const float previous = m_time;
        m_time = (float)std::fmod((double)(previous + step), (double)m_clip->m_duration);
        if (m_time < previous) {
            AnimClip* next = SelectClip(&m_baseClips, source->GetSpeedIndex(), -1);
            if (next && next != m_clip) {
                GetRootMatrix(root);
                m_clip = next;
                PlaceMover(root);
                CopyMatrix(m_startMatrix, m_moverMatrix);
            }
        }

        if (m_alternativeClips.m_count != 0 && !source->AreAlternativesBlocked()) {
            m_alternativeDelay -= step;
            if (m_alternativeDelay <= 0.0f) {
                m_alternativeDelay = 0.0f;
            }
            // Switch only at the start of a loop of the base clip.
            if (m_alternativeDelay <= m_clip->m_duration && m_time <= step) {
                AnimClip* next = SelectClip(&m_alternativeClips, source->GetSpeedIndex(), -1);
                if (next) {
                    nop_8240E6D0("LocomotionStateAnim::Update - selecting new alternative idle animation '%s'\n",
                                 next->m_name);
                    GetRootMatrix(root);
                    m_clip = next;
                    m_time = 0.0f;
                    m_playingBase = false;
                    PlaceMover(root);
                }
            }
        }
    } else {
        const float previous = m_time;
        const float duration = m_clip->m_duration;
        m_time = previous + step;
        if (m_time >= duration) {
            m_time = duration;
        }

        if (!m_playingBase) {
            const float to = duration > 0.0f ? m_time / duration : 0.0f;
            const float from = duration > 0.0f ? previous / duration : 0.0f;
            source->OnClipAdvanced(m_clip->m_name, from, to);

            if (m_time == m_clip->m_duration) {
                m_clip = SelectClip(&m_baseClips, source->GetSpeedIndex(), -1);
                m_playingBase = true;
                m_alternativeDelay = RandomAlternativeDelay();
                m_time = 0.0f;
                CopyMatrix(m_moverMatrix, m_startMatrix);
            }
        }
    }

    if (m_playingBase && m_blendFrom && !m_earlyRoot) {
        m_blendFrom->GetRootMatrix(root);
        PlaceMover(root);
        CopyMatrix(m_startMatrix, m_moverMatrix);
    }
}

/** LocomotionStateAnim::Stop @ 0x820E0EE8 | size: 0xC8 [vtable slot 5] */
void LocomotionStateAnim::Stop() {
    LocomotionState::Stop();
    SetIdentity(m_startMatrix);
    SetIdentity(m_moverMatrix);
    m_time = 0.0f;
    m_startClip = nullptr;
    m_clip = nullptr;
    m_alternativeDelay = 0.0f;
    m_playingBase = true;
}

/**
 * LocomotionStateAnim::BlendFrom @ 0x820E0C10 | size: 0x1E8 [vtable slot 6]
 *
 * A positive phase starts the clip there. A negative one is an offset from
 * the progress of the state this one was already blending from, which is
 * read before that state is replaced and must exist.
 */
void LocomotionStateAnim::BlendFrom(LocomotionState* from, float duration, float phase) {
    m_clip = SelectClip(&m_baseClips, m_owner->m_animSource->GetSpeedIndex(), -1);
    m_startClip = m_clip;
    m_playingBase = true;
    m_alternativeDelay = RandomAlternativeDelay();

    if (phase > 0.0f) {
        m_time = m_clip->m_duration * phase;
        if (m_time - 1.0f >= 0.0f) {
            m_time = 1.0f;
        }
    } else if (phase < 0.0f) {
        const float wrapped = (float)std::fmod((double)(m_blendFrom->GetProgress() - phase), 1.0);
        m_time = m_clip->m_duration * wrapped;
    } else {
        m_time = 0.0f;
    }

    LocomotionState::BlendFrom(from, duration, phase);

    float root[16];
    m_blendFrom->GetRootMatrix(root);
    PlaceMover(root);
    CopyMatrix(m_startMatrix, m_moverMatrix);
}

/**
 * LocomotionStateAnim::Evaluate @ 0x820E0A10 | size: 0x200 [vtable slot 7]
 *
 * Samples the clip, moves its root to world space, then mixes in the state
 * that is being blended out.
 */
bool LocomotionStateAnim::Evaluate(AnimFrame* frame) {
    AnimClip_Sample(m_clip, m_time, frame, false, true);
    ApplyOverlay(frame);

    QuatPose pose;
    if (AnimFrame_GetPose(frame, kAnimDofTranslation, kAnimDofRotation, 0, &pose)) {
        float matrix[16];
        Quat_ToMatrix(matrix, pose.m_rotation);
        std::memcpy(&matrix[12], pose.m_translation, sizeof(pose.m_translation));
        Matrix_PostMultiply(matrix, m_moverMatrix);
        Quat_FromMatrix(pose.m_rotation, matrix);
        std::memcpy(pose.m_translation, &matrix[12], sizeof(pose.m_translation));
        AnimFrame_SetPose(frame, kAnimDofTranslation, kAnimDofRotation, 0, &pose);
    }

    if (!m_playingBase || !m_blendFrom) {
        return true;
    }

    for (int i = 0; i < m_blendFrame->m_dofCount; i++) {
        m_blendFrame->m_dofs[i]->SetToIdentity();
    }
    if (m_blendFrom->Evaluate(m_blendFrame)) {
        if (m_earlyRoot) {
            // Take the horizontal position from this state and the rest from where the old one was.
            float translation[4];
            float rotation[4];
            AnimFrame_GetRootTranslation(frame, 0, translation);
            Quat_FromMatrix(rotation, m_blendFromMatrix);
            AnimFrame_SetRootRotation(m_blendFrame, 0, rotation);
            translation[1] = m_blendFromMatrix[13];
            AnimFrame_SetRootTranslation(m_blendFrame, 0, translation);
        }
        const float weight = ClampUnit(m_blendTimeLeft / m_blendDuration);
        AnimFrame_Blend(frame, m_blendFrame, nullptr, nullptr, nullptr, weight, AnimDof_BlendCallback, 0);
    }
    return true;
}

/**
 * LocomotionStateAnim::GetLoopRootMatrix @ 0x820E0DF8 | size: 0xF0 [vtable slot 9]
 *
 * Root matrix at the start of the loop; for a clip that does not loop, the
 * current one. Returns whether the result came from a looping state.
 */
bool LocomotionStateAnim::GetLoopRootMatrix(float* matrix) {
    if (m_looping) {
        GetClipRootMatrix(matrix, m_startClip, 0.0f);
        Matrix_PostMultiply(matrix, m_startMatrix);
    } else {
        GetRootMatrix(matrix);
    }

    float old[16];
    if (LocomotionState::GetLoopRootMatrix(old)) {
        Matrix_Interpolate(matrix, matrix, old, m_blendTimeLeft / m_blendDuration);
        return true;
    }
    return m_looping;
}

/** LocomotionStateAnim::GetTimeRemaining @ 0x820E0FB0 | size: 0x1C [vtable slot 10] */
float LocomotionStateAnim::GetTimeRemaining() {
    return (m_clip->m_duration - m_time) / m_speedup;
}

/** LocomotionStateAnim::GetDuration @ 0x820E0FD0 | size: 0x14 [vtable slot 11] */
float LocomotionStateAnim::GetDuration() {
    return m_clip->m_duration / m_speedup;
}

/** LocomotionStateAnim::IsPlayingAlternative @ 0x820DF208 [vtable slot 15] */
bool LocomotionStateAnim::IsPlayingAlternative() {
    return !m_playingBase;
}

/**
 * LocomotionStateAnim::SelectClip @ 0x820E1178 | size: 0x194
 *
 * Without a match the speed falls back to 0 first, then the stance. At most
 * ten matching clips take part in the draw.
 */
AnimClip* LocomotionStateAnim::SelectClip(const ClipList* list, int speedIndex, int stanceIndex) {
    speedIndex = speedIndex < 0 ? 0 : speedIndex;
    stanceIndex = stanceIndex < 0 ? 0 : stanceIndex;

    const ClipChoice* candidates[kMaxCandidates];
    int count = 0;
    float totalWeight = 0.0f;
    for (;;) {
        for (int i = 0; i < list->m_count; i++) {
            const ClipChoice& choice = list->m_choices[i];
            if (choice.m_speedIndex == speedIndex && choice.m_stanceIndex == stanceIndex &&
                count < kMaxCandidates) {
                totalWeight += choice.m_weight;
                candidates[count++] = &choice;
            }
        }
        if (count > 0) {
            break;
        }
        if (speedIndex != 0) {
            speedIndex = 0;
        } else if (stanceIndex != 0) {
            stanceIndex = 0;
        } else {
            return nullptr;
        }
    }

    if (count == 1) {
        return candidates[0]->m_clip;
    }

    float remaining = NextRandomBits() * totalWeight * kRandomScale;
    for (int i = 0; i < count; i++) {
        remaining -= candidates[i]->m_weight;
        if (remaining <= 0.0f) {
            return candidates[i]->m_clip;
        }
    }
    return candidates[count - 1]->m_clip;
}

/**
 * LocomotionStateAnim::PlaceMover @ 0x820E0FE8 | size: 0xF0
 *
 * The direction comes from the owner's matrix and the position from world.
 * The height is the owner's, whatever the clip's root does.
 */
void LocomotionStateAnim::PlaceMover(const float* world) {
    float root[16];
    float inverseRoot[16];
    GetClipRootMatrix(root, nullptr, -1.0f);
    CopyMatrix(inverseRoot, root);
    Matrix_InvertInPlace(inverseRoot);

    // The original first stores inverseRoot * world here; every part of it is overwritten below.
    std::memcpy(m_moverMatrix, m_owner->m_matrix, 12 * sizeof(float));
    Matrix_PreMultiply(m_moverMatrix, root);
    std::memcpy(&m_moverMatrix[12], &world[12], 4 * sizeof(float));
    Matrix_PreMultiply(m_moverMatrix, inverseRoot);
    m_moverMatrix[13] = m_owner->m_matrix[13];
}

/** LocomotionStateAnim::GetClipRootMatrix @ 0x820E10D8 | size: 0x9C */
void LocomotionStateAnim::GetClipRootMatrix(float* matrix, const AnimClip* clip, float time) {
    if (!clip) {
        clip = m_clip;
    }
    if (time < 0.0f) {
        time = m_time;
    }

    QuatPose pose;
    AnimClip_Sample(clip, time, m_frame, false, true);
    AnimFrame_GetPose(m_frame, kAnimDofTranslation, kAnimDofRotation, 0, &pose);
    Quat_ToMatrix(matrix, pose.m_rotation);
    std::memcpy(&matrix[12], pose.m_translation, sizeof(pose.m_translation));
}

// ── LocomotionStateMf ───────────────────────────────────────────────────────

/** LocomotionStateMf::GetWeightedCoordinates @ 0x820E3148 | size: 0x68 */
float LocomotionStateMf::GetWeightedCoordinates(const Coordinates* coordinates) const {
    if (!m_looping) {
        return 0.0f;
    }
    float sum = 0.0f;
    const int count = (int)(coordinates->m_end - coordinates->m_begin);
    for (int i = 0; i < count; i++) {
        sum += coordinates->m_begin[i] * m_unkB0[i];
    }
    return sum * m_speedup;
}
