/**
 * anim_player.cpp - playback of one clip and its root motion
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_player.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/at_map.hpp"
#include "rage/time_manager.hpp"

#include <cmath>
#include <cstring>

extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0
/**
 * A map with texts as its keys. Nothing in the game fills it; at the end of the program it is destroyed @ 0x8224D458.
 * The type of the values and the name are a guess: the code only shows 4 bytes that are not freed.
 */
static rage::atMap<atString, AnimClip*> s_clipsByName;    // @ 0x82619D10

namespace {

constexpr float kFramesPerSecond = 30.0f;                 // @ 0x82079BBC
constexpr float kSecondsPerFrame = 0.03333333507180214f;  // @ 0x82079BB8
constexpr float kAlmostOne       = 0.999f;                // @ 0x82079C48
constexpr float kLoopOffset      = 100.0f;                // @ 0x8202D118

/** @ 0x8240E6D0 */
void DoNothing() {}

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

namespace rage {

/** Functor0::CallFunction @ 0x821E7BC0 | size: 0x10 */
void Functor0::CallFunction(const Functor0& functor) {
    functor.m_function();
}

/** crAnimPlayer::Init @ 0x8224C810 | size: 0x120 */
void crAnimPlayer::Init() {
    m_onStop = netCallback();
    m_onStopped = Functor0(&DoNothing);
    m_onNextClip = Functor0(&DoNothing);

    m_nextClip = nullptr;
    m_clip = nullptr;
    m_mode = kModeNone;
    m_flags = 0;
    m_phase = 0.0f;
    m_previousPhase = 0.0f;
    m_rate = 1.0f;
    m_reservedAfterRate = 0.0f;
    m_reservedInitiallyOne = 1.0f;
    m_reservedBeforeRateScale = 0.0f;
    m_rateScale = 1.0f;
    m_reservedAfterRateScale = 0;
    m_reservedIds[0] = 0xFFFF;
    m_reservedIds[1] = 0xFFFF;
    m_reservedIds[2] = 0xFFFF;
    m_targetRateScale = 0.0f;
    m_rampSpeed = 0.0f;
}

/**
 * crAnimPlayer::crAnimPlayer @ 0x8224D0B0 | size: 0x2C0
 *
 * The callbacks cannot be saved, so there are none after loading.
 */
crAnimPlayer::crAnimPlayer(const ResourceMap& map) {
    m_onStop = netCallback();
    m_onStopped = Functor0(&DoNothing);
    m_onNextClip = Functor0(&DoNothing);
    m_flags &= ~kHasStopCallback;

    switch (m_mode) {
    case kModeNone:
        break;
    case kModeClip:
        Relocate(m_clip, map);
        Relocate(m_nextClip, map);
        break;
    case kModeReserved:
        Relocate(m_clip, map);
        break;
    case kModeGroup:
        Relocate(m_group, map);
        break;
    default:
        rage_DebugLog("unknown play type set, resource is probably bad");
        break;
    }
    Relocate(m_reservedAfterFlags, map);
    Relocate(m_reservedBeforeRate, map);
    Relocate(m_reservedBeforeTargetRateScale, map);
}

/** crAnimPlayer::Play @ 0x8224CDF0 | size: 0xB4 */
bool crAnimPlayer::Play(const AnimClip* clip, bool loop) {
    if (m_flags & kLocked) {
        return false;
    }
    if (m_mode != kModeNone) {
        Stop();
    }
    Init();

    m_clip = clip;
    m_mode = kModeClip;
    m_flags |= kPlaying;
    if (loop) {
        m_flags |= kLoop;
    } else {
        m_flags &= ~kLoop;
    }
    return true;
}

/** crAnimPlayer::GetRateRampStep @ 0x8224D048 | size: 0x18 */
float crAnimPlayer::GetRateRampStep() const {
    return m_rampSpeed * g_timeManager.m_frameTime;
}

/** crAnimPlayer::GetPhaseStep @ 0x8224D060 | size: 0x50 */
float crAnimPlayer::GetPhaseStep() const {
    return m_rate / FrameSteps(m_clip) * g_timeManager.m_frameTime * kFramesPerSecond;
}

/**
 * crAnimPlayer::Update @ 0x8224C930 | size: 0x4C0
 *
 * When the phase reaches 1 a waiting clip takes over, at a phase that covers
 * the same amount of time. Otherwise the flags decide whether the clip loops,
 * holds, turns round or stops.
 */
void crAnimPlayer::Update() {
    m_previousPhase = m_phase;
    m_reservedAfterRampSpeed = 0;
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
        m_phase = 0.0f;
        if (!m_group->m_isUpdating) {
            m_group->m_isUpdating = true;
            for (int i = 0; i < m_group->m_playerCount; ++i) {
                crAnimPlayer& player = m_group->m_players[i];
                if (player.IsPlaying()) {
                    player.Update();
                }
            }
            m_group->m_isUpdating = false;
        }
    } else if (m_mode == kModeClip) {
        m_phase += GetPhaseStep();

        if (m_phase >= 1.0f && m_nextClip != nullptr) {
            m_phase = static_cast<float>(fmod(m_phase, 1.0));
            m_reservedBeforeRateScale = 0.0f;
            if (m_flags & kKeepsReserved) {
                m_flags &= ~kKeepsReserved;
            } else {
                m_reservedAfterRate = 0.0f;
                m_reservedInitiallyOne = 1.0f;
            }

            const float oldRate = m_rate;
            const float newClipStep = kFramesPerSecond / FrameSteps(m_nextClip);
            const float oldClipStep = kFramesPerSecond / FrameSteps(m_clip);

            m_rate = 1.0f;
            m_clip = m_nextClip;
            m_nextClip = nullptr;
            if (m_flags & kNextClipLoops) {
                m_flags |= kLoop;
            } else {
                m_flags &= ~kLoop;
            }
            m_flags &= ~kNextClipLoops;

            m_onNextClip();  // may change the rate or the phase
            m_phase *= (m_rate * newClipStep) / (oldClipStep * oldRate);
        } else if (m_phase >= 1.0f) {
            m_flags |= kReachedEnd;
            if (m_flags & kLoop) {
                m_phase = static_cast<float>(fmod(m_phase, 1.0));
                m_reservedAfterRate = 0.0f;
                m_reservedBeforeRateScale = 0.0f;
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
 * crAnimPlayer::Stop @ 0x8224CEA8 | size: 0x134
 *
 * The clip pointer and the mode stay set. Both callbacks are replaced by ones
 * that do nothing once m_onStopped has run.
 */
void crAnimPlayer::Stop() {
    if (m_mode == kModeNone) {
        return;
    }
    m_flags &= ~kPlaying;

    if (m_flags & kHasStopCallback) {
        m_flags &= ~kHasStopCallback;
        m_onStop.Invoke(nullptr);
        m_onStop = netCallback();
    }

    m_onStopped();
    m_nextClip = nullptr;
    m_onStopped = Functor0(&DoNothing);
    m_onNextClip = Functor0(&DoNothing);
}

/** crAnimPlayer::Sample @ 0x8224CFE0 | size: 0x68 */
bool crAnimPlayer::Sample(const AnimFrame* frame) const {
    const float time = m_clip->m_duration * m_phase;
    if (m_clip->m_flags & AnimClip::kHasMover) {
        return AnimClip_SampleWithMotion(m_clip, time, kSecondsPerFrame, frame);
    }
    return AnimClip_Sample(m_clip, time, frame, false, true);
}

}  // namespace rage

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
