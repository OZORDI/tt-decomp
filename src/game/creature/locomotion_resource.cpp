/**
 * locomotion_resource.cpp - restores the locomotion of a creature after loading
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A creature comes from a resource file with its controller, the states and
 * their clips. These constructors run over the loaded objects; see
 * rage/data/resource_map.hpp.
 */

#include "locomotion_controller.hpp"
#include "locomotion_state.hpp"
#include "rage/animation/motion_clip.hpp"
#include "rage/animation/motion_clip_factory.hpp"
#include "rage/animation/registered_playback.hpp"
#include "rage/data/resource_map.hpp"

using rage::Relocate;
using rage::RelocateObject;
using rage::RelocateOrClear;

// ── States ──────────────────────────────────────────────────────────────────

/** LocomotionState::LocomotionState @ 0x820DF698 | size: 0x1D8 */
LocomotionState::LocomotionState(const rage::ResourceMap& map) {
    Relocate(m_owner, map);
    Relocate(m_blendFrom, map);
    Relocate(m_overlayClip, map);
    Relocate(m_firstOverlayBone, map);
    Relocate(m_lastOverlayBone, map);
    RelocateObject(m_frame, map);
    RelocateObject(m_blendFrame, map);
}

/** LocomotionStateAnim::ClipList::ClipList @ 0x820E7350 | size: 0x90 */
LocomotionStateAnim::ClipList::ClipList(const rage::ResourceMap& map)
    : m_choices(m_choices), m_count(m_count), m_capacity(m_capacity) {
    Relocate(m_choices, map);
    for (int i = 0; i < m_count; ++i) {
        RelocateOrClear(m_choices[i].m_clip);
    }
}

LocomotionStateAnim::LocomotionStateAnim(const rage::ResourceMap& map)
    : LocomotionState(map), m_baseClips(map), m_alternativeClips(map) {
    RelocateOrClear(m_clip);
    RelocateOrClear(m_startClip);
}

/** LocomotionClips::LocomotionClips @ 0x82232F18 | size: 0x1D8 */
LocomotionClips::LocomotionClips(const rage::ResourceMap& map)
    : m_clips(rage::RestoreVector(m_clips, map)), m_isUnlimited(m_isUnlimited) {
    for (size_t i = 0; i < m_clips.size(); ++i) {
        RelocateObject(m_clips[i], map);
    }
}

/** LocomotionStateMf::LocomotionStateMf @ 0x820E13A0 | size: 0x1D0 */
LocomotionStateMf::LocomotionStateMf(const rage::ResourceMap& map)
    : LocomotionState(map), m_clipSpeeds(map), m_limits(map) {
    RelocateObject(m_clips, map);
    Relocate(m_weights, map);
    if (m_weights != nullptr) {
        new (m_weights) std::vector<float>(rage::RestoreVector(*m_weights, map));
    }
    RelocateObject(m_curve, map);
    RelocateObject(m_playback, map);
}

// ── Controller ──────────────────────────────────────────────────────────────

/** LocomotionBlender::LocomotionBlender @ 0x820E33A0 | size: 0x1A8 */
LocomotionBlender::LocomotionBlender(const rage::ResourceMap& map) : m_states(map) {
    Relocate(m_controller, map);
    Relocate(m_state, map);
    for (int i = 0; i < m_states.GetCount(); ++i) {
        Relocate(m_states[i], map);
        LocomotionState* state = m_states[i];
        if (state == nullptr) {
            continue;
        }
        if (state->m_kind == LocomotionState::kKindAnim) {
            new (state) LocomotionStateAnim(map);
        } else if (state->m_kind == LocomotionState::kKindMf) {
            new (state) LocomotionStateMf(map);
        }
    }
}

/**
 * LocomotionSpeedSettings::LocomotionSpeedSettings @ 0x820E3758 | size: 0x268
 *
 * The original treats the first word of every transition as a pointer too,
 * although all other code reads it as the float m_target.m_begin. A value of
 * zero stays as it is.
 */
LocomotionSpeedSettings::LocomotionSpeedSettings(const rage::ResourceMap& map)
    : m_transitions(map), m_actions(map), m_blockedAngles(map), m_leftStartPhases(map), m_rightStartPhases(map) {
    for (int i = 0; i < m_actions.GetCount(); ++i) {
        new (&m_actions[i].m_rates) atArray<LocomotionRates>(map);
    }
    for (int from = 0; from < m_actions.GetCount(); ++from) {
        new (&m_transitions[from]) atArray<LocomotionTransition>(map);
        for (int to = 0; to < m_transitions[from].GetCount(); ++to) {
            uint32_t firstWord;
            std::memcpy(&firstWord, &m_transitions[from][to], sizeof(firstWord));
            Relocate(firstWord, map);
            std::memcpy(static_cast<void*>(&m_transitions[from][to]), &firstWord, sizeof(firstWord));
        }
    }
}

/** LocomotionController::LocomotionController @ 0x820E3B70 | size: 0x160 */
LocomotionController::LocomotionController(const rage::ResourceMap& map)
    : m_frame(map),
      m_position(m_position),
      m_velocity(m_velocity),
      m_animationOffset(m_animationOffset),
      m_error(m_error),
      m_blender(map),
      m_speedSettings(map) {
    for (int mode = 0; mode < kLocomotionModeCount; ++mode) {
        new (&m_speedSettings[mode]) LocomotionSpeedSettings(map);
    }
    Relocate(m_hierarchy, map);
    if (m_hierarchy != nullptr) {
        new (m_hierarchy) rage::mfHierarchyRAGE(map);
    }
    Relocate(m_skeletonData, map);
}
