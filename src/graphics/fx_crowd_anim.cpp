/**
 * fx_crowd_anim.cpp — the animations of the audience
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "fx_crowd_anim.hpp"

#include <cmath>

#include "anim/clip_player.hpp"
#include "game/camera/replay_data.hpp"
#include "game/random_order.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/misc/rage_cm_types.hpp"

extern "C" void rage_free(void* pointer);    // @ 0x820C00C0
extern gdReplayMgr* g_pReplayMgr;            // @ 0x8271A2EC

namespace {

constexpr uint32_t TYPE_CROWD_ANIM = 0x825C2E24;

float RandomInRange(const float (&range)[2]) {
    constexpr float kRandomScale = 1.1920929e-07f;    // 2^-23
    return std::fmaf((range[1] - range[0]) * static_cast<float>(NextRandom() & 0x7FFFFF), kRandomScale, range[0]);
}

void Sample(const fxCrowdAnim* pAnim, int32_t part, float phase, const AnimFrame* pFrame) {
    const AnimClip* const pClip = pAnim->m_pClips[part];
    AnimClip_Sample(pClip, pClip->m_duration * phase, pFrame, false, true);
}

}  // namespace

// ── fxCrowdAnim ─────────────────────────────────────────────────────────────

/** fxCrowdAnim::fxCrowdAnim @ 0x823870E8 | size: 0x160 (was game_70E8) */
fxCrowdAnim::fxCrowdAnim(const rage::ResourceMap& map)
    : m_pName(m_pName), m_type(m_type), m_series(m_series), m_oneShot(m_oneShot), m_delayTime(m_delayTime),
      m_blendIn(m_blendIn), m_blendOut(m_blendOut), m_randomRange{m_randomRange[0], m_randomRange[1]},
      m_pClips{m_pClips[0], m_pClips[1], m_pClips[2]} {
    rage::Relocate(m_pName, map);
    for (AnimClip*& pClip : m_pClips) {
        rage::RelocateObject(pClip, map);
    }
}

/** fxCrowdAnim::~fxCrowdAnim @ 0x82387248 | size: 0xA4 (was atSingleton_7248_h) */
fxCrowdAnim::~fxCrowdAnim() {
    for (AnimClip* const pClip : m_pClips) {
        delete pClip;
    }
    rage_free(m_pName);
}

/** fxCrowdAnim::IsType @ 0x82387040 | size: 0x48 */
bool fxCrowdAnim::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CROWD_ANIM);
}

/** fxCrowdAnim::GetTypeName @ 0x82387088 | size: 0xC */
const char* fxCrowdAnim::GetTypeName() const {
    return "fxCrowdAnim";
}

/** fxCrowdAnim::RegisterFields @ 0x823872F0 | size: 0x124 */
void fxCrowdAnim::RegisterFields() {
    RegisterSerializedField(this, "AnimName", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Type", &m_type, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Series", &m_series, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "OneShot", &m_oneShot, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "DelayTime", &m_delayTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "BlendIn", &m_blendIn, &g_floatFieldType, 0);
    RegisterSerializedField(this, "BlendOut", &m_blendOut, &g_floatFieldType, 0);
    RegisterSerializedField(this, "RandomRange", &m_randomRange, &g_vector2FieldType, 0);
}

// ── fxCrowdPlayer ───────────────────────────────────────────────────────────

/** fxCrowdPlayer::fxCrowdPlayer @ 0x82386918 | size: 0x108 (was game_6918) */
fxCrowdPlayer::fxCrowdPlayer(const rage::ResourceMap& map)
    : m_weight(m_weight), m_pFrame(m_pFrame), m_pNextFrame(m_pNextFrame) {
    m_queue.Clear();
    rage::RelocateObject(m_pFrame, map);
    rage::RelocateObject(m_pNextFrame, map);
}

/** fxCrowdPlayer::Update @ 0x82386A20 | size: 0x42C (was LocomotionStateAnim_6A20_g) */
void fxCrowdPlayer::Update() {
    if (m_pCurrent == nullptr && !m_queue.IsEmpty()) {
        m_pCurrent = m_queue.Pop();
        m_phase = 0.0f;
        m_isEnding = false;
        m_speed = RandomInRange(m_pCurrent->m_randomRange);
        m_part = m_pCurrent->GetFirstPart();
    }

    if (m_pNext == nullptr && !m_queue.IsEmpty() && m_part != fxCrowdAnim::kOut) {
        if (m_queue.Front()->IsIdle() && !m_pCurrent->IsIdle()) {
            m_isEnding = true;
        } else {
            m_isEnding = false;
            m_pNext = m_queue.Pop();
            m_nextPhase = 0.0f;
            m_delay = RandomInRange(m_pNext->m_randomRange) * m_pNext->m_delayTime;
        }
    }

    const bool isFading = m_pNext != nullptr && m_delay <= 0.0f;
    if (m_delay > 0.0f) {
        m_delay -= rage::g_cm_frameTime;
    }

    Sample(m_pCurrent, m_part, m_phase, m_pFrame);
    if (isFading) {
        m_delay = 0.0f;
        Sample(m_pNext, m_part, m_nextPhase, m_pNextFrame);
        AdvancePhase(m_nextPhase, m_pNext, false);

        // The weight rises over the first part of the clip, and falls again over the last.
        float phase = m_nextPhase == 0.0f ? 1.0f : m_nextPhase;
        float length = m_pNext->m_blendIn;
        if (phase >= 1.0f - m_pNext->m_blendOut) {
            phase = 1.0f - phase;
            length = m_pNext->m_blendOut;
        }
        m_weight = phase >= length ? 1.0f : phase <= 0.0f ? 0.0f : phase / length;
        AnimFrame_Blend(m_pFrame, m_pNextFrame, nullptr, nullptr, nullptr, rage::cmSaturate(m_weight),
                        &AnimDof_BlendCallback, 0);
        if (m_weight >= 1.0f) {
            m_phase = m_nextPhase;
            m_pCurrent = m_pNext;
            m_pNext = nullptr;
            return;
        }
    }

    AdvancePhase(m_phase, m_pCurrent, true);
    if (m_isEnding && m_phase == 0.0f) {
        if (m_part == fxCrowdAnim::kLoop) {
            m_part = fxCrowdAnim::kOut;
        } else if (m_part == fxCrowdAnim::kOut) {
            m_pCurrent = nullptr;
            m_isEnding = false;
        }
    }
}

/** fxCrowdPlayer::AdvancePhase @ 0x82386E50 | size: 0xE4 (was LocomotionStateAnim_6E50_w) */
void fxCrowdPlayer::AdvancePhase(float& phase, const fxCrowdAnim* pAnim, bool isCurrent) {
    constexpr float kNormalSpeed = 0.75f;
    const float speed = g_pReplayMgr->m_state == gdReplayMgr::kPlaying ? gdGameData_GetPlaybackSpeed(g_pReplayMgr) : kNormalSpeed;
    const float duration = pAnim->m_pClips[m_part]->m_duration;
    const float step = duration > 0.0f ? rage::g_cm_frameTime / duration : 0.0f;
    phase = std::fmaf(m_speed * step, speed, phase);
    if (phase >= 1.0f) {
        phase = 0.0f;
        if (isCurrent && m_part == fxCrowdAnim::kIn) {
            m_part = fxCrowdAnim::kLoop;
        }
    }
}

/** fxCrowdPlayer::Queue @ 0x82386F38 | size: 0x108 (was pg_6F38_g) */
void fxCrowdPlayer::Queue(const fxCrowdAnim* pAnim) {
    if (!m_queue.IsEmpty() && !m_queue.Front()->IsOneShot()) {
        m_queue.Pop();
    }
    if (!m_queue.IsEmpty() && !m_queue.Front()->IsOneShot()) {
        return;
    }
    m_queue.Push(pAnim);
}
