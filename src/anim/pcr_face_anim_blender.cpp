/**
 * pcr_face_anim_blender.cpp - animations of the face, on top of the body's
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The face is built up in m_clipFrame: a clip that always runs, then a slow
 * idle clip, then either the clip of the current swing or a blink. m_frame
 * gets the result, of which m_faceFilter lets the bones of the face through to
 * the body.
 */

#include "anim/pcr_face_anim_blender.hpp"

#include "anim/pcr_swing_blender.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/player/pong_player_internal.hpp"
#include "rage/animation/anim_player.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/sys_param.hpp"

#include <cstring>

extern "C" void* atHashMap_Find(void* table, const void* key);  // @ 0x8234C208
extern "C" void atHashMap_Clear(void* map);     // @ 0x8234C0E0
extern "C" void rage_free(void* memory);          // @ 0x820C00C0
extern uint32_t g_prngState[2];                 // @ 0x825CA2C8  value, carry
extern uint8_t g_faceAnimDirty;                 // @ 0x82606324  MESSAGE_FACE_ENDING was sent for the active clip

// Command line options: name, value. The value is null unless it was given.
sysParam g_optionNoFace("noface");  // @ 0x825C9EB0
sysParam g_optionNoFaceBlink("nofaceblink");  // @ 0x825C9EC4
sysParam g_optionNoFaceDelay("nofacedelay");  // @ 0x825C9ED8
sysParam g_optionDebugFace("debugface");  // @ 0x825C9F00
sysParam g_optionNoFaceAnim("nofaceanim");  // @ 0x825C9F14

using namespace pongGuest;

namespace {

constexpr float kFrameRate = 30.0f;           // @ 0x82079BBC
constexpr float kEndingFrames = 3.0f;         // @ 0x825C2EA0
constexpr float kMinBlinkDelay = 3.0f;        // @ 0x825C2EA0
constexpr float kBlinkDelayScale = 7.0f / 8388607.0f;  // @ 0x8207A084  adds up to 7 s

enum FaceMessage {
    MESSAGE_FACE_ENDED   = 0x580E,
    MESSAGE_FACE_ENDING  = 0x580F,
    MESSAGE_FACE_STARTED = 0x5810,  // with the name of the clip
    MESSAGE_FACE_EMOTE   = 0x5811,  // with m_unk00 and the name
    MESSAGE_FACE_SERVE   = 0x5812,  // with the name
};

float MatchTime() {
    return FieldAt<float>(g_pongMatchTiming, 0x30);
}

/** 0 to 1; NaN becomes 0. */
float Saturate(float value) {
    const float raised = value >= 0.0f ? value : 0.0f;
    return raised - 1.0f >= 0.0f ? 1.0f : raised;
}

/** Next value of the game's multiply-with-carry generator. */
uint32_t NextRandom() {
    const uint64_t product = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
    g_prngState[0] = static_cast<uint32_t>(product);
    g_prngState[1] = static_cast<uint32_t>(product >> 32);
    return g_prngState[0];
}
int32_t RandomIndex(int32_t count) {
    return static_cast<int32_t>(NextRandom() & 0x7FFFFFFF) % count;
}

void BlendFrame(AnimFrame* target, const AnimFrame* source, float weight) {
    AnimFrame_Blend(target, source, nullptr, nullptr, nullptr, Saturate(weight), AnimDof_BlendCallback, 0);
}
void BlendBones(AnimFrame* target, const AnimFrame* source, float weight, const AnimBoneWeightFilter* filter) {
    AnimFrame_Blend(target, source, nullptr, AnimFilter_BoneWeight, filter, Saturate(weight),
                    AnimDof_BlendCallback, 0);
}

int PlayerTargets(int32_t playerIndex) {
    return ((1u << (playerIndex & 0x3F)) & 0xFF) | 0x40;
}

void DeleteObject(void* object) {
    if (object) {
        CallVirtual<void*>(object, 0, 1);
    }
}

void FreeClips(const FaceClipMap& map) {
    for (int i = 0; i < map.m_bucketCount; i++) {
        for (FaceClipMap::Node* node = map.m_buckets[i]; node; node = node->m_next) {
            if (ClipPlayer* clip = node->m_clip) {
                rage_free(clip->m_name);
                rage_free(clip);
            }
        }
    }
}

void FreeEntries(FaceUnkTable* table) {
    for (int i = 0; i < table->m_count; i++) {
        if (FaceUnkTable::Entry* entry = table->m_entries[i]) {
            rage_free(entry->m_data);
            entry->m_unk04 = 0;
            rage_free(entry);
        }
    }
}

}  // namespace

/** pcrFaceAnimBlender::Destroy @ 0x820C0C50 | size: 0x50 */
pcrFaceAnimBlender* pcrFaceAnimBlender::Destroy(int flags) {
    Destruct();
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** Restores the clip of a list or map after loading. @ 0x820C2BA0, and a jump to it @ 0x820C0C48 */
static void RestoreClip(const rage::ResourceMap& map, ClipPlayer*& clip) {
    rage::Relocate(clip, map);
    if (clip) {
        rage::Relocate(clip->m_name, map);
        rage::Relocate(clip->m_clip, map);
    }
}

/** Restores a map after loading. @ 0x820C2A58 */
static void RestoreMap(FaceClipMap& clips, const rage::ResourceMap& map) {
    rage::RelocateHashMap(clips.m_buckets, clips.m_bucketCount, map, [&map](FaceClipMap::Node* node) {
        rage::Relocate(node->m_key, map);
        RestoreClip(map, node->m_clip);
    });
}

/** Restores one block of a table after loading. @ 0x820C2CF0 */
static void RestoreEntry(const rage::ResourceMap& map, FaceUnkTable::Entry*& entry) {
    rage::Relocate(entry, map);
    if (entry) {
        rage::Relocate(entry->m_data, map);
        rage::Relocate(entry->m_unk04, map);
    }
}

static void RestoreEntries(FaceUnkTable* table, const rage::ResourceMap& map) {
    for (int32_t i = 0; i < table->m_count; ++i) {
        RestoreEntry(map, table->m_entries[i]);
    }
}

/** pcrFaceAnimBlender(map) @ 0x820C0CA0 | size: 0x4E8 */
pcrFaceAnimBlender::pcrFaceAnimBlender(const rage::ResourceMap& map) {
    m_vtable = reinterpret_cast<void**>(static_cast<uintptr_t>(0x820276D0));
    m_anticipationTime = 0.0f;
    m_contactTime = 0.0f;
    m_endTime = 0.0f;

    RestoreMap(m_serveClips, map);
    RestoreMap(m_emoteClips, map);
    RestoreMap(m_postPointClips, map);
    rage::Relocate(m_unkB8, map);
    for (FaceClipList*& list : m_lists) {
        rage::Relocate(list, map);
        if (list) {
            rage::Relocate(list->m_clips, map);
        }
        for (int32_t i = 0; i < list->m_count; ++i) {
            RestoreClip(map, list->m_clips[i]);
        }
    }
    rage::Relocate(m_unk40, map);
    rage::Relocate(m_base, map);
    rage::Relocate(m_idle, map);

    rage::RelocateObject(m_frame, map);
    rage::RelocateObject(m_clipFrame, map);
    rage::RelocateObject(m_idleFrame, map);
    rage::RelocateObject(m_faceFilter, map);
    rage::RelocateObject(m_blinkFilter, map);
    rage::Relocate(m_unkBC, map);
    rage::Relocate(m_unkC0, map);
    rage::Relocate(m_unkC4, map);
    RestoreEntries(m_unkBC, map);
    RestoreEntries(m_unkC0, map);
    RestoreEntries(m_unkC4, map);
    m_blink = nullptr;
}

/** pcrFaceAnimBlender::Destruct @ 0x820C1188 | size: 0x730 */
void pcrFaceAnimBlender::Destruct() {
    for (FaceClipList* list : m_lists) {
        rage_free(list->m_clips);
        list->m_clips = nullptr;
        list->m_count = 0;
        list->m_capacity = 0;
        rage_free(list);
    }
    FreeClips(m_serveClips);
    FreeClips(m_emoteClips);
    FreeClips(m_postPointClips);
    FreeEntries(m_unkBC);
    FreeEntries(m_unkC0);
    FreeEntries(m_unkC4);
    rage_free(m_unkBC);
    rage_free(m_unkC0);
    rage_free(m_unkC4);
    DeleteObject(m_frame);
    DeleteObject(m_clipFrame);
    DeleteObject(m_idleFrame);
    delete m_faceFilter;
    delete m_blinkFilter;
    atHashMap_Clear(&m_postPointClips);
    atHashMap_Clear(&m_emoteClips);
    atHashMap_Clear(&m_serveClips);
}

/** pcrFaceAnimBlender::GetWeight @ 0x820C1910 | size: 0x68 */
float pcrFaceAnimBlender::GetWeight(const ClipPlayer* clip) const {
    float distance = clip->m_phase;
    if (distance == 0.0f) {
        distance = 1.0f;
    }
    float ramp = clip->m_fadeIn;
    if (distance >= 1.0f - clip->m_fadeOut) {
        ramp = clip->m_fadeOut;
        distance = 1.0f - distance;
    }
    if (distance >= ramp) {
        return 1.0f;
    }
    return distance <= 0.0f ? 0.0f : distance / ramp;
}

/** Not a function of its own in the original. */
void pcrFaceAnimBlender::Reset() {
    m_unk0C = 0.0f;
    m_unk10 = 0.0f;
    m_eventTime = 0.0f;
    if (m_active)
        m_active->m_phase = 0.0f;
    m_active = nullptr;
    g_faceAnimDirty = 0;
    ChooseIdle();
    m_blinkTimer = static_cast<float>(NextRandom() & 0x7FFFFF) * kBlinkDelayScale + kMinBlinkDelay;
}

/** pcrFaceAnimBlender::UpdateBlink @ 0x820C1978 | size: 0x214 */
void pcrFaceAnimBlender::UpdateBlink() {
    m_blinkTimer -= g_cm_frameTime;
    if (m_blinkTimer < 0.0f) {
        m_blinkTimer = static_cast<float>(NextRandom() & 0x7FFFFF) * kBlinkDelayScale + kMinBlinkDelay;
        const FaceClipList* list = m_lists[FACE_LIST_BLINK];
        if (m_isEnabled && !m_blink && list->m_count != 0) {
            m_blink = list->m_clips[RandomIndex(list->m_count)];
        }
    }

    if (m_blink && !g_optionNoFaceBlink.IsSet() && !g_optionNoFaceAnim.IsSet()) {
        m_blink->SampleAndAdvance(m_clipFrame);
        BlendBones(m_frame, m_clipFrame, GetWeight(m_blink), m_blinkFilter);
        if (m_blink->m_phase == 0.0f) {
            m_blink = nullptr;
        }
    }
}

/** pcrFaceAnimBlender::UpdateActive @ 0x820C1B90 | size: 0x154 */
void pcrFaceAnimBlender::UpdateActive() {
    if (!m_active->m_clip) {
        return;
    }
    m_active->SampleAndAdvance(m_clipFrame);

    const float duration = m_active->m_clip->m_duration;
    const bool isEnding = m_active->m_phase * duration * kFrameRate >= duration * kFrameRate - kEndingFrames;
    if (isEnding && !g_faceAnimDirty) {
        PostGameMessage(MESSAGE_FACE_ENDING, PlayerTargets(m_playerIndex), 0, nullptr);
        g_faceAnimDirty = 1;
    }

    BlendFrame(m_frame, m_clipFrame, GetWeight(m_active));
    if (m_active->m_phase == 0.0f) {
        m_active = nullptr;
        PostGameMessage(MESSAGE_FACE_ENDED, PlayerTargets(m_playerIndex), 0, nullptr);
        g_faceAnimDirty = 0;
    }
}

/** pcrFaceAnimBlender::UpdateIdle @ 0x820C1CE8 | size: 0x180 */
void pcrFaceAnimBlender::UpdateIdle() {
    const AnimClip* clip = m_base->m_clip;
    AnimClip_Sample(clip, clip->m_duration * m_base->m_phase, m_clipFrame, false, true);
    m_base->Advance();

    if (m_idle && !g_optionNoFaceAnim.IsSet()) {
        m_idle->SampleAndAdvance(m_idleFrame);

        float weight;
        if (m_active) {
            weight = 1.0f - GetWeight(m_active);
        } else if (m_blink) {
            weight = 1.0f - GetWeight(m_blink);
        } else {
            weight = GetWeight(m_idle);
        }
        if (weight > 0.0f) {
            BlendFrame(m_clipFrame, m_idleFrame, weight);
        }
        if (m_idle->m_phase == 0.0f) {
            ChooseIdle();
        }
    }
    AnimFrame_Blend(m_frame, m_clipFrame, nullptr, nullptr, nullptr, 0.0f, AnimDof_CopyCallback, 0);
}

/** pcrFaceAnimBlender::Update @ 0x820C1E68 | size: 0x184 */
void pcrFaceAnimBlender::Update(AnimFrame* bodyFrame) {
    if (!m_isEnabled || g_optionNoFace.IsSet()) {
        return;
    }

    UpdateIdle();
    if (!m_active || g_optionNoFaceAnim.IsSet()) {
        UpdateBlink();
    } else if (MatchTime() >= m_eventTime) {
        if (m_eventTime != 0.0f) {
            AnnounceActive();
        }
        UpdateActive();
    }
    BlendBones(bodyFrame, m_frame, 1.0f, m_faceFilter);
}

/** Tells the other machine to play the active clip, by its name. */
void pcrFaceAnimBlender::AnnounceActive() {
    const int target = m_playerIndex != 0 ? 2 : 1;
    const int words = ((std::strlen(m_active->m_name) + 4) >> 2) & 0xFF;
    PostGameMessage(MESSAGE_FACE_STARTED, target, words, m_active->m_name);
    m_eventTime = 0.0f;
}

/**
 * pcrFaceAnimBlender::ScheduleActive @ 0x820C1FF0 | size: 0x140
 *
 * The clip starts so that its event falls on the contact, or at once if it is
 * too late for that.
 */
void pcrFaceAnimBlender::ScheduleActive() {
    if (!m_isEnabled || !m_active || g_optionNoFace.IsSet()) {
        return;
    }

    const float now = MatchTime();
    const float timeLeft = g_optionNoFaceDelay.IsSet() ? 0.0f : m_contactTime - now;
    const float timeNeeded = m_active->m_clip->m_duration * m_active->m_eventPhase;
    m_eventTime = timeLeft < timeNeeded ? now : timeLeft - timeNeeded + now;
    if (m_eventTime <= 0.0f || g_optionNoFaceDelay.IsSet()) {
        AnnounceActive();
    }
}

/**
 * pcrFaceAnimBlender::ChooseIdle @ 0x820C2130 | size: 0x15C
 *
 * The first clip of the list is not chosen again.
 */
void pcrFaceAnimBlender::ChooseIdle() {
    const FaceClipList* list = m_lists[FieldAt<uint8_t>(g_pShell, 0x240) ? FACE_LIST_IDLE_ALTERNATE : FACE_LIST_IDLE];
    if (m_idle) {
        m_idle->m_phase = 0.0f;
    }
    if (list->m_count > 1 && !g_optionDebugFace.IsSet()) {
        m_idle = list->m_clips[RandomIndex(list->m_count - 1) + 1];
    }
}

/** pcrFaceAnimBlender::ChooseFrom @ 0x820C2290 | size: 0xC4. False if the list is empty. */
bool pcrFaceAnimBlender::ChooseFrom(int32_t listIndex) {
    const FaceClipList* list = m_lists[listIndex];
    if (list->m_count == 0) {
        return false;
    }
    m_clipIndex = RandomIndex(list->m_count);
    m_listIndex = listIndex;
    m_active = list->m_clips[m_clipOffset + m_clipIndex];
    g_faceAnimDirty = 0;
    return true;
}

bool pcrFaceAnimBlender::Choose(FaceClipMap* clips, const char* bodyClipName) {
    if (!m_isEnabled || g_optionNoFace.IsSet()) {
        return false;
    }
    ClipPlayer* const* const entry = static_cast<ClipPlayer* const*>(atHashMap_Find(clips, bodyClipName));
    if (!entry) {
        return false;
    }
    if (m_active) {
        m_active->m_phase = 0.0f;
        g_faceAnimDirty = 0;
    }
    m_active = *entry;
    return true;
}

/** pcrFaceAnimBlender::StartServe @ 0x820C2770 | size: 0xE8 */
void pcrFaceAnimBlender::StartServe(const char* bodyClipName) {
    if (!Choose(&m_serveClips, bodyClipName)) {
        return;
    }
    const int target = m_playerIndex != 0 ? 2 : 1;
    const int words = ((std::strlen(m_active->m_name) + 4) >> 2) & 0xFF;
    PostGameMessage(MESSAGE_FACE_SERVE, target, words, m_active->m_name);
}

/** pcrFaceAnimBlender::StartEmote @ 0x820C2678 | size: 0xF4 (was game_2678) */
void pcrFaceAnimBlender::StartEmote(const char* bodyClipName, float startTime) {
    if (!Choose(&m_emoteClips, bodyClipName)) {
        return;
    }
    const float duration = m_active->m_clip->m_duration;
    m_active->m_phase = duration > 0.0f ? startTime / duration : 0.0f;
    PostGameMessagef(MESSAGE_FACE_EMOTE, m_playerIndex != 0 ? 2 : 1, "is", m_active->m_unk00, m_active->m_name);
}

/** pcrFaceAnimBlender::StartSwing @ 0x820C2358 | size: 0x31C */
void pcrFaceAnimBlender::StartSwing(uint8_t swingFlags, uint32_t hitZone) {
    if (!m_isEnabled || m_active || g_optionNoFace.IsSet()) {
        return;
    }

    const pcrPlayback* playback = PlaybackOf(m_playerIndex);
    m_anticipationTime = playback->m_anticipationTime;
    m_contactTime = playback->m_contactTime;
    m_endTime = playback->m_endTime;
    m_clipOffset = 0;
    m_clipIndex = 0;

    // List and message for each case.
    struct Choice {
        uint8_t  m_list;
        uint16_t m_message;
    };
    static constexpr Choice kOther = { FACE_LIST_OTHER, 0x580B };
    static constexpr Choice kHitZones[] = {
        { FACE_LIST_NORMAL, 0x5803 },        // HIT_ZONE_PUSH
        kOther,                              // HIT_ZONE_FOREHAND
        { FACE_LIST_LUNGE, 0x5806 },
        { FACE_LIST_LUNGE_FAR, 0x5807 },
        { FACE_LIST_SLAM, 0x5808 },
        { FACE_LIST_LOW, 0x5809 },
        { FACE_LIST_OVER_TABLE, 0x5805 },
        { FACE_LIST_SIDE_OF_TABLE, 0x580A },
        { FACE_LIST_JUST_IN_TIME, 0x5804 },
        kOther,                              // HIT_ZONE_BACKHAND
        { FACE_LIST_LUNGE, 0x5806 },
        { FACE_LIST_LUNGE_FAR, 0x5807 },
        { FACE_LIST_SLAM, 0x5808 },
        { FACE_LIST_LOW, 0x5809 },
        { FACE_LIST_OVER_TABLE, 0x5805 },
        { FACE_LIST_SIDE_OF_TABLE, 0x580A },
        { FACE_LIST_JUST_IN_TIME, 0x5804 },
        { FACE_LIST_FLAG1, 0x5801 },         // 17
        { FACE_LIST_FLAG1, 0x5801 },         // 18
    };

    Choice choice = kOther;
    if (swingFlags & kFlag1) {
        choice = { FACE_LIST_FLAG1, 0x5801 };
    } else if (swingFlags & kFlag0) {
        choice = { FACE_LIST_FLAG0, 0x5802 };
    } else if (swingFlags & kAbort) {
        choice = { FACE_LIST_ABORT, 0x580C };
    } else if (swingFlags & kMiss) {
        choice = { FACE_LIST_MISS, 0x580D };
    } else if (hitZone < 19) {
        choice = kHitZones[hitZone];
    }

    if (ChooseFrom(choice.m_list)) {
        PostGameMessage(choice.m_message, 0x80, 0, nullptr);
    }
    ScheduleActive();
}
