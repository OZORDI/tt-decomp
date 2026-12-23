/**
 * anim_player.cpp - playback of one clip and its root motion
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_player.hpp"
#include "rage/animation/anim_math.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "platform/host_address.h"

#include <cmath>
#include <cstring>

extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0
extern float g_frameTimer[];  // @ 0x825CAEB8  [2] is the frame time, 1/60 at start

namespace {

constexpr float kFramesPerSecond = 30.0f;                 // @ 0x82079BBC
constexpr float kSecondsPerFrame = 0.03333333507180214f;  // @ 0x82079BB8
constexpr float kAlmostOne       = 0.999f;                // @ 0x82079C48
constexpr float kLoopOffset      = 100.0f;                // @ 0x8202D118

constexpr uint32_t kVtable       = 0x8204FD00;

template <class T> T* FromAddress(uint32_t address) {
    return reinterpret_cast<T*>(HostPointer(address));
}

const AnimClip* ClipAt(uint32_t address) {
    return FromAddress<const AnimClip>(address);
}

void Invoke(AnimPlayerCallback& callback) {
    FromAddress<void(AnimPlayerCallback*)>(callback.m_invoke)(&callback);
}

/** Calls the function of a callback object. @ 0x821E7BC0 | size: 0x10, shared with the camera patterns */
void InvokeTarget(AnimPlayerCallback* callback) {
    FromAddress<void()>(callback->m_target)();
}

/** @ 0x8240E6D0 */
void DoNothing() {}

template <class Function> uint32_t AddressOfFunction(Function* function) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(function));
}

/** Fills in a callback that does nothing. The second word is left alone. */
void ResetCallback(AnimPlayerCallback& callback) {
    callback.m_target = AddressOfFunction(&DoNothing);
    callback.m_unk08 = 0;
    callback.m_invoke = AddressOfFunction(&InvokeTarget);
}

/** Number of frame steps in a clip, at least 1. */
float FrameSteps(const AnimClip* clip) {
    const float steps = fmaf(clip->m_duration, kFramesPerSecond, 1.0f) - 1.0f;
    return (1.0f - steps >= 0.0f) ? 1.0f : steps;
}

/** Temporary samples of the root motion. */
struct RotationDof : AnimDofQuaternion {
    RotationDof() : AnimDofQuaternion(kAnimDofMoverRotation, 0) {}
};

struct TranslationDof : AnimDofVector3 {
    TranslationDof() : AnimDofVector3(kAnimDofMoverTranslation, 0) {}
};

}  // namespace

// ── Player ──────────────────────────────────────────────────────────────────

/**
 * crAnimBlenderState_Init @ 0x8224C810 | size: 0x120
 *
 * The original copies uninitialised stack words into the second word of both
 * callbacks; they are left alone here.
 */
void crAnimBlenderState_Init(void* playerPtr) {
    AnimPlayer* player = static_cast<AnimPlayer*>(playerPtr);

    std::memset(player->m_onStop, 0, sizeof(player->m_onStop));
    ResetCallback(player->m_onStopped);
    ResetCallback(player->m_onNextClip);

    player->m_nextClip = 0;
    player->m_clip = 0;
    player->m_mode = AnimPlayer::kModeNone;
    player->m_flags = 0;
    player->m_phase = 0.0f;
    player->m_previousPhase = 0.0f;
    player->m_rate = 1.0f;
    player->m_unk7C = 0.0f;
    player->m_unk80 = 1.0f;
    player->m_unk84 = 0.0f;
    player->m_rateScale = 1.0f;
    player->m_unk8C = 0;
    player->m_unk8E = 0xFFFF;
    player->m_unk90 = 0xFFFF;
    player->m_unk92 = 0xFFFF;
    player->m_targetRateScale = 0.0f;
    player->m_rampSpeed = 0.0f;
}

/**
 * AnimPlayer::AnimPlayer @ 0x8224D0B0 | size: 0x2C0
 *
 * The callbacks cannot be saved, so there are none after loading.
 */
AnimPlayer::AnimPlayer(const rage::ResourceMap& map) {
    m_vtable = kVtable;
    std::memset(m_onStop, 0, sizeof(m_onStop));
    ResetCallback(m_onStopped);
    ResetCallback(m_onNextClip);
    m_flags &= ~kUnk0800;

    switch (m_mode) {
    case kModeNone:
        break;
    case kModeClip:
        rage::Relocate(m_clip, map);
        rage::Relocate(m_nextClip, map);
        break;
    case kModeUnk2:
    case kModeGroup:
        rage::Relocate(m_clip, map);
        break;
    default:
        nop_8240E6D0("unknown play type set, resource is probably bad");
        break;
    }
    rage::Relocate(m_unk4C, map);
    rage::Relocate(m_unk74, map);
    rage::Relocate(m_unk94, map);
}

/** AnimPlayer_PlayClip @ 0x8224CDF0 (was util_CDF0) | size: 0xB4 */
bool AnimPlayer_PlayClip(void* playerPtr, const void* clip, uint32_t loop) {
    AnimPlayer* player = static_cast<AnimPlayer*>(playerPtr);

    if (player->m_flags & AnimPlayer::kLocked) {
        return false;
    }
    if (player->m_mode != AnimPlayer::kModeNone) {
        player->Stop();
    }
    crAnimBlenderState_Init(player);

    player->m_clip = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(clip));
    player->m_mode = AnimPlayer::kModeClip;
    player->m_flags |= AnimPlayer::kPlaying;
    if (static_cast<uint8_t>(loop) != 0) {
        player->m_flags |= AnimPlayer::kLoop;
    } else {
        player->m_flags &= ~AnimPlayer::kLoop;
    }
    return true;
}

/** AnimPlayer::GetRateRampStep @ 0x8224D048 | size: 0x18 */
float AnimPlayer::GetRateRampStep() const {
    return m_rampSpeed * g_frameTimer[2];
}

/** AnimPlayer::GetPhaseStep @ 0x8224D060 | size: 0x50 */
float AnimPlayer::GetPhaseStep() const {
    return m_rate / FrameSteps(ClipAt(m_clip)) * g_frameTimer[2] * kFramesPerSecond;
}

/**
 * AnimPlayer::Update @ 0x8224C930 | size: 0x4C0
 *
 * When the phase reaches 1 a waiting clip takes over, at a phase that covers
 * the same amount of time. Otherwise the flags decide whether the clip loops,
 * holds, turns round or stops.
 */
void AnimPlayer::Update() {
    m_previousPhase = m_phase;
    m_unkA0 = 0;
    m_flags &= ~kReachedEnd;

    if (!(m_flags & kPlaying) || (m_flags & kPaused)) {
        return;
    }

    if (m_flags & kRateRamp) {
        const float step = GetRateRampStep();
        const float remaining = m_targetRateScale - m_rateScale;
        if (fabsf(remaining) <= step) {
            m_flags &= ~kRateRamp;
            m_rateScale = m_targetRateScale;
        } else {
            float direction = 0.0f;
            if (remaining > 0.0f) {
                direction = 1.0f;
            } else if (remaining < 0.0f) {
                direction = -1.0f;
            }
            m_rateScale = fmaf(direction, step, m_rateScale);
        }
    }

    if (m_mode == kModeGroup) {
        AnimPlayerGroup* group = FromAddress<AnimPlayerGroup>(m_clip);
        m_phase = 0.0f;
        if (!group->m_isUpdating) {
            group->m_isUpdating = 1;
            for (int i = 0; i < group->m_playerCount; ++i) {
                AnimPlayer& player = FromAddress<AnimPlayer>(group->m_players)[i];
                if (player.IsPlaying()) {
                    player.Update();
                }
            }
            group->m_isUpdating = 0;
        }
    } else if (m_mode == kModeClip) {
        m_phase += GetPhaseStep();

        if (m_phase >= 1.0f && m_nextClip != 0) {
            m_phase = static_cast<float>(fmod(m_phase, 1.0));
            m_unk84 = 0.0f;
            if (m_flags & kUnk2000) {
                m_flags &= ~kUnk2000;
            } else {
                m_unk7C = 0.0f;
                m_unk80 = 1.0f;
            }

            const float oldRate = m_rate;
            const float newClipStep = kFramesPerSecond / FrameSteps(ClipAt(m_nextClip));
            const float oldClipStep = kFramesPerSecond / FrameSteps(ClipAt(m_clip));

            m_rate = 1.0f;
            m_clip = m_nextClip;
            m_nextClip = 0;
            if (m_flags & kNextClipLoops) {
                m_flags |= kLoop;
            } else {
                m_flags &= ~kLoop;
            }
            m_flags &= ~kNextClipLoops;

            Invoke(m_onNextClip);  // may change the rate or the phase
            m_phase *= (m_rate * newClipStep) / (oldClipStep * oldRate);
        } else if (m_phase >= 1.0f) {
            m_flags |= kReachedEnd;
            if (m_flags & kLoop) {
                m_phase = static_cast<float>(fmod(m_phase, 1.0));
                m_unk7C = 0.0f;
                m_unk84 = 0.0f;
            } else if (m_flags & kHoldAtEnd) {
                m_phase = kAlmostOne;
            } else if (m_flags & kPingPong) {
                m_rate = -m_rate;
                m_phase = kAlmostOne;
            } else {
                m_phase = 1.0f;
                Stop();
            }
        } else if (m_phase < 0.0f) {
            m_flags |= kReachedEnd;
            if (m_flags & kLoop) {
                m_phase = static_cast<float>(fmod(m_phase + kLoopOffset, 1.0));
            } else {
                m_phase = 0.0f;
                if (!(m_flags & kHoldAtEnd)) {
                    if (m_flags & kPingPong) {
                        m_rate = -m_rate;
                    } else {
                        Stop();
                    }
                }
            }
        }
    }

    if (m_previousPhase > m_phase) {
        m_previousPhase = 0.0f;
    }
}

/**
 * AnimPlayer::Stop @ 0x8224CEA8 | size: 0x134
 *
 * The clip pointer and the mode stay set. Both callbacks are replaced by ones
 * that do nothing once m_onStopped has run.
 */
void AnimPlayer::Stop() {
    if (m_mode == kModeNone) {
        return;
    }
    m_flags &= ~kPlaying;

    if (m_flags & kUnk0800) {
        m_flags &= ~kUnk0800;
        // The original layout of netCallback is four 32-bit words.
        netCallback onStop;
        onStop.m_object = FromAddress<void>(m_onStop[0]);
        onStop.m_function = FromAddress<void>(m_onStop[1]);
        onStop.m_argument = FromAddress<void>(m_onStop[2]);
        onStop.m_kind = static_cast<int32_t>(m_onStop[3]);
        onStop.Invoke(nullptr);
        std::memset(m_onStop, 0, sizeof(m_onStop));
    }

    Invoke(m_onStopped);
    m_nextClip = 0;
    ResetCallback(m_onStopped);
    ResetCallback(m_onNextClip);
}

/** AnimPlayer::Sample @ 0x8224CFE0 | size: 0x68 */
bool AnimPlayer::Sample(const AnimFrame* frame) const {
    const AnimClip* clip = ClipAt(m_clip);
    const float time = clip->m_duration * m_phase;
    if (clip->m_flags & AnimClip::kHasMover) {
        return AnimClip_SampleWithMotion(clip, time, kSecondsPerFrame, frame);
    }
    return AnimClip_Sample(clip, time, frame, false, true);
}

// ── Root motion ─────────────────────────────────────────────────────────────

/** AnimClip_GetMoverMotion @ 0x82248C58 | size: 0x158 */
bool AnimClip_GetMoverMotion(const AnimClip* clip, float time, float step, QuatPose* motion) {
    RotationDof rotation;
    TranslationDof translation;
    if (!AnimClip_SampleDof(clip, time, &rotation) || !AnimClip_SampleDof(clip, time, &translation)) {
        return false;
    }

    float clampedTime = (time >= 0.0f) ? time : 0.0f;
    if (clampedTime - clip->m_duration >= 0.0f) {
        clampedTime = clip->m_duration;
    }
    const float clampedStep = (-step >= 0.0f) ? 0.0f : step;
    if (!AnimClip_MakeMoverRelative(clip, clampedTime, clampedStep, &rotation, &translation)) {
        return false;
    }

    std::memcpy(motion->m_rotation, rotation.m_value, sizeof(motion->m_rotation));
    std::memcpy(motion->m_translation, translation.m_value, sizeof(motion->m_translation));
    return true;
}

/** AnimClip_SampleWithMotion @ 0x82248AF8 | size: 0x15C */
bool AnimClip_SampleWithMotion(const AnimClip* clip, float time, float step, const AnimFrame* frame) {
    const bool complete = AnimClip_Sample(clip, time, frame, false, true);
    if (!(clip->m_flags & AnimClip::kHasMover)) {
        return complete;
    }

    AnimDof* rotationDof = AnimFrame_FindDof(frame, 6, 0);
    AnimDof* translationDof = AnimFrame_FindDof(frame, 5, 0);
    if (rotationDof == nullptr || translationDof == nullptr) {
        return false;
    }

    // Clamp in frames, then convert back to seconds.
    const float lastFrame = static_cast<float>(clip->m_frameCount - 1);
    const float framesPerSecond = (1.0f / clip->m_duration) * lastFrame;

    float timeInFrames = framesPerSecond * time;
    timeInFrames = (timeInFrames >= 0.0f) ? timeInFrames : 0.0f;
    if (timeInFrames - static_cast<float>(clip->m_frameCount) >= 0.0f) {
        timeInFrames = static_cast<float>(clip->m_frameCount);
    }
    float stepInFrames = framesPerSecond * step;
    stepInFrames = (-stepInFrames >= 0.0f) ? 0.0f : stepInFrames;

    return AnimClip_MakeMoverRelative(clip, clip->m_duration * timeInFrames / lastFrame,
                                      clip->m_duration * stepInFrames / lastFrame, rotationDof,
                                      translationDof);
}

/**
 * AnimClip_MakeMoverRelative @ 0x82248DB0 | size: 0x1E8
 *
 * The step is limited to `time`. Without a step, or when the clip has no
 * mover, the motion is zero.
 */
bool AnimClip_MakeMoverRelative(const AnimClip* clip, float time, float step, AnimDof* rotationDof,
                                AnimDof* translationDof) {
    const float usedStep = (time - step >= 0.0f) ? step : time;
    if (usedStep > 0.0f) {
        float current[16];
        Quat_ToMatrix(current, rotationDof->GetQuaternion());
        std::memcpy(&current[12], translationDof->GetVector(), 4 * sizeof(float));

        const float earlierTime = time - usedStep;
        RotationDof earlierRotation;
        TranslationDof earlierTranslation;
        if (AnimClip_SampleDof(clip, earlierTime, &earlierRotation) &&
            AnimClip_SampleDof(clip, earlierTime, &earlierTranslation)) {
            float earlier[16];
            Quat_ToMatrix(earlier, earlierRotation.m_value);
            std::memcpy(&earlier[12], earlierTranslation.m_value, 4 * sizeof(float));
            Matrix_InvertInPlace(earlier);
            Matrix_PostMultiply(current, earlier);

            float rotation[4];
            Quat_FromMatrix(rotation, current);
            rotationDof->SetQuaternion(rotation);
            translationDof->SetVector(&current[12]);
            return true;
        }
    }

    rotationDof->SetToIdentity();
    translationDof->SetToIdentity();
    return true;
}
