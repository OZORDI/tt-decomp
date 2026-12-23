/**
 * pcr_swing_data.cpp - swing data read from XML, and the plans for a missed ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "anim/pcr_swing.hpp"

#include "anim_library.hpp"
#include "game/data/gd_hit_tuning.hpp"
#include "game/data/xml_enum_types.hpp"
#include "game/match/match_timing.hpp"
#include "game/network/net_io_bit_buffer.hpp"
#include "game/player/pong_player_internal.hpp"
#include "rage/animation/anim_math.hpp"

#include <cmath>
#include <cstring>

using namespace pongGuest;

extern gdMotionRangeMgr* g_pMotionRangeMgr;  // @ 0x8271A30C
extern void*  g_pGameLogic;                  // @ 0x8260639C  network coordinator

extern "C" void* atFreeList_Alloc(void* array, int growBy);  // @ 0x822665C0  new entry of an AnimArray
extern "C" void rage_free(void* pointer);                    // @ 0x820C00C0
extern "C" void nop_8240E6D0(const char* format, ...);       // @ 0x8240E6D0  debug output, empty in this build
namespace rage {
struct cmVec4;
float cmAngleBetween(const cmVec4& a, const cmVec4& b);        // @ 0x8223ABE0  unsigned
}

float g_missSideLimit = 4.0f;                // @ 0x825C90BC

namespace {

enum : uint32_t {
    TYPE_MISS_RANGE_SPHERE  = 0x825C9A74,
    TYPE_MISS_RANGE_HEADING = 0x825C9A78,
    TYPE_JUNK_SWING_DATA    = 0x825C9A8C,
    TYPE_SWING_ABORT_DATA   = 0x825C9A90,
    TYPE_SWING_DATA         = 0x825C9AAC,
    TYPE_SWING_SET          = 0x825C9AC0,
    TYPE_SWING_SPACE        = 0x825C9AC4,
    TYPE_SWING_ABORT_SET    = 0x825C9AC8,
    TYPE_SWING_MISS_DATA    = 0x825C9ADC,
    TYPE_SWING_MISS_SET     = 0x825C9AE0,
    TYPE_SWING_BLEND        = 0x825C9C74,
};

constexpr float kFrameTime = 1.0f / 30.0f;   // @ 0x82079BB8
constexpr float kFrameRate = 30.0f;          // @ 0x82079BBC

int32_t FrameCount(const AnimClip* clip) {
    return static_cast<int32_t>(__builtin_fmaf(clip->m_duration, kFrameRate, 1.0f));
}

float MatchTime() {
    return GetMatchTiming()->m_time;
}

/** A plan for one whole clip. */
void UseSingleClip(SwingPlan* plan, AnimClip* clip) {
    plan->m_clips.m_clips[0]   = clip;
    plan->m_clips.m_clips[1]   = nullptr;
    plan->m_clips.m_clips[2]   = nullptr;
    plan->m_clips.m_weights[0] = 1.0f;
    plan->m_clips.m_weights[1] = 0.0f;
    plan->m_clips.m_weights[2] = 0.0f;
}

/** Appends the children of a type to an array. */
template <typename Entry>
void CollectChildren(const xmlDataNode* node, uint32_t typeId, AnimArray<Entry*>* entries) {
    for (xmlNode* child = node->m_pFirstChild; child; child = child->m_pNextSibling) {
        if (child->IsType(typeId))
            *static_cast<Entry**>(atFreeList_Alloc(entries, 16)) = static_cast<Entry*>(child);
    }
}

}  // namespace

// ── pcrSwingBlend ───────────────────────────────────────────────────────────

/** pcrSwingBlend::IsType @ 0x820DC280 | size: 0x48 */
bool pcrSwingBlend::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_SWING_BLEND);
}

/** pcrSwingBlend::RegisterFields @ 0x820DC2C8 | size: 0x160 */
void pcrSwingBlend::RegisterFields() {
    RegisterSerializedField(this, "Anim0", &m_clips[0], &g_clipFieldType, 0);
    RegisterSerializedField(this, "Anim1", &m_clips[1], &g_clipFieldType, 0);
    RegisterSerializedField(this, "Anim2", &m_clips[2], &g_clipFieldType, 0);
    RegisterSerializedField(this, "W0", &m_weights[0], &g_floatFieldType, 0);
    RegisterSerializedField(this, "W1", &m_weights[1], &g_floatFieldType, 0);
    RegisterSerializedField(this, "W2", &m_weights[2], &g_floatFieldType, 0);
    RegisterSerializedField(this, "ContactPoint", &m_contactPoint, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "ContactNormal", &m_contactNormal, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "PostHitPaddleVel", &m_postHitPaddleVelocity, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "TotalMoverTrans", &m_totalMoverTranslation, &g_vectorFieldType, 0);
}

/** pcrSwingBlend::GetTypeName @ 0x820DC270 | size: 0xC */
const char* pcrSwingBlend::GetTypeName() const {
    return "pcrSwingBlend";
}

/** pcrSwingBlend::operator= : written out at each place in the original (0x820D7358, 0x820E9890, 0x820E9AB8). */
pcrSwingBlend& pcrSwingBlend::operator=(const pcrSwingBlend& other) {
    for (int i = 0; i < 3; ++i) {
        m_clips[i] = other.m_clips[i];
        m_weights[i] = other.m_weights[i];
    }
    m_contactPoint = other.m_contactPoint;
    m_contactNormal = other.m_contactNormal;
    m_postHitPaddleVelocity = other.m_postHitPaddleVelocity;
    m_totalMoverTranslation = other.m_totalMoverTranslation;
    return *this;
}

static void WarnNoMover(const AnimClip* clip) {
    nop_8240E6D0("anim %s has no mover channels!", clip->m_name);
}

/** pcrSwingBlend::Clear @ 0x820DB9F0 | size: 0x70 */
void pcrSwingBlend::Clear() {
    for (int i = 0; i < 3; i++) {
        m_clips[i] = nullptr;
        m_weights[i] = 0.0f;
    }
    m_contactPoint = {};
    m_contactNormal = {};
    m_postHitPaddleVelocity = {};
    m_totalMoverTranslation = {};
}

/** pcrSwingBlend::CountClips @ 0x820DBA60 | size: 0x3C */
int pcrSwingBlend::CountClips() const {
    int count = 0;
    for (const AnimClip* clip : m_clips) {
        if (clip) {
            count++;
        }
    }
    return count;
}

/** pcrSwingBlend::GetRelativeWeight @ 0x820DBB48 | size: 0xAC */
float pcrSwingBlend::GetRelativeWeight(int index) const {
    float sum = 0.0f;
    for (int i = 0; i <= index; i++) {
        sum += m_weights[i];
    }
    return sum == 0.0f ? 0.0f : m_weights[index] / sum;
}

/** pcrSwingBlend::GetHeaviestClip @ 0x820DBAA0 | size: 0xA4 */
AnimClip* pcrSwingBlend::GetHeaviestClip() const {
    int best = -1;
    for (int i = 0; i < 3; i++) {
        if (m_clips[i] && (best < 0 || m_weights[i] > m_weights[best])) {
            best = i;
        }
    }
    return best >= 0 ? m_clips[best] : nullptr;
}

/** pcrSwingBlend::GetMotion @ 0x820DBBF8 | size: 0x1F8 */
vec3* pcrSwingBlend::GetMotion(vec3* outMotion, float fromPhase, float toPhase) const {
    outMotion->x = 0.0f;
    outMotion->y = 0.0f;
    outMotion->z = 0.0f;

    if (fromPhase > toPhase) {
        alignas(16) vec3 forward;
        const vec3& motion = *GetMotion(&forward, toPhase, fromPhase);
        *outMotion = { 0.0f - motion.x, 0.0f - motion.y, 0.0f - motion.z, 0.0f - motion._pad };
        return outMotion;
    }

    const float step = toPhase - fromPhase;
    const int count = CountClips();
    int index = 0;
    while (index < count && !(GetRelativeWeight(index) > 0.0f)) {
        index++;
    }
    const AnimClip* clip = m_clips[index];
    alignas(16) QuatPose motion = {};
    if (!AnimClip_GetMoverMotion(clip, clip->m_duration * toPhase, step * clip->m_duration, &motion)) {
        WarnNoMover(clip);
        return outMotion;
    }
    std::memcpy(outMotion, motion.m_translation, sizeof(*outMotion));

    for (index++; index < CountClips(); index++) {
        const float weight = GetRelativeWeight(index);
        if (!(weight > 0.0f)) {
            continue;
        }
        clip = m_clips[index];
        if (!AnimClip_GetMoverMotion(clip, clip->m_duration * toPhase, clip->m_duration * step, &motion)) {
            WarnNoMover(clip);
            return outMotion;
        }
        float* out = &outMotion->x;
        for (int i = 0; i < 4; i++) {
            out[i] = (motion.m_translation[i] - out[i]) * weight + out[i];
        }
    }
    return outMotion;
}

/** pcrSwingBlend::Sample @ 0x820DBDF0 | size: 0x27C */
bool pcrSwingBlend::Sample(float fromPhase, float toPhase, AnimFrame* frame, AnimFrame* scratch) const {
    int index = 0;
    while (index < CountClips() && !(GetRelativeWeight(index) > 0.0f)) {
        index++;
    }
    const AnimClip* clip = m_clips[index];

    // The clips are sampled forwards; the movement is turned round at the end.
    const float difference = fromPhase - toPhase;
    const float later = difference >= 0.0f ? fromPhase : toPhase;
    const float earlier = difference >= 0.0f ? toPhase : fromPhase;
    const float time = clip->m_duration * later;
    const float step = time - clip->m_duration * earlier;

    if (!(clip->m_flags & AnimClip::kHasMover)) {
        WarnNoMover(clip);
        return false;
    }
    AnimClip_SampleWithMotion(clip, time, step, frame);

    // All further clips use the time of the first one, whatever their length.
    for (index++; index < CountClips(); index++) {
        const float weight = GetRelativeWeight(index);
        if (!(weight > 0.0f)) {
            continue;
        }
        clip = m_clips[index];
        if (!(clip->m_flags & AnimClip::kHasMover)) {
            WarnNoMover(clip);
            return false;
        }
        AnimClip_SampleWithMotion(clip, time, step, scratch);
        AnimFrame_SetToBlend(frame, weight, frame, scratch);
    }

    if (toPhase < fromPhase) {
        alignas(16) QuatPose pose = { { 0.0f, 0.0f, 0.0f, 1.0f }, {} };
        if (!AnimFrame_GetPose(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &pose)) {
            return false;
        }
        for (float& value : pose.m_translation) {
            value = 0.0f - value;
        }
        return AnimFrame_SetPose(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &pose);
    }
    return true;
}

/** pcrSwingBlend::WriteTo @ 0x820DC198 | size: 0xD4 */
void pcrSwingBlend::WriteTo(rage::netBitBuffer* buffer) const {
    buffer->AppendBytes(m_weights, sizeof(m_weights));
    for (const vec3* vector :
         {&m_contactPoint, &m_contactNormal, &m_postHitPaddleVelocity, &m_totalMoverTranslation}) {
        buffer->AppendFloat(vector->x);
        buffer->AppendFloat(vector->y);
        buffer->AppendFloat(vector->z);
    }
}

// ── pcrSwingData, pcrJunkSwingData ──────────────────────────────────────────

/** pcrSwingData::~pcrSwingData @ 0x820EB718 | size: 0x5C */
pcrSwingData::~pcrSwingData() = default;

/** pcrSwingData::IsType @ 0x820EB448 | size: 0x48 */
bool pcrSwingData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_SWING_DATA);
}

/** pcrSwingData::RegisterFields @ 0x820EB490 | size: 0x1C */
void pcrSwingData::RegisterFields() {
    RegisterSerializedField(this, "AnimName", &m_clip, &g_clipFieldType, 0);
}

/** pcrSwingData::GetTypeName @ 0x820EB438 | size: 0xC */
const char* pcrSwingData::GetTypeName() const {
    return "pcrSwingData";
}

/** pcrJunkSwingData(map) @ 0x820EB888 | size: 0x60 (was pcrSwingData_ctor_B888) */
pcrJunkSwingData::pcrJunkSwingData(const rage::ResourceMap& map) : pcrSwingData(map) {}

/** pcrJunkSwingData::IsType @ 0x820EB788 | size: 0x58 */
bool pcrJunkSwingData::IsType(uint32_t typeId) const {
    return typeId == TYPE_JUNK_SWING_DATA || IsTypeOrBase(typeId, TYPE_SWING_DATA);
}

/** pcrJunkSwingData::RegisterFields @ 0x820EB7E0 | size: 0xA8 */
void pcrJunkSwingData::RegisterFields() {
    RegisterSerializedField(this, "AnticipationFrame", &m_anticipationFrame, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "ContactFrame", &m_contactFrame, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "BlendOutFrame", &m_blendOutFrame, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "AnimName", &m_clip, &g_clipFieldType, 0);
}

/** pcrJunkSwingData::GetTypeName @ 0x820EB778 | size: 0xC */
const char* pcrJunkSwingData::GetTypeName() const {
    return "pcrJunkSwingData";
}

// ── pcrSwingSpace ───────────────────────────────────────────────────────────

/** pcrSwingSpace::~pcrSwingSpace @ 0x820E9808 | size: 0x88 (body only: 0x820DE690) */
pcrSwingSpace::~pcrSwingSpace() {
    if (m_blends.m_capacity != 0)
        rage_free(m_blends.m_data);
    if (m_clips.m_capacity != 0)
        rage_free(m_clips.m_data);
}

/**
 * pcrSwingSpace::PostLoadChildren @ 0x820E9D78 | size: 0x220
 *
 * Collects the blends, counts those of fewer than three clips and computes the
 * box around all contact points.
 */
void pcrSwingSpace::PostLoadChildren() {
    m_mixedCount = 0;
    int count = 0;
    for (xmlNode* child = m_pFirstChild; child; child = child->m_pNextSibling) {
        if (!child->IsType(TYPE_SWING_BLEND))
            continue;
        const pcrSwingBlend* const blend = static_cast<pcrSwingBlend*>(child);
        int clipCount = 0;
        for (const AnimClip* clip : blend->m_clips)
            clipCount += clip != nullptr;
        if (clipCount < 3)
            ++m_mixedCount;
        ++count;
    }
    m_blends.SetCount(count);

    int index = 0;
    for (xmlNode* child = m_pFirstChild; child; child = child->m_pNextSibling) {
        if (!child->IsType(TYPE_SWING_BLEND))
            continue;
        pcrSwingBlend* const blend = static_cast<pcrSwingBlend*>(child);
        m_blends.m_data[index++] = blend;

        const vec3 point = blend->m_contactPoint;
        if (index == 1) {
            m_lower = point;
            m_upper = point;
            continue;
        }
        if (point.x < m_lower.x) m_lower.x = point.x;
        if (point.x > m_upper.x) m_upper.x = point.x;
        if (point.y < m_lower.y) m_lower.y = point.y;
        if (point.y > m_upper.y) m_upper.y = point.y;
        if (point.z < m_lower.z) m_lower.z = point.z;
        if (point.z > m_upper.z) m_upper.z = point.z;
    }
}

/** pcrSwingSpace::IsType @ 0x820E9CA0 | size: 0x48 */
bool pcrSwingSpace::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_SWING_SPACE);
}

/** pcrSwingSpace::RegisterFields @ 0x820E9CE8 | size: 0x90 */
void pcrSwingSpace::RegisterFields() {
    RegisterSerializedField(this, "AnimList", &m_clips, &g_clipArrayFieldType, 0);
    RegisterSerializedField(this, "MaxDistBehind", &m_maxDistanceBehind, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxDistInFront", &m_maxDistanceInFront, &g_floatFieldType, 0);
}

/** pcrSwingSpace::GetTypeName @ 0x820E9C90 | size: 0xC */
const char* pcrSwingSpace::GetTypeName() const {
    return "pcrSwingSpace";
}

// ── pcrSwingSet ─────────────────────────────────────────────────────────────

/** pcrSwingSet::~pcrSwingSet @ 0x820EA1B8 | size: 0x80 */
pcrSwingSet::~pcrSwingSet() {
    if (m_swings.m_capacity != 0)
        rage_free(m_swings.m_data);
    rage_free(m_name);
}

/**
 * pcrSwingSet::PostLoadChildren @ 0x820EA4D0 | size: 0x2E0
 *
 * Collects the clips and brings the values of the file into their ranges: the
 * tolerance to 0..0.99, the frame deltas to the end of the first clip, and the
 * two times to at least that of the contact frame.
 */
void pcrSwingSet::PostLoadChildren() {
    int count = 0;
    for (xmlNode* child = m_pFirstChild; child; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_SWING_DATA))
            ++count;
    }
    m_swings.SetCount(count);

    int index = 0;
    for (xmlNode* child = m_pFirstChild; child; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_SWING_DATA))
            m_swings.m_data[index++] = static_cast<pcrSwingData*>(child);
    }

    if (m_hitZone == HIT_ZONE_NONE)
        SetHitZoneFromName();
    m_bShortAndLow  = std::strncmp("ShortAndLow", m_name, 11) == 0;
    m_bForwardLunge = std::strncmp("ForwardLunge", m_name, 12) == 0;

    const float tolerance = m_contactFrameTolPct >= 0.0f ? m_contactFrameTolPct : 0.0f;
    m_contactFrameTolPct  = tolerance - 0.99f >= 0.0f ? 0.99f : tolerance;

    // At most back to the contact frame, counted from the last frame.
    int lowest = m_contactFrame - FrameCount(m_swings.m_data[0]->m_clip) + 1;
    if (lowest >= 0)
        lowest = 0;
    if (m_blendOutFrameDelta >= lowest)
        lowest = m_blendOutFrameDelta > m_blendEndFrameDelta ? m_blendEndFrameDelta : m_blendOutFrameDelta;
    m_blendOutFrameDelta = lowest;
    if (m_blendEndFrameDelta >= lowest)
        lowest = m_blendEndFrameDelta > 0 ? 0 : m_blendEndFrameDelta;
    m_blendEndFrameDelta = lowest;

    if (m_farMaxStartToContactTime <= 0.0f)
        m_farMaxStartToContactTime = m_maxStartToContactTime;

    const float contactTime = static_cast<float>(m_contactFrame + 1) * kFrameTime;
    if (m_maxStartToContactTime < contactTime) {
        nop_8240E6D0("pcrSwingSet '%s' MaxStartToContactTime is too low (%f).  Setting to %f",
                     m_name, m_maxStartToContactTime, contactTime);
        m_maxStartToContactTime = contactTime;
    }
    if (m_farMaxStartToContactTime < contactTime) {
        nop_8240E6D0("pcrSwingSet '%s' FarMaxStartToContactTime is too low (%f).  Setting to %f",
                     m_name, m_farMaxStartToContactTime, contactTime);
        m_farMaxStartToContactTime = contactTime;
    }
}

/** pcrSwingSet::SetHitZoneFromName @ 0x820EA7B0 | size: 0x6B0. Used when the file gives no zone. */
void pcrSwingSet::SetHitZoneFromName() {
    static constexpr struct { const char* name; HitZone zone; } kZones[] = {
        { "Forehand",         HIT_ZONE_FOREHAND },
        { "AutoMoveForehand", HIT_ZONE_FOREHAND },
        { "Backhand",         HIT_ZONE_BACKHAND },
        { "AutoMoveBackhand", HIT_ZONE_BACKHAND },
        { "ForehandPush",     HIT_ZONE_PUSH },
        { "BackhandPush",     HIT_ZONE_PUSH },
        { "AutoMovePushFH",   HIT_ZONE_PUSH },
        { "AutoMovePushBH",   HIT_ZONE_PUSH },
        { "ForehandSlam",     HIT_ZONE_FOREHAND_SLAM },
        { "BackhandSlam",     HIT_ZONE_BACKHAND_SLAM },
        { "ForehandLow",      HIT_ZONE_FOREHAND_LOW },
        { "BackhandLow",      HIT_ZONE_BACKHAND_LOW },
        { "ForehandLunge",    HIT_ZONE_FOREHAND_LUNGE },
        { "BackhandLunge",    HIT_ZONE_BACKHAND_LUNGE },
        { "ForehandLungeFar", HIT_ZONE_FOREHAND_LUNGE_FAR },
        { "BackhandLungeFar", HIT_ZONE_BACKHAND_LUNGE_FAR },
        { "SoftShotMidPush",  HIT_ZONE_PUSH },
        { "SoftShotNearPush", HIT_ZONE_PUSH },
        { "OverTheTableFH",   HIT_ZONE_OVER_TABLE_FOREHAND },
        { "OverTheTableBH",   HIT_ZONE_OVER_TABLE_BACKHAND },
        { "SideOfTableFH",    HIT_ZONE_SIDE_OF_TABLE_FOREHAND },
        { "SideOfTableBH",    HIT_ZONE_SIDE_OF_TABLE_BACKHAND },
        { "JustInTimeFH",     HIT_ZONE_JUST_IN_TIME_FOREHAND },
        { "JustInTimeBH",     HIT_ZONE_JUST_IN_TIME_BACKHAND },
        { "JustInTimePsh",    HIT_ZONE_JUST_IN_TIME_BACKHAND },
    };
    for (const auto& entry : kZones) {
        if (std::strcmp(m_name, entry.name) == 0) {
            m_hitZone = entry.zone;
            return;
        }
    }
    nop_8240E6D0("Can't figure out hit zone for string '%s'", m_name);
}

/** pcrSwingSet::IsType @ 0x820EA248 | size: 0x48 */
bool pcrSwingSet::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_SWING_SET);
}

/** pcrSwingSet::RegisterFields @ 0x820EA290 | size: 0x240 */
void pcrSwingSet::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_name, &g_stringFieldType, 0);
    RegisterSerializedField(this, "ActivationCategory", &m_activationCategory, &g_categoryFieldType, 0);
    RegisterSerializedField(this, "HitZone", &m_hitZone, &g_hitZoneFieldType, 0);
    RegisterSerializedField(this, "AnticipationFrame", &m_anticipationFrame, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "ContactFrame", &m_contactFrame, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "ContactFrameTolPct", &m_contactFrameTolPct, &g_floatFieldType, 0);
    RegisterSerializedField(this, "BlendOutFrameDelta", &m_blendOutFrameDelta, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "BlendEndFrameDelta", &m_blendEndFrameDelta, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "MaxStartToContactTime", &m_maxStartToContactTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FarMaxStartToContactTime", &m_farMaxStartToContactTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "DevColor", &m_devColor, &g_vector4FieldType, 0);
    RegisterSerializedField(this, "ReverseNormal", &m_bReverseNormal, &g_boolFieldType, 0);
    RegisterSerializedField(this, "OrderTriStrip", &m_bOrderTriStrip, &g_boolFieldType, 0);
    RegisterSerializedField(this, "AllowFallbackFromITZ", &m_bAllowFallbackFromITZ, &g_boolFieldType, 0);
    RegisterSerializedField(this, "AllowFallbackFromSoft", &m_bAllowFallbackFromSoft, &g_boolFieldType, 0);
    RegisterSerializedField(this, "IsSpecialty", &m_specialty, &g_specialtyFieldType, 0);
    RegisterSerializedField(this, "DisableIfSpecialtyCheckFails", &m_bDisableIfSpecialtyFails, &g_boolFieldType, 0);
    RegisterSerializedField(this, "EntryPose", &m_entryPose, &g_entryPoseFieldType, 0);
}

/** pcrSwingSet::GetTypeName @ 0x820EA238 | size: 0xC */
const char* pcrSwingSet::GetTypeName() const {
    return "pcrSwingSet";
}

// ── pcrSwingMissRange and subclasses ────────────────────────────────────────

/** pcrSwingMissRange::~pcrSwingMissRange @ 0x820EC2F8 | size: 0x5C */
pcrSwingMissRange::~pcrSwingMissRange() = default;

/** pcrSwingMissRangeHeading::IsType @ 0x820EC4E0 | size: 0x48 */
bool pcrSwingMissRangeHeading::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_MISS_RANGE_HEADING);
}

/** pcrSwingMissRangeHeading::RegisterFields @ 0x820EC528 | size: 0xA8 */
void pcrSwingMissRangeHeading::RegisterFields() {
    RegisterSerializedField(this, "MinDist", &m_minDistance, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxDist", &m_maxDistance, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MinAngle", &m_minAngle, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxAngle", &m_maxAngle, &g_floatFieldType, 0);
}

/** pcrSwingMissRangeHeading::GetTypeName @ 0x820E7CA8 | size: 0xC */
const char* pcrSwingMissRangeHeading::GetTypeName() const {
    return "pcrSwingMissRangeHeading";
}

/** pcrSwingMissRangeHeading::Prepare @ 0x820EC358 | size: 0x58 */
void pcrSwingMissRangeHeading::Prepare(const vec3* creatureMatrix) {
    for (int row = 0; row < 4; ++row)
        m_creatureMatrix[row] = creatureMatrix[row];
    m_minDistanceSquared = m_minDistance * m_minDistance;
    m_maxDistanceSquared = m_maxDistance * m_maxDistance;
}

/**
 * pcrSwingMissRangeHeading::Contains @ 0x820EC3B0 | size: 0x130
 *
 * The angle is measured on the ground from the direction -Z of the creature;
 * it is negative where the cross product points down. The score is not set.
 */
bool pcrSwingMissRangeHeading::Contains(const pongLerpEntry* ball, float* /*outScore*/) const {
    const vec3& origin = m_creatureMatrix[3];
    alignas(16) const vec3 toBall = { ball->m_position.x - origin.x, 0.0f,
                                      ball->m_position.z - origin.z, 0.0f };
    const float distanceSquared = toBall.x * toBall.x + toBall.y * toBall.y + toBall.z * toBall.z;
    if (distanceSquared < m_minDistanceSquared || distanceSquared > m_maxDistanceSquared)
        return false;

    const vec3& back = m_creatureMatrix[2];
    alignas(16) const vec3 forward = { 0.0f - back.x, 0.0f - back.y, 0.0f - back.z, 0.0f - back._pad };
    float angle = rage::cmAngleBetween(reinterpret_cast<const rage::cmVec4&>(toBall),
                                     reinterpret_cast<const rage::cmVec4&>(forward));
    if (toBall.z * forward.x - toBall.x * forward.z < 0.0f)
        angle = -angle;
    return !(angle < m_minAngle) && !(angle > m_maxAngle);
}

/** pcrSwingMissRangeSphere::IsType @ 0x820EC248 | size: 0x48 */
bool pcrSwingMissRangeSphere::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_MISS_RANGE_SPHERE);
}

/** pcrSwingMissRangeSphere::RegisterFields @ 0x820EC290 | size: 0x64 */
void pcrSwingMissRangeSphere::RegisterFields() {
    RegisterSerializedField(this, "Center", &m_centre, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "Radius", &m_radius, &g_floatFieldType, 0);
}

/** pcrSwingMissRangeSphere::GetTypeName @ 0x820E7C98 | size: 0xC */
const char* pcrSwingMissRangeSphere::GetTypeName() const {
    return "pcrSwingMissRangeSphere";
}

/** pcrSwingMissRangeSphere::Prepare @ 0x820EC158 | size: 0xA0 */
void pcrSwingMissRangeSphere::Prepare(const vec3* creatureMatrix) {
    m_worldCentre = m_centre;
    TransformPointInPlace(&m_worldCentre, creatureMatrix);
    m_radiusSquared = m_radius * m_radius;
}

/** pcrSwingMissRangeSphere::Contains @ 0x820EC1F8 | size: 0x50. The score is the distance squared. */
bool pcrSwingMissRangeSphere::Contains(const pongLerpEntry* ball, float* outScore) const {
    const vec3 d = { m_worldCentre.x - ball->m_position.x, m_worldCentre.y - ball->m_position.y,
                     m_worldCentre.z - ball->m_position.z, 0.0f };
    *outScore = d.x * d.x + d.y * d.y + d.z * d.z;
    return *outScore <= m_radiusSquared;
}

// ── pcrSwingMissData, pcrSwingMissSet ───────────────────────────────────────

/** pcrSwingMissData::~pcrSwingMissData @ 0x820E7CB8 | size: 0x74 */
pcrSwingMissData::~pcrSwingMissData() {
    if (m_ranges.m_capacity != 0)
        rage_free(m_ranges.m_data);
}

/** pcrSwingMissData::PostLoadChildren @ 0x820E83F8 | size: 0x98. Every child is a range. */
void pcrSwingMissData::PostLoadChildren() {
    CollectChildren(this, TYPE_XML_NODE_BASE_A, &m_ranges);
}

/** pcrSwingMissData::IsType @ 0x820E8268 | size: 0x48 */
bool pcrSwingMissData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_SWING_MISS_DATA);
}

/** pcrSwingMissData::RegisterFields @ 0x820E82B0 | size: 0x148 */
void pcrSwingMissData::RegisterFields() {
    RegisterSerializedField(this, "AnimName", &m_clip, &g_clipFieldType, 0);
    RegisterSerializedField(this, "MinStartPosX", &m_minStartX, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxStartPosX", &m_maxStartX, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ContactFrame", &m_contactFrame, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "MaxFramesBefore", &m_maxFramesBefore, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "MaxFramesAfter", &m_maxFramesAfter, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "MaxSamplesFromEnd", &m_maxSamplesFromEnd, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "HitZone", &m_hitZone, &g_hitZoneFieldType, 0);
    RegisterSerializedField(this, "ActivationCategory", &m_activationCategory, &g_categoryFieldType, 0);
}

/** pcrSwingMissData::GetTypeName @ 0x820E8258 | size: 0xC */
const char* pcrSwingMissData::GetTypeName() const {
    return "pcrSwingMissData";
}

/**
 * pcrSwingMissData::TryPlan @ 0x820E7D30 | size: 0x2B0 (was pcrPostPointBlender_7D30_h)
 *
 * Goes back from the last ball sample. The ball must have bounced once, reach
 * a range near the contact frame and be among the last MaxSamplesFromEnd.
 */
bool pcrSwingMissData::TryPlan(const vec3* creatureMatrix, SwingPlan* plan, int32_t playerIndex) {
    bool allowed = pcrActivationCategory_IsActive(playerIndex, m_activationCategory);
    if (!CallVirtual<bool>(g_pGameLogic, 21))
        allowed = false;
    if (!allowed || IsStartBlocked(creatureMatrix))
        return false;

    const float latest   = static_cast<float>(m_maxFramesAfter + m_contactFrame) * kFrameTime;
    const float earliest = static_cast<float>(m_contactFrame - m_maxFramesBefore) * kFrameTime;
    for (int i = 0; i < m_ranges.m_count; ++i)
        m_ranges.m_data[i]->Prepare(creatureMatrix);

    auto& ring = ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14)->m_queue.m_ring;
    int samples = 0;
    for (int32_t i = ring.m_count - 1; i > 0; --i) {
        const pongLerpEntry& ball = ring.At(i);
        const float timeLeft = ball.m_time - MatchTime();
        if (timeLeft > latest)
            continue;
        if (timeLeft < earliest)
            return false;
        if (!ball.m_unk0A || ball.m_unk08)
            continue;

        float score = 0.0f;
        bool contained = false;
        for (int k = 0; k < m_ranges.m_count && !contained; ++k)
            contained = m_ranges.m_data[k]->Contains(&ball, &score);
        if (contained) {
            FillPlan(plan, &ball, score);
            return true;
        }
        if (++samples >= m_maxSamplesFromEnd)
            return false;
    }
    return false;
}

/**
 * pcrSwingMissData::IsStartBlocked @ 0x820E7FE0 | size: 0xE0 (was pcrPostPointBlender_7FE0_fw)
 *
 * The limits for X are only looked at when at least one is inside -4..4.
 */
bool pcrSwingMissData::IsStartBlocked(const vec3* creatureMatrix) const {
    const vec3& position = creatureMatrix[3];
    if (m_minStartX > -4.0f || m_maxStartX < g_missSideLimit) {
        const float x = position.z < 0.0f ? -position.x : position.x;
        if (x < m_minStartX || x > m_maxStartX)
            return true;
    }
    return !m_path->IsInside(&creatureMatrix->x, g_pMotionRangeMgr->m_pFirst);
}

/** pcrSwingMissData::FillPlan @ 0x820E80C0 | size: 0x198 */
void pcrSwingMissData::FillPlan(SwingPlan* plan, const pongLerpEntry* ball, float score) const {
    plan->Clear();
    plan->m_snapshot.CopyFrom(*ball);

    const int32_t frames   = FrameCount(m_clip);
    const int16_t contact  = static_cast<int16_t>(m_contactFrame);
    plan->m_unk12C            = 0.0f;
    plan->m_anticipationFrame = 0;
    plan->m_contactFrame      = contact;
    plan->m_blendOutFrame     = static_cast<int16_t>(frames - 1);
    plan->m_blendEndFrame     = static_cast<int16_t>(frames - 1);
    plan->m_timeUntilStart    = -__builtin_fmaf(static_cast<float>(contact), kFrameTime,
                                                -(plan->m_snapshot.m_time - MatchTime()));
    plan->m_contactPosition = ball->m_position;
    pongLerpQueue_UpdateFlags(plan, ball->m_time - MatchTime());

    plan->m_score   = score;
    plan->m_hitZone = static_cast<uint8_t>(m_hitZone);
    plan->m_flags   = (plan->m_flags & ~SwingPlan::kUnk01) | SwingPlan::kMiss;
    UseSingleClip(plan, m_clip);
}

/** pcrSwingMissSet::~pcrSwingMissSet @ 0x820E79A8 | size: 0x74 */
pcrSwingMissSet::~pcrSwingMissSet() {
    if (m_misses.m_capacity != 0)
        rage_free(m_misses.m_data);
}

/** pcrSwingMissSet::PostLoadChildren @ 0x820E7A78 | size: 0x98 */
void pcrSwingMissSet::PostLoadChildren() {
    CollectChildren(this, TYPE_SWING_MISS_DATA, &m_misses);
}

/** pcrSwingMissSet::IsType @ 0x820E7A30 | size: 0x48 */
bool pcrSwingMissSet::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_SWING_MISS_SET);
}

/** pcrSwingMissSet::GetTypeName @ 0x820E7A20 | size: 0xC */
const char* pcrSwingMissSet::GetTypeName() const {
    return "pcrSwingMissSet";
}

// ── pcrSwingAbortData, pcrSwingAbortSet ─────────────────────────────────────

/** pcrSwingAbortData::~pcrSwingAbortData @ 0x820EB4B0 | size: 0x5C */
pcrSwingAbortData::~pcrSwingAbortData() = default;

/** pcrSwingAbortData::IsType @ 0x820EB520 | size: 0x48 */
bool pcrSwingAbortData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_SWING_ABORT_DATA);
}

/** pcrSwingAbortData::RegisterFields @ 0x820EB568 | size: 0xB0 */
void pcrSwingAbortData::RegisterFields() {
    RegisterSerializedField(this, "ApproxHitZone", &m_approxHitZone, &g_approxHitZoneFieldType, 0);
    RegisterSerializedField(this, "AnimName", &m_clip, &g_clipFieldType, 0);
    RegisterSerializedField(this, "AnticipationFrame", &m_anticipationFrame, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "AnticipationFrameTolerance", &m_anticipationFrameTolerance, &g_xmlType_Int, 0);
}

/** pcrSwingAbortData::GetTypeName @ 0x820EB510 | size: 0xC */
const char* pcrSwingAbortData::GetTypeName() const {
    return "pcrSwingAbortData";
}

/** pcrSwingAbortSet::~pcrSwingAbortSet @ 0x820E8F70 | size: 0x74 */
pcrSwingAbortSet::~pcrSwingAbortSet() {
    if (m_aborts.m_capacity != 0)
        rage_free(m_aborts.m_data);
}

/** pcrSwingAbortSet::PostLoadChildren @ 0x820E95B0 | size: 0x98 */
void pcrSwingAbortSet::PostLoadChildren() {
    CollectChildren(this, TYPE_SWING_ABORT_DATA, &m_aborts);
}

/** pcrSwingAbortSet::IsType @ 0x820E94F8 | size: 0x48 */
bool pcrSwingAbortSet::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_SWING_ABORT_SET);
}

/** pcrSwingAbortSet::RegisterFields @ 0x820E9540 | size: 0x6C */
void pcrSwingAbortSet::RegisterFields() {
    RegisterSerializedField(this, "AutoMoveWidth", &m_autoMoveWidth, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MidRangeWidth", &m_midRangeWidth, &g_floatFieldType, 0);
}

/** pcrSwingAbortSet::GetTypeName @ 0x820E94E8 | size: 0xC */
const char* pcrSwingAbortSet::GetTypeName() const {
    return "pcrSwingAbortSet";
}

/** pcrSwingAbortSet::TryPlan @ 0x820E8FE8 | size: 0xE0 (was pongLerpQueue_8FE8) */
bool pcrSwingAbortSet::TryPlan(const vec3* creatureMatrix, SwingPlan* plan) const {
    if (!CallVirtual<bool>(g_pGameLogic, 22))
        return false;

    int32_t zone = 6;
    float time = 0.0f;
    if (!FindZone(creatureMatrix, &zone, &time))
        return false;
    for (int i = 0; i < m_aborts.m_count; ++i) {
        if (m_aborts.m_data[i]->m_approxHitZone == zone) {
            FillPlan(plan, m_aborts.m_data[i], time);
            return true;
        }
    }
    return false;
}

/** pcrSwingAbortSet::FindZone @ 0x820E90C8 | size: 0x118 (was pongLerpQueue_90C8) */
bool pcrSwingAbortSet::FindZone(const vec3* creatureMatrix, int32_t* outZone, float* outTime) const {
    gdBallPredictData* path = ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14);
    const uint32_t flags = *GuestPtr<uint32_t>(path->m_pFlags);
    if (!(flags & 0x1) || !(flags & 0x2))
        return false;

    *outTime = path->m_outcomeTime;
    const int32_t index = BallPath_FindNearestIndex(path, path->m_outcomeTime);
    const vec3* ball = index > 0 ? &path->m_queue.m_ring.At(index).m_position
                                 : &(*g_gameBallStatePtr)->Position();
    *outZone = ClassifyBall(creatureMatrix, ball);
    return true;
}

/**
 * pcrSwingAbortSet::ClassifyBall @ 0x820E91E0 | size: 0x150 (was pongLerpQueue_91E0_wrh)
 *
 * 1, 0 and 2 are the zones close to, further from and far from the creature on
 * one side, 4, 3 and 5 those on the other. A far zone without a clip becomes
 * the middle one.
 */
int32_t pcrSwingAbortSet::ClassifyBall(const vec3* creatureMatrix, const vec3* ballPosition) const {
    const vec3& position = creatureMatrix[3];
    const float distance = std::fabs(ballPosition->x - position.x);
    const bool isClose  = distance < m_autoMoveWidth * 0.5f;
    const bool isMiddle = !isClose && distance < m_midRangeWidth * 0.5f;

    const bool isFirstSide = (position.z > 0.0f) == (position.x < ballPosition->x);
    const int32_t middleZone = isFirstSide ? 0 : 3;
    if (isClose)
        return middleZone + 1;
    if (isMiddle)
        return middleZone;

    const int32_t farZone = middleZone + 2;
    for (int i = 0; i < m_aborts.m_count; ++i) {
        if (m_aborts.m_data[i]->m_approxHitZone == farZone)
            return farZone;
    }
    return middleZone;
}

/**
 * pcrSwingAbortSet::FillPlan @ 0x820E9330 | size: 0x1B8 (was pongLerpQueue_9330_h)
 *
 * The snapshot has a time only.
 */
void pcrSwingAbortSet::FillPlan(SwingPlan* plan, const pcrSwingAbortData* data, float time) const {
    plan->Clear();
    plan->m_snapshot.Clear();
    plan->m_snapshot.m_time = time;
    plan->m_contactPosition = {};
    pongLerpQueue_UpdateFlags(plan, time - MatchTime());

    const int32_t frames = FrameCount(data->m_clip);
    const int16_t frame  = static_cast<int16_t>(data->m_anticipationFrame);
    plan->m_flags |= SwingPlan::kAbort;
    plan->m_unk12C            = 0.0f;
    plan->m_anticipationFrame = frame;
    plan->m_contactFrame      = frame;
    plan->m_blendOutFrame     = static_cast<int16_t>(frames - 1);
    plan->m_blendEndFrame     = static_cast<int16_t>(frames - 1);
    plan->m_timeUntilStart    = -__builtin_fmaf(
        static_cast<float>(frame - data->m_anticipationFrameTolerance), kFrameTime,
        -(plan->m_snapshot.m_time - MatchTime()));
    plan->m_hitZone = data->m_approxHitZone >= 0 && data->m_approxHitZone < 2 ? HIT_ZONE_FOREHAND
                                                                              : HIT_ZONE_BACKHAND;
    plan->m_score  = 0.0f;
    plan->m_flags &= ~SwingPlan::kUnk01;
    UseSingleClip(plan, data->m_clip);
}
