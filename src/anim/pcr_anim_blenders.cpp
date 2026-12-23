/**
 * pcr_anim_blenders.cpp - full-body and face animations played on a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The player's emotion after a point (g_pIntensityMgr +0x40) decides which
 * reaction clip is played.
 */

#include "pcr_anim_blenders.hpp"

#include "anim/pcr_anim_events.hpp"
#include "anim/pcr_swing.hpp"
#include "court_region.hpp"
#include "game/creature/creature_internal.hpp"
#include "game/creature/creature_slots.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_mover.hpp"
#include "rage/animation/anim_math.hpp"

#include <cmath>
#include <cstring>

extern "C" char* rage_strDuplicate(const char* text);           // @ 0x820C29E0
extern void atArray_Clear(void* tree);                          // @ 0x821A8070  destructor of XmlTree
extern void PostGameMessage(int messageId, int targets, int count, void* arguments);  // @ 0x8225E6E0 (was pg_E6E0_msg)
extern bool pongPlayer_IsInReturnPosition(void* playerState);   // @ 0x820CDE98 (was pongPlayer_DE98_g)  standing where a point starts
struct vec3;
extern void pongPlayer_TransformAndApplyVector(void* mover, const vec3* movement);  // @ 0x820CB130
extern void* lbl_8203A928[];                                    // @ 0x8203A928  vtable of rage::xmlTree
extern xmlDataNode* xe_7AD0_1();                                // @ 0x82227AD0  creates a plain node

/** Match data; only the emotion of each player is read here. */
struct MatchEmotionView {
    uint8_t m_pad00[0x40];  // +0x00
    float   m_emotion[4];   // +0x40  the real number of entries is not known
};

struct CourtRegionOwner {
    uint8_t            m_pad00[0x14];  // +0x00
    const CourtRegion* m_region;       // +0x14
};

extern void* g_pIntensityMgr;            // @ 0x8271A308
extern uint32_t g_emotePathBytes;        // @ 0x82606344
extern CourtRegionOwner* g_pMotionRangeMgr;  // @ 0x8271A30C

namespace {

constexpr uint32_t kTypeEmoteData = 0x825C9A88;

/** Field type of a clip that is referred to by name. @ 0x825C9FA0 */
void* const kClipFieldType = reinterpret_cast<void*>(static_cast<uintptr_t>(0x825C9FA0));

void AddNodeType(XmlTree& tree, const char* name, xmlDataNode* (*create)()) {
    XmlNodeType* type = xmlTree_AddNodeType(&tree.m_pNodeTypes, 16);
    char* copy = rage_strDuplicate(name);
    rage_free(type->m_pName);
    type->m_pName = copy;
    type->m_unk08 = nullptr;
    type->m_pCreate = create;
}

}  // namespace

// ── pcrEmoteBlender ─────────────────────────────────────────────────────────

/** pcrEmoteBlender(map) @ 0x820DB7E0 | size: 0x80 */
pcrEmoteBlender::pcrEmoteBlender(const rage::ResourceMap& map)
    : m_creature(m_creature), m_player(map), m_playerIndex(m_playerIndex) {
    rage::Relocate(m_creature, map);
}

/** pcrEmoteBlender::~pcrEmoteBlender @ 0x820CB878 | size: 0x54 */
pcrEmoteBlender::~pcrEmoteBlender() = default;

/** pcrEmoteBlender::Attach @ 0x820DB508 | size: 0x10 */
void pcrEmoteBlender::Attach(pongCreature* creature, const void* source) {
    m_creature = creature;
    m_player.m_unk4C = static_cast<const uint32_t*>(source)[1];
}

/** pcrEmoteBlender::SetPlayerIndex @ 0x820CB8D0 | size: 0x8 */
void pcrEmoteBlender::SetPlayerIndex(int32_t playerIndex) {
    m_playerIndex = playerIndex;
}

/** pcrEmoteBlender::Reset @ 0x820DB518 | size: 0x8 */
void pcrEmoteBlender::Reset() {
    crAnimBlenderState_Init(&m_player);
}

/**
 * pcrEmoteBlender::Update @ 0x820DB520 | size: 0xD4
 *
 * Advances the clip, moves the creature along with it and fires the clip's
 * events. Message 0x1010 tells everyone that the clip has ended.
 */
void pcrEmoteBlender::Update() {
    const bool wasStopped = IsStopped();
    m_player.Update();
    const bool isStopped = IsStopped();

    float motion[4];
    ApplyMotion(motion);

    if (!m_player.HasClip()) {
        return;
    }
    m_creature->m_animObserver->OnClipPlayed(m_player.GetClip()->m_name, m_player.m_previousPhase,
                                             m_player.m_phase);
    if (!wasStopped && isStopped) {
        PostGameMessage(0x1010, static_cast<uint8_t>(1u << m_playerIndex) | 0x40, 0, nullptr);
    }
}

/**
 * pcrEmoteBlender::Start @ 0x820DB620 | size: 0xC8
 *
 * Starts a clip, optionally some seconds in; the creature then moves by what
 * the skipped part covers. Whether the player accepted the clip is not checked.
 */
bool pcrEmoteBlender::Start(const AnimClip* clip, float* outMotion, float startTime) {
    AnimPlayer_PlayClip(&m_player, clip, (clip->m_flags & AnimClip::kLoops) ? 1 : 0);

    float phase = (clip->m_duration > 0.0f) ? startTime / clip->m_duration : 0.0f;
    phase = (phase >= 0.0f) ? phase : 0.0f;
    phase = (phase >= 1.0f) ? 1.0f : phase;
    m_player.m_phase = phase;
    m_player.m_previousPhase = 0.0f;

    if (startTime > 0.0f) {
        ApplyMotion(outMotion);
    }
    return true;
}

/** pcrEmoteBlender::IsStopped @ 0x820CB8D8 | size: 0x2C */
bool pcrEmoteBlender::IsStopped() const {
    return !m_player.IsPlaying();
}

/** pcrEmoteBlender::HasClip @ 0x820DB5F8 | size: 0x28 */
bool pcrEmoteBlender::HasClip() const {
    return m_player.HasClip();
}

/** pcrEmoteBlender::SamplePose @ 0x820CB908 | size: 0x8 */
bool pcrEmoteBlender::SamplePose(const AnimFrame* frame) {
    return m_player.Sample(frame);
}

/** pcrEmoteBlender::GetTime @ 0x820DB6E8 | size: 0x40 */
bool pcrEmoteBlender::GetTime(float* outTime, float* outDuration) const {
    if (!m_player.HasClip()) {
        return false;
    }
    const float duration = m_player.GetClip()->m_duration;
    *outTime = m_player.m_phase * duration;
    *outDuration = duration;
    return true;
}

/**
 * pcrEmoteBlender::ApplyMotion @ 0x820DB728 | size: 0xB8
 *
 * Moves the creature by the clip's root motion since the previous phase.
 * outMotion is only written when a clip is set.
 */
void pcrEmoteBlender::ApplyMotion(float* outMotion) {
    if (!m_player.HasClip()) {
        return;
    }
    QuatPose motion = {{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 0.0f}};
    const AnimClip* clip = m_player.GetClip();
    const float time = m_player.m_phase * clip->m_duration;
    const float step = fmaf(-m_player.m_previousPhase, clip->m_duration, time);
    AnimClip_GetMoverMotion(clip, time, step, &motion);

    std::memcpy(outMotion, motion.m_translation, sizeof(motion.m_translation));
    pongPlayer_TransformAndApplyVector(m_creature->m_mover,
                                       reinterpret_cast<const vec3*>(motion.m_translation));
}

// ── pcrEmoteData ────────────────────────────────────────────────────────────

/** pcrEmoteData_Create @ 0x820EB958 | size: 0x8C */
xmlDataNode* pcrEmoteData_Create() {
    return new pcrEmoteData;
}

/** pcrEmoteData(map), only in 0x820DE1E0. */
pcrEmoteData::pcrEmoteData(const rage::ResourceMap& map) : m_clip(m_clip), m_emotion(m_emotion) {
    rage::Relocate(m_clip, map);
}

/** pcrEmoteData::~pcrEmoteData @ 0x820EB8E8 | size: 0x5C */
pcrEmoteData::~pcrEmoteData() = default;

/** pcrEmoteData::IsType @ 0x820EB9E8 | size: 0x48 */
bool pcrEmoteData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeEmoteData);
}

/** pcrEmoteData::RegisterFields @ 0x820EBA30 | size: 0x64 */
void pcrEmoteData::RegisterFields() {
    RegisterSerializedField(this, "AnimName", &m_clip, kClipFieldType, 0);
    RegisterSerializedField(this, "Emotion", &m_emotion, &g_floatFieldType, 0);
}

/** pcrEmoteData::GetTypeName @ 0x820EB948 | size: 0xC */
const char* pcrEmoteData::GetTypeName() const {
    return "pcrEmoteData";
}

/**
 * EmotePath::IsInside @ 0x820EBA98 | size: 0xB4
 *
 * For a creature on the -Z side its position is turned to the other side, as
 * the region is only defined for +Z.
 */
bool EmotePath::IsInside(const float* creatureMatrix, const CourtRegion* region) const {
    float startX = creatureMatrix[12];
    float startZ = creatureMatrix[14];
    if (startZ < 0.0f) {
        startX = -startX;
        startZ = -startZ;
    }
    for (int i = 0; i < m_pointCount; ++i) {
        if (!region->IsPointAllowed(startX + m_x[i], startZ + m_z[i])) {
            return false;
        }
    }
    return true;
}

/**
 * EmotePath(map) @ 0x820EBB50 | size: 0x88
 *
 * The total size of the paths is counted; nothing here reads it.
 */
EmotePath::EmotePath(const rage::ResourceMap& map) {
    rage::Relocate(m_x, map);
    rage::Relocate(m_z, map);
    g_emotePathBytes += m_pointCount * 2 * sizeof(float) + 4;
}

// ── pcrPostPointBlender ─────────────────────────────────────────────────────

/** pcrPostPointBlender(map) @ 0x820DE1E0 | size: 0x320 */
pcrPostPointBlender::pcrPostPointBlender(const rage::ResourceMap& map)
    : pcrEmoteBlender(map),
      m_emotes(map),
      m_paths(map),
      m_playCounts(map),
      m_startFailed(m_startFailed),
      m_activeEmote(m_activeEmote),
      m_unk1B0(m_unk1B0),
      m_tree{lbl_8203A928, nullptr, nullptr, 0, 0},
      m_root(m_root) {
    rage::Relocate(m_unk1B0, map);
    for (int32_t i = 0; i < m_emotes.m_count; ++i) {
        rage::RelocateObject(m_emotes.m_data[i], map);
        rage::RelocateObject(m_paths.m_data[i], map);
    }
    xmlRoot::Restore(map, m_root);
    m_tree.m_pRoot = m_root;
    for (int32_t i = 0; i < m_emotes.m_count; ++i) {
        m_root->AppendChild(m_emotes.m_data[i]);
    }
}

/** pcrPostPointBlender::~pcrPostPointBlender @ 0x820DDCB8 | size: 0xBC */
pcrPostPointBlender::~pcrPostPointBlender() {
    atArray_Clear(&m_tree);
    rage_free(m_unk1B0);
    if (m_playCounts.m_capacity != 0) {
        rage_free(m_playCounts.m_data);
    }
    if (m_paths.m_capacity != 0) {
        rage_free(m_paths.m_data);
    }
    if (m_emotes.m_capacity != 0) {
        rage_free(m_emotes.m_data);
    }
}

/**
 * pcrPostPointBlender::Attach @ 0x820DDD78 | size: 0xAC
 *
 * Also prepares the XML reader for a list of pcrEmoteData.
 */
void pcrPostPointBlender::Attach(pongCreature* creature, const void* source) {
    pcrEmoteBlender::Attach(creature, source);
    AddNodeType(m_tree, "root", xe_7AD0_1);
    AddNodeType(m_tree, "pcrEmoteData", pcrEmoteData_Create);
}

/** pcrPostPointBlender::Reset @ 0x820DDE28 | size: 0x1C */
void pcrPostPointBlender::Reset() {
    m_startFailed = false;
    m_activeEmote = -1;
    crAnimBlenderState_Init(&m_player);
}

/** pcrPostPointBlender::Update @ 0x820DDE48 | size: 0x14 */
void pcrPostPointBlender::Update() {
    if (!m_startFailed) {
        pcrEmoteBlender::Update();
    }
}

/**
 * pcrPostPointBlender::Start @ 0x820DDE60 | size: 0x150
 *
 * Picks the clip itself; the arguments are not used. Nothing starts while the
 * creature still moves towards +X or +Z, as seen from its side of the table,
 * or when it is not in its return position.
 */
bool pcrPostPointBlender::Start(const AnimClip* /*clip*/, float* /*outMotion*/, float /*startTime*/) {
    constexpr float kMovingThreshold = 0.1f;  // @ 0x8202CFE8

    const pongMover* mover = m_creature->m_mover;
    const CreatureSlots* slots = static_cast<const CreatureSlots*>(g_pGameData);
    const float side = slots->m_courtSide[mover->m_creature->m_playerIndex] ? 1.0f : -1.0f;
    const bool isMoving = side * mover->m_inputX > kMovingThreshold || side * mover->m_inputZ > kMovingThreshold;

    bool started = false;
    if (!isMoving && pongPlayer_IsInReturnPosition(m_creature->m_animBlock)) {
        m_activeEmote = SelectEmote();
        if (m_activeEmote >= 0) {
            const AnimClip* clip = m_emotes.m_data[m_activeEmote]->m_clip;
            started = AnimPlayer_PlayClip(&m_player, clip, 0);
            if (started) {
                nop_8240E6D0("Player %d: starting post-point anim '%s'", m_playerIndex, clip->m_name);
                PostGameMessage(0x100F, static_cast<uint8_t>(1u << m_playerIndex), 0, nullptr);
                if (m_activeEmote >= 0) {
                    ++m_playCounts.m_data[m_activeEmote];
                }
            } else {
                m_activeEmote = -1;
            }
        }
    }
    m_startFailed = !started;
    return started;
}

/** pcrPostPointBlender::IsStopped @ 0x820DDFF8 | size: 0x48 */
bool pcrPostPointBlender::IsStopped() const {
    return !m_startFailed && !m_player.IsPlaying();
}

/** pcrPostPointBlender::HasClip @ 0x820DDFB0 | size: 0x48 */
bool pcrPostPointBlender::HasClip() const {
    return !m_startFailed && m_player.HasClip();
}

/**
 * pcrPostPointBlender::SelectEmote @ 0x820DE040 | size: 0x19C
 *
 * A clip suits an emotion of the same sign; a neutral player takes clips
 * between -0.1 and 0.1. Among equally often played clips the one closest to
 * the player's emotion wins.
 */
int32_t pcrPostPointBlender::SelectEmote() const {
    const float emotion = static_cast<const MatchEmotionView*>(g_pIntensityMgr)->m_emotion[m_playerIndex];
    const float* creatureMatrix =
        static_cast<const CreatureSlots*>(g_pGameData)->m_creatureMatrix[m_playerIndex];

    int32_t best = -1;
    float bestEmotion = 0.0f;
    for (int i = 0; i < m_emotes.m_count; ++i) {
        if (!m_paths.m_data[i]->IsInside(creatureMatrix, g_pMotionRangeMgr->m_region)) {
            continue;
        }

        const float clipEmotion = m_emotes.m_data[i]->m_emotion;
        bool isSuitable;
        if (emotion > 0.0f) {
            isSuitable = clipEmotion > 0.0f;
        } else if (emotion < 0.0f) {
            isSuitable = clipEmotion < 0.0f;
        } else {
            isSuitable = clipEmotion >= -0.1f && clipEmotion <= 0.1f;
        }
        if (!isSuitable) {
            continue;
        }

        const bool isBetter =
            best < 0 || m_playCounts.m_data[i] < m_playCounts.m_data[best] ||
            (m_playCounts.m_data[i] == m_playCounts.m_data[best] &&
             fabsf(clipEmotion - emotion) < fabsf(bestEmotion - emotion));
        if (isBetter) {
            best = i;
            bestEmotion = clipEmotion;
        }
    }
    return best;
}

// ── pcrJunkSwingBlender ─────────────────────────────────────────────────────

/** pcrJunkSwingBlender(map) @ 0x820DCA40 | size: 0x220 */
pcrJunkSwingBlender::pcrJunkSwingBlender(const rage::ResourceMap& map)
    : m_player(map), m_frame(map), m_tree{lbl_8203A928, nullptr, nullptr, 0, 0} {
    rage::Relocate(m_unk1A0, map);
    rage::Relocate(m_creature, map);
    xmlRoot::Restore(map, m_root);
    rage::Relocate(m_swings, map);
    for (int32_t i = 0; i < m_swingCount; ++i) {
        rage::RelocateObject(m_swings[i], map);
    }
    m_tree.m_pRoot = m_root;
    for (int32_t i = 0; i < m_swingCount; ++i) {
        m_root->AppendChild(m_swings[i]);
    }
}
