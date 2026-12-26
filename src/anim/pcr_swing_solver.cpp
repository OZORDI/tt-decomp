/**
 * pcr_swing_solver.cpp - choosing the swing that meets the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * pcrSwingSolver::Select moves the predicted path of the ball into the
 * creature's space, asks every swing set for a blend whose contact point lies
 * on it and keeps the best SwingPlan. While the ball may still be let go it
 * uses the clips for broken-off swings instead, and when nothing reaches the
 * ball those for a miss.
 */

#include "anim/pcr_swing.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/data/gd_game_data.hpp"

#include "game/data/gd_hit_tuning.hpp"
#include "game/data/xml_enum_types.hpp"
#include "game/match/match_timing.hpp"
#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_network_io.hpp"
#include "game/player/pong_player.hpp"
#include "game/player/pong_player_internal.hpp"
#include "game/pong_lerp_queue.hpp"
#include "graphics/grc_font.hpp"
#include "physics/ph_archetype.hpp"
#include "physics/ph_math.hpp"
#include "physics/ph_rotation.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/animation/anim_player.hpp"
#include "rage/math/dot_product.hpp"
#include "rage/math/rounded_product.hpp"
#include "rage/math/refined_estimate.hpp"
#include "rage/time_manager.hpp"

#include <cmath>
#include <initializer_list>
#include <utility>

using namespace pongGuest;

class gdBallFudgeMgr;
vec3 g_kCourtBoxOuterMin = {};  // @ 0x82607210
vec3 g_kCourtBoxOuterMax = {};  // @ 0x82607220
vec3 g_kCourtBoxInnerMax = {};  // @ 0x82607230
vec3 g_kCourtBoxInnerMin = {};  // @ 0x82607240

SwingBallPath g_swingBallPath;             // @ 0x82606970
float    g_swingStick[2][2];               // @ 0x82606960  X and Z of the stick of each player
uint8_t  g_ignoreActivationHistory;        // @ 0x82606336
uint8_t  g_showsActivationCategories;      // @ 0x82606337  nothing sets it
float    g_activationCategoriesX = 50.0f;  // @ 0x825C9FE4
float    g_activationCategoriesY = 260.0f; // @ 0x825C9FE8
constexpr int32_t kCategoryCount = 14;
/** Categories that stay active once used, see g_categoryUsed. */
uint8_t  g_isCategorySticky[kCategoryCount] = { 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0 };  // @ 0x825C9CC0
uint8_t  g_categoryUsed[2][kCategoryCount];           // @ 0x825EAB48  cleared by 0x820CE170
float    g_overTableMaxZ = 2.8f;           // @ 0x825C9C7C
float    g_overTableMinX = -1.5f;          // @ 0x825C9C80
float    g_overTableMaxXBackhand = 1.5f;   // @ 0x825C9C8C
float    g_inputScoreLimit = 2.7f;         // @ 0x825C9CBC

extern "C" bool GetWayIntoBox(const vec3* pos, const vec3* boundMin,
                                    const vec3* boundMax, vec3* outDelta);  // @ 0x820E8740

namespace {

constexpr float kPi        = 3.14159274f;    // @ 0x82079B30
constexpr float kFrameTime = 1.0f / 30.0f;   // @ 0x82079BB8
constexpr float kFrameRate = 30.0f;          // @ 0x82079BBC
constexpr int   kMaxSamples = 10;

/** The predicted path of the ball. */
gdBallPredictData* BallPath() {
    return g_pBallPredictManager->GetCorrectedPath();
}
uint32_t BallFlags() {
    return BallPath()->Outcome();
}
/** Whether the ball will touch the table twice. @ 0x820D9C18 | size: 0x58 */
bool BallBouncesTwice() {
    const uint32_t ballFlags = BallFlags();
    return (ballFlags & gdBallPredictData::kOutcomeKnown) && (ballFlags & gdBallPredictData::kOutcomeTwoBounces);
}
float MatchTime() {
    return GetMatchTiming()->m_time;
}

float DistanceSquared(const vec3& a, const vec3& b) {
    const vec3 d = { a.x - b.x, a.y - b.y, a.z - b.z, 0.0f };
    return rage::DotProduct3(d, d);
}

/** How far around the ball's path a zone may look. */
const gdBallFudgeData& RangeOfZone(int32_t hitZone) {
    return *g_ballTuning->m_pByHitZone[hitZone < 0 ? 0 : hitZone > HIT_ZONE_LAST ? HIT_ZONE_LAST : hitZone];
}

bool LeavesRange(float value, float lower, float upper) {
    return (value < lower || value > upper) && std::fabs(value) > g_blendCurveOffset;
}
bool LeavesRectangle(const vec3& move, const vec3* lower, const vec3* upper) {
    return LeavesRange(move.x, lower->x, upper->x) || LeavesRange(move.z, lower->z, upper->z);
}

/** Position of the solver's target along X, as seen from the +Z side. */
float MirroredX(const pcrSwingSolver* solver) {
    const float x = solver->m_targetPosition.x;
    return MatchSlots()->m_bFarSide[solver->m_playerIndex] == 0 ? -x : x;
}

/** Stick direction along an axis is more than 45 degrees worth. */
bool StickPoints(int32_t playerIndex, float axisX, float axisZ) {
    const float x = g_swingStick[playerIndex][0];
    const float z = g_swingStick[playerIndex][1];
    const float lengthSquared = __builtin_fmaf(x, x, z * z);
    if (lengthSquared == 0.0f)
        return false;
    const float scale = 1.0f / std::sqrt(lengthSquared);
    return x * scale * axisX + z * scale * axisZ > 0.707f;  // @ 0x8207A008
}
bool IsStickCentered(int32_t playerIndex) {
    const float x = g_swingStick[playerIndex][0];
    const float z = g_swingStick[playerIndex][1];
    return __builtin_fmaf(x, x, z * z) == 0.0f;
}
bool IsInputScoreLow(int32_t playerIndex) {
    return std::fabs(g_inputScoreByPlayer[playerIndex]) < g_inputScoreLimit;
}

}  // namespace

// ── Activation categories ───────────────────────────────────────────────────

/** IsStickForward @ 0x820D4CF8 | size: 0xA8 */
bool IsStickForward(int32_t playerIndex) {
    return StickPoints(playerIndex, 0.0f, 1.0f);
}

/**
 * pcrActivationCategory::IsActive @ 0x820D45A0 | size: 0x758
 *
 * Tests the stick and the input score of a player. Category 1, and players that
 * are not driven by a player record, always pass; categories outside 1 to 13 do
 * not. A sticky category passes once it was used for the current ball.
 */
bool pcrActivationCategory::IsActive(int32_t playerIndex, int32_t category) {
    if (MatchSlots()->m_controlModes[playerIndex] != gdGameData::CONTROL_HUMAN)
        return true;
    if (!g_ignoreActivationHistory && g_isCategorySticky[category]
        && g_categoryUsed[playerIndex][category])
        return true;

    const float stickX = g_swingStick[playerIndex][0];
    switch (category) {
    case 1:
        return true;
    case 2:
        return !IsStickForward(playerIndex);
    case 3:
        return !IsStickForward(playerIndex) && IsInputScoreLow(playerIndex);
    case 4:
        return !IsStickForward(playerIndex) && !IsInputScoreLow(playerIndex);
    case 5:
        return StickPoints(playerIndex, -1.0f, 0.0f);
    case 6:
        return StickPoints(playerIndex, 1.0f, 0.0f);
    case 7:
        return IsStickForward(playerIndex) && IsInputScoreLow(playerIndex);
    case 8:
        return IsStickForward(playerIndex) && !IsInputScoreLow(playerIndex);
    case 9:
        return StickPoints(playerIndex, 0.0f, -1.0f);
    case 10:
        return IsStickForward(playerIndex) && stickX < 0.0f;
    case 11:
        return IsStickForward(playerIndex) && !(stickX < 0.0f);
    case 12:
        return !IsStickCentered(playerIndex) && !IsStickForward(playerIndex)
            && stickX < 0.0f && !IsInputScoreLow(playerIndex);
    case 13:
        return !IsStickCentered(playerIndex) && !IsStickForward(playerIndex)
            && !(stickX < 0.0f) && !IsInputScoreLow(playerIndex);
    default:
        return false;
    }
}

/** What the list shows for a player: '*' if a sticky category was used, else 'X' if the category is active. */
static char GetCategoryMark(int32_t playerIndex, int32_t category) {
    if (!g_ignoreActivationHistory && g_isCategorySticky[category] && g_categoryUsed[playerIndex][category])
        return '*';
    return pcrActivationCategory::IsActive(playerIndex, category) ? 'X' : ' ';
}

/** pcrActivationCategory::DrawDebug @ 0x820D4DA0 | size: 0x1D8 */
void pcrActivationCategory::DrawDebug() {
    constexpr float kLineHeight = 12.0f;    // @ 0x82079CA8
    const float x = g_activationCategoriesX;
    float y = g_activationCategoriesY;
    if (!g_showsActivationCategories)
        return;
    const char sticky = g_ignoreActivationHistory ? '-' : '+';
    const char* const* const names = g_categoryFieldType.GetNames();
    for (int32_t category = 0; category < kCategoryCount; ++category) {
        const char second = GetCategoryMark(1, category);
        const char first  = GetCategoryMark(0, category);
        g_pGrcFont->Printf(x, y, "%c %c|%c %s", g_isCategorySticky[category] ? sticky : ' ', first, second,
                           names[category]);
        y += kLineHeight;
    }
}

// ── SwingPlan ───────────────────────────────────────────────────────────────

/** SwingPlan::SwingPlan @ 0x820D69F8 | size: 0xA8 */
SwingPlan::SwingPlan() {
    m_snapshot.Clear();
    Clear();
}

/** SwingPlan::Clear @ 0x820D6D48 | size: 0x110 */
void SwingPlan::Clear() {
    m_clips.Clear();

    m_snapshot.Clear();
    m_contactPosition = {};

    m_matrix[0].x = 1.0f; m_matrix[0].y = 0.0f; m_matrix[0].z = 0.0f;
    m_matrix[1].x = 0.0f; m_matrix[1].y = 1.0f; m_matrix[1].z = 0.0f;
    m_matrix[2].x = 0.0f; m_matrix[2].y = 0.0f; m_matrix[2].z = 1.0f;
    m_matrix[3] = {};

    m_timeUntilStart = -1.0f;  // @ 0x825C5938
    m_score  = 0.0f;
    m_elapsedTime = 0.0f;
    m_startDelay = 0.0f;
    m_anticipationFrame = -1;
    m_contactFrame      = -1;
    m_blendOutFrame     = -1;
    m_blendEndFrame     = -1;
    m_flags     = 0;
    m_hitZone   = HIT_ZONE_NONE;
    m_entryPose = 0;
}

/** SwingPlan::CopyFrom @ 0x820D7358 | size: 0x19C. Copies all but the xmlNode part and padding. */
void SwingPlan::CopyFrom(const SwingPlan& source) {
    m_clips = source.m_clips;
    m_snapshot.CopyFrom(source.m_snapshot);
    m_contactPosition = source.m_contactPosition;
    for (int row = 0; row < 4; ++row)
        m_matrix[row] = source.m_matrix[row];
    m_timeUntilStart    = source.m_timeUntilStart;
    m_score             = source.m_score;
    m_elapsedTime       = source.m_elapsedTime;
    m_startDelay        = source.m_startDelay;
    m_anticipationFrame = source.m_anticipationFrame;
    m_contactFrame      = source.m_contactFrame;
    m_blendOutFrame     = source.m_blendOutFrame;
    m_blendEndFrame     = source.m_blendEndFrame;
    m_flags             = source.m_flags;
    m_hitZone           = source.m_hitZone;
    m_entryPose         = source.m_entryPose;
}

/** SwingPlan::ReadFrom @ 0x820D74F8 | size: 0x190 */
void SwingPlan::ReadFrom(rage::datBitBuffer* buffer) {
    buffer->ReadBytes(m_clips.m_weights, sizeof(m_clips.m_weights));
    for (vec3* vector : {&m_clips.m_contactPoint, &m_clips.m_contactNormal, &m_clips.m_postHitPaddleVel,
                         &m_clips.m_totalMoverTrans})
        ReadVector3FromNetwork(buffer, vector);
    m_snapshot.ReadFrom(buffer);
    ReadVector3FromNetwork(buffer, &m_contactPosition);
    for (vec3& row : m_matrix)
        ReadVector3FromNetwork(buffer, &row);
    for (float* value : {&m_timeUntilStart, &m_score, &m_elapsedTime, &m_startDelay})
        buffer->ReadFloat(value);
    for (int16_t* frame : {&m_anticipationFrame, &m_contactFrame, &m_blendOutFrame, &m_blendEndFrame})
        buffer->ReadS16(frame);
    for (uint8_t* value : {&m_flags, &m_hitZone, &m_entryPose})
        buffer->ReadU8(value, 8);
}

/** SwingPlan::WriteTo @ 0x820D7688 | size: 0x1A8 */
void SwingPlan::WriteTo(rage::datBitBuffer* buffer) const {
    m_clips.WriteTo(buffer);
    m_snapshot.WriteTo(buffer);
    for (const vec3* vector : {&m_contactPosition, &m_matrix[0], &m_matrix[1], &m_matrix[2], &m_matrix[3]}) {
        buffer->AppendFloat(vector->x);
        buffer->AppendFloat(vector->y);
        buffer->AppendFloat(vector->z);
    }
    for (float value : {m_timeUntilStart, m_score, m_elapsedTime, m_startDelay})
        buffer->AppendFloat(value);
    for (int16_t frame : {m_anticipationFrame, m_contactFrame, m_blendOutFrame, m_blendEndFrame})
        buffer->AppendSigned(frame, 16);
    for (uint8_t value : {m_flags, m_hitZone, m_entryPose})
        buffer->AppendUnsigned(value, 8);
}

/** SwingPlan::HasSnapshot @ 0x820D6D20 | size: 0x24 */
bool SwingPlan::HasSnapshot() const {
    return m_snapshot.m_time > 0.0f;
}

/**
 * SwingPlan::IsBetterThan @ 0x820D6F48 | size: 0x40C
 *
 * A plan that is ready beats one that is not. Among plans that are not ready
 * the first difference decides: a broken-off swing, a ball that bounced only
 * once, a distance below the limit, a start that is still ahead. Then the
 * smaller score or the later start wins.
 */
bool SwingPlan::IsBetterThan(const SwingPlan* other) const {
    SwingPlan* const self  = const_cast<SwingPlan*>(this);
    SwingPlan* const rival = const_cast<SwingPlan*>(other);

    if (HasSnapshot() && !other->HasSnapshot())
        return true;
    if (SwingPlan_CanHitBall(self) && !SwingPlan_CanHitBall(rival))
        return true;
    if (SwingPlan_CanHitBall(self) || SwingPlan_CanHitBall(rival)) {
        // The original asks both again, although neither answer changes the result.
        if (SwingPlan_CanHitBall(self) && SwingPlan_CanHitBall(rival))
            return false;
        return false;
    }

    const bool isAbort = m_flags & kAbort, otherIsAbort = other->m_flags & kAbort;
    if (isAbort != otherIsAbort)
        return isAbort;

    const bool bounced      = m_snapshot.m_isInReach && !m_snapshot.m_isTableBounce;
    const bool otherBounced = other->m_snapshot.m_isInReach && !other->m_snapshot.m_isTableBounce;
    if (bounced != otherBounced)
        return bounced;

    const bool isNear = m_flags & kNear, otherIsNear = other->m_flags & kNear;
    if (isNear != otherIsNear)
        return isNear;
    if (!isNear)
        return m_score < other->m_score;

    const bool canStart      = m_timeUntilStart >= 0.0f;
    const bool otherCanStart = other->m_timeUntilStart >= 0.0f;
    if (canStart != otherCanStart)
        return canStart;
    return !canStart && m_timeUntilStart > other->m_timeUntilStart;
}

// ── SwingBallPath ───────────────────────────────────────────────────────────

/** SwingBallPath::SwingBallPath @ 0x820E8830 | size: 0xC4, expanded in what creates g_swingBallPath */
SwingBallPath::SwingBallPath() {
    for (gdBallPredictSample& sample : m_reservedSamples)
        sample.Clear();
}

/**
 * SwingBallPath::Refresh @ 0x820E88F8 | size: 0x258
 *
 * Takes the samples from the first that bounced once until the next that did
 * not. With flag 2 or 4 of the ball the path starts where the ball no longer
 * rises.
 */
void SwingBallPath::Refresh(const vec3* toCreature, int32_t playerIndex) {
    m_playerIndex = playerIndex;
    m_first  = -1;
    m_reservedFlag = 0;
    m_count  = 0;
    m_frame  = 0;

    gdBallPredictData* ball = BallPath();
    const int32_t sampleCount = ball->m_queue.m_ring.m_count;
    m_first = gdBallPredictData_FindFirstBounced(ball);
    const int32_t first = m_first;

    if (sampleCount > 0 && first >= 0) {
        int32_t end = gdBallPredictData_FindEndOfBounced(ball, first);
        if (end < 0)
            end = sampleCount;

        if (ball->Outcome() & (gdBallPredictData::kOutcomeTwoBounces | gdBallPredictData::kOutcomeShort)) {
            for (int32_t i = first; i < end; ++i) {
                if (ball->m_queue.m_ring.At(i).m_velocity.y <= 0.0f) {
                    m_first = i;
                    break;
                }
            }
        }

        m_count = end - m_first;
        for (int32_t i = 0; i < m_count; ++i) {
            vec3& position = m_positions[i];
            position = ball->m_queue.m_ring.At(m_first + i).m_position;
            const float x = position.x, y = position.y, z = position.z;
            const vec3* const m = toCreature;
            position.x = __builtin_fmaf(m[0].x, x, __builtin_fmaf(m[2].x, z, m[1].x * y)) + m[3].x;
            position.y = __builtin_fmaf(m[0].y, x, __builtin_fmaf(m[2].y, z, m[1].y * y)) + m[3].y;
            position.z = __builtin_fmaf(m[1].z, y, __builtin_fmaf(m[0].z, x, m[2].z * z)) + m[3].z;
        }
    }
    m_frame = g_timeManager.m_frame;
}

/**
 * SwingBallPath::FindInBox @ 0x820E8B50 | size: 0x188
 *
 * Searches from the last sample back. The indices may hold limits for the
 * search on entry; negative means none. Once a sample lies in the box the
 * search ends at the next that does not.
 */
int SwingBallPath::FindInBox(const vec3* lower, const vec3* upper,
                             int32_t* outFirst, int32_t* outLast) const {
    int32_t last = *outLast < 0 ? m_count - 1 : *outLast;
    last = last < 0 ? 0 : last > m_count - 1 ? m_count - 1 : last;
    int32_t first = *outFirst < 0 ? 0 : *outFirst;
    if (first > last)
        first = last;

    *outFirst = -1;
    *outLast  = -1;
    int32_t nearest = -1;
    float nearestDistance = -1.0f;  // @ 0x825C5938; 0 once a sample was inside

    for (int32_t i = last; i >= first; --i) {
        vec3 outside = {};
        if (GetWayIntoBox(&m_positions[i], lower, upper, &outside)) {
            if (*outLast < 0)
                *outLast = i;
            *outFirst = i;
            nearestDistance = 0.0f;
            continue;
        }
        if (nearestDistance == 0.0f)
            break;
        const float distance = rage::DotProduct3(outside, outside);
        if (nearestDistance < 0.0f || distance < nearestDistance) {
            nearestDistance = distance;
            nearest = i;
        }
    }

    if (*outFirst < 0 && *outLast < 0) {
        *outFirst = nearest;
        *outLast  = nearest;
    }
    return *outLast - *outFirst + 1;
}

/** gdBallPredictData_FindFirstBounced @ 0x821D8990 | size: 0xA0. -1 if there is none. */
int32_t gdBallPredictData_FindFirstBounced(gdBallPredictData* ball) {
    auto& ring = ball->m_queue.m_ring;
    for (int32_t i = 0; i < ring.m_count; ++i) {
        const gdBallPredictSample& entry = ring.At(i);
        if (entry.m_isInReach && !entry.m_isTableBounce)
            return i;
    }
    return -1;
}

/** gdBallPredictData_FindEndOfBounced @ 0x821D8A30 | size: 0xA0. -1 if there is none. */
int32_t gdBallPredictData_FindEndOfBounced(gdBallPredictData* ball, int32_t first) {
    auto& ring = ball->m_queue.m_ring;
    for (int32_t i = first; i < ring.m_count; ++i) {
        const gdBallPredictSample& entry = ring.At(i);
        if (!(entry.m_isInReach && !entry.m_isTableBounce))
            return i;
    }
    return -1;
}

/** BallPath_TimeOfFirstBounced @ 0x820D94F8 | size: 0xE4. The match time if there is none. */
float BallPath_TimeOfFirstBounced() {
    gdBallPredictData* ball = BallPath();
    const int32_t first = gdBallPredictData_FindFirstBounced(ball);
    return first < 0 ? MatchTime() : ball->m_queue.m_ring.At(first).m_time;
}

/** gdBallPredictData_FindNearestIndex @ 0x821D8168 | size: 0x12C. Index of the sample for a time, -1 when empty. */
int32_t gdBallPredictData_FindNearestIndex(gdBallPredictData* ball, float time) {
    auto& ring = ball->m_queue.m_ring;
    if (ring.m_count == 0)
        return -1;
    if (time <= ring.At(0).m_time)
        return 0;
    if (time >= ring.At(ring.m_count - 1).m_time)
        return ring.m_count - 1;

    int32_t first = 0, second = -1;
    float t = -1.0f;
    ball->m_queue.FindNeighborIndices(time, &first, &second, &t);
    return t > 0.5f ? second : first;
}

/** gdBallPredictData_FindNearestDepth @ 0x821D7ED8 | size: 0xFC. Sample whose Z is nearest; the search ends when it recedes. */
gdBallPredictSample* gdBallPredictData_FindNearestDepth(gdBallPredictData* ball, float depth) {
    auto& ring = ball->m_queue.m_ring;
    float   nearestDistance = std::fabs(ring.At(0).m_position.z - depth);
    int32_t nearest = 0;
    for (int32_t i = 1; i < ring.m_count; ++i) {
        const float distance = std::fabs(ring.At(i).m_position.z - depth);
        if (!(distance < nearestDistance))
            break;
        nearestDistance = distance;
        nearest = i;
    }
    return &ring.At(nearest);
}

/**
 * TableBox_Update @ 0x820E8CD8 | size: 0x150
 *
 * Moves the boxes around the table that IsInsideCourtBox tests into the
 * space of a creature at `position`.
 */
void TableBox_Update(const vec3* position) {
    alignas(16) vec3 origin = *position;
    if (origin.z < 0.0f)
        Vector_RotateY(&origin.x, kPi);

    const float halfLength = TableDims()->m_extentZ * 0.5f;
    const void* net = *g_gameBallStatePtr;
    const float netHeight = net ? rage::phInst_GetBound(net)->m_radiusAboutCentroid : 0.0f;

    constexpr float kHalfWidth = 1.15f;     // @ 0x82079E5C
    constexpr float kGapBehindTable = 0.3f; // @ 0x825C4890
    const float height = netHeight + 0.8f;  // @ 0x8202D13C
    const float nearZ  = halfLength + kGapBehindTable;

    g_kCourtBoxOuterMin.x = -kHalfWidth;
    g_kCourtBoxOuterMin.y = 0.0f;
    g_kCourtBoxOuterMin.z = nearZ;
    g_kCourtBoxOuterMax.x = kHalfWidth;
    g_kCourtBoxOuterMax.y = height;
    g_kCourtBoxOuterMax.z = nearZ + 1.0f;
    g_kCourtBoxInnerMin.x = -kHalfWidth;
    g_kCourtBoxInnerMin.y = 0.0f;
    g_kCourtBoxInnerMin.z = 0.0f;
    g_kCourtBoxInnerMax.x = kHalfWidth;
    g_kCourtBoxInnerMax.y = height;
    g_kCourtBoxInnerMax.z = nearZ;

    for (vec3* corner : { &g_kCourtBoxInnerMax, &g_kCourtBoxOuterMin,
                          &g_kCourtBoxInnerMin, &g_kCourtBoxOuterMax }) {
        corner->x -= origin.x;
        corner->y -= origin.y;
        corner->z -= origin.z;
        corner->w -= origin.w;
    }
}

// ── pcrSwingSpace and pcrSwingSet ───────────────────────────────────────────

/** pcrSwingSpace::FindForPoint @ 0x820E9AB8 | size: 0x1D4 */
bool pcrSwingSpace::FindForPoint(const vec3* point, SwingPlan* plan, float* outDistanceSquared,
                                 const vec3* areaLower, const vec3* areaUpper,
                                 bool avoidTable) const {
    int   nearest = -1;
    float nearestDistance = 0.0f;
    for (int i = 0; i < m_blends.GetCount(); ++i) {
        const pcrSwingBlend* blend = m_blends[i];
        if (LeavesRectangle(blend->m_totalMoverTrans, areaLower, areaUpper))
            continue;
        if (avoidTable && IsInsideCourtBox(&blend->m_contactPoint))
            continue;
        const float distance = DistanceSquared(*point, blend->m_contactPoint);
        if (nearest < 0 || distance < nearestDistance) {
            nearestDistance = distance;
            nearest = i;
        }
    }
    if (nearest < 0)
        return false;

    plan->m_clips = *m_blends[nearest];
    *outDistanceSquared = nearestDistance;
    return true;
}

/** pcrSwingSpace::FindForPath @ 0x820E9890 | size: 0x224 */
bool pcrSwingSpace::FindForPath(const vec3* start, const vec3* path, SwingPlan* plan,
                                float* outDistanceSquared, const vec3* areaLower,
                                const vec3* areaUpper, bool avoidTable) const {
    int   nearest = -1;
    float nearestDistance = 0.0f;
    alignas(16) vec3 closest;
    for (int i = 0; i < m_blends.GetCount(); ++i) {
        const pcrSwingBlend* blend = m_blends[i];
        if (LeavesRectangle(blend->m_totalMoverTrans, areaLower, areaUpper))
            continue;
        if (avoidTable && IsInsideCourtBox(&blend->m_contactPoint))
            continue;

        const vec3& contact = blend->m_contactPoint;
        alignas(16) const vec3 fromContact = {
            start->x - contact.x, start->y - contact.y, start->z - contact.z,
            start->w - contact.w,
        };
        Segment_ClosestToOrigin(&fromContact, path, &closest);
        closest.x += contact.x;
        closest.y += contact.y;
        closest.z += contact.z;
        closest.x -= contact.x;  // back again, with the rounding of both steps
        closest.y -= contact.y;
        closest.z -= contact.z;

        const float distance = rage::DotProduct3(closest, closest);
        if (nearest < 0 || distance < nearestDistance) {
            nearestDistance = distance;
            nearest = i;
        }
    }
    if (nearest < 0)
        return false;

    plan->m_clips = *m_blends[nearest];
    *outDistanceSquared = nearestDistance;
    return true;
}

/**
 * Segment_ClosestToOrigin @ 0x8223C3B8 | size: 0xA4
 *
 * Point of the segment start..start + path that is nearest to the origin.
 * Returns 1 for the start, 2 for the end and 0 for a point between them.
 */
int Segment_ClosestToOrigin(const vec3* start, const vec3* path, vec3* outPoint) {
    constexpr float kEpsilon = 1e-12f;  // @ 0x82079C58
    const float along = -rage::DotProduct3(*path, *start);
    if (along <= kEpsilon) {
        *outPoint = *start;
        return 1;
    }
    const float rest = rage::DotProduct3(*path, *path) - along;
    if (rest <= kEpsilon) {
        *outPoint = { path->x + start->x, path->y + start->y, path->z + start->z,
                      path->w + start->w };
        return 2;
    }
    const float t = along / (rest + along);
    *outPoint = { rage::RoundedProduct(path->x, t) + start->x, rage::RoundedProduct(path->y, t) + start->y,
                  rage::RoundedProduct(path->z, t) + start->z, rage::RoundedProduct(path->w, t) + start->w };
    return 0;
}

/** pcrSwingSet::LeavesArea @ 0x820EAED8 | size: 0x118 */
bool pcrSwingSet::LeavesArea(const vec3* lower, const vec3* upper) const {
    for (int i = 0; i < m_swings.GetCount(); ++i) {
        const crAnimation* clip = m_swings[i]->m_clip;
        alignas(16) QuatPose motion;
        for (float& component : motion.m_translation)
            component = 0.0f;
        AnimClip_GetMoverMotion(clip, clip->m_duration, clip->m_duration, &motion);

        const vec3 move = { motion.m_translation[0], motion.m_translation[1],
                            motion.m_translation[2], 0.0f };
        if (!LeavesRectangle(move, lower, upper))
            return false;
    }
    return true;
}

/** pcrSwingSet::IsNotOverTable @ 0x820EAFF0 | size: 0x30 */
bool pcrSwingSet::IsNotOverTable() const {
    return !(m_hitZone == HIT_ZONE_FH_OTT || m_hitZone == HIT_ZONE_BH_OTT);
}

/** pcrSwingSet::MatchesSpecialty @ 0x820EB020 | size: 0x1DC */
bool pcrSwingSet::MatchesSpecialty(const uint32_t* swingFlags) const {
    const uint32_t flags = *swingFlags;
    const bool soft = flags & 0x08, side = flags & 0x10;
    const bool either = (flags & 0x20) || (flags & 0x40);
    switch (m_isSpecialty) {
    case 1:  return soft && !side && !either;
    case 2:  return !soft && side && !either;
    case 3:  return !soft && !side && either;
    default: return false;
    }
}

// ── pcrSwingSolver ──────────────────────────────────────────────────────────

/**
 * pcrSwingSolver::IsSetUsable @ 0x820D97E0 | size: 0x438
 *
 * Whether the stick, the specialty and the place of the creature allow a set.
 * ShortAndLow sets need a place near the middle of the table, SideOfTable sets
 * one beside it.
 */
bool pcrSwingSolver::IsSetUsable(const uint32_t* swingFlags, const pcrSwingSet* set,
                                 bool fromITZ, bool fromSoft) const {
    if (!pcrActivationCategory::IsActive(m_playerIndex, set->m_activationCategory))
        return false;
    if ((*swingFlags & 0x1) && set->m_isSpecialty != 0 && set->m_bDisableIfSpecialtyCheckFails
        && !set->MatchesSpecialty(swingFlags))
        return false;
    if (m_isItz)
        return true;
    if (fromITZ && !set->m_bAllowFallbackFromITZ)
        return false;
    if (fromSoft && !set->m_bAllowFallbackFromSoft)
        return false;
    if (set->m_bForwardLunge)
        return true;

    if (set->m_bShortAndLow) {
        if (BallBouncesTwice())
            return false;
        const bool  isNearSide = MatchSlots()->m_bFarSide[m_playerIndex] == 0;
        const float depth = isNearSide ? -m_targetPosition.z : m_targetPosition.z;
        const float x     = isNearSide ? -m_targetPosition.x : m_targetPosition.x;
        const bool  isBackhandLunge = set->m_hitZone == HIT_ZONE_BH_LUNGE;
        const float lower = isBackhandLunge ? -1.0f : g_overTableMinX;
        const float upper = isBackhandLunge ? g_overTableMaxXBackhand : 1.0f;
        return depth > g_overTableMaxZ || x < lower || x > upper;
    }

    const int32_t zone = set->m_hitZone;
    if (zone == HIT_ZONE_FH_SOT || zone == HIT_ZONE_BH_SOT) {
        if (BallBouncesTwice())
            return false;
        const atArray<pcrSwingData*>& swings = set->m_swings;
        if (zone == HIT_ZONE_FH_SOT) {
            const float x = MirroredX(this);
            float least = swings[0]->m_reachX;
            for (int i = 1; i < swings.GetCount(); ++i) {
                if (swings[i]->m_reachX < least)
                    least = swings[i]->m_reachX;
            }
            return least + x > TableDims()->m_extentX * 0.5f;
        }
        if (zone == HIT_ZONE_BH_SOT) {
            const float x = MirroredX(this);
            float greatest = swings[0]->m_reachX;
            for (int i = 1; i < swings.GetCount(); ++i) {
                if (swings[i]->m_reachX > greatest)
                    greatest = swings[i]->m_reachX;
            }
            return greatest + x < -(TableDims()->m_extentX * 0.5f);
        }
        rage_DebugLog("Unknown SOT swing set!  (Power Zone %d)", zone);
    }

    if (!BallBouncesTwice()) {
        const uint32_t ballFlags = BallFlags();
        if (!((ballFlags & gdBallPredictData::kOutcomeKnown) && (ballFlags & gdBallPredictData::kOutcomeShort)))
            return set->IsNotOverTable();
    }
    return true;
}

/**
 * pcrSwingSolver::CollectSamples @ 0x820D8D08 | size: 0x714
 *
 * Copies up to ten ball samples near the contact points of a set, oldest
 * first. If there are more, the box is taken without its margin and the
 * samples in it are extended on both sides. The capacity is not read.
 */
int pcrSwingSolver::CollectSamples(const pcrSwingSet* set, gdBallPredictSample* outSamples,
                                   int /*capacity*/) {
    const SwingBallPath& path = g_swingBallPath;
    if (path.m_count < 2)
        return 0;

    auto& ring = BallPath()->m_queue.m_ring;
    const vec3& first  = ring.At(path.m_first).m_position;
    const vec3& second = ring.At(path.m_first + 1).m_position;
    const float halfStep = rage::RefinedLength(DistanceSquared(first, second)) * 0.5f;
    const float margin   = RangeOfZone(set->m_hitZone).m_maxFudgeDist + halfStep;

    alignas(16) vec3 lower = set->m_space->m_lower;
    alignas(16) vec3 upper = set->m_space->m_upper;
    lower = { lower.x - margin, lower.y - margin, lower.z - margin, lower.w };
    upper = { upper.x + margin, upper.y + margin, upper.z + margin, upper.w };

    int32_t firstIndex = -1, lastIndex = -1;
    int count = path.FindInBox(&lower, &upper, &firstIndex, &lastIndex);
    int32_t last = lastIndex;
    if (count > kMaxSamples) {
        const int32_t wideFirst = firstIndex, wideLast = lastIndex;
        alignas(16) const vec3 innerLower = set->m_space->m_lower;
        alignas(16) const vec3 innerUpper = set->m_space->m_upper;
        count = path.FindInBox(&innerLower, &innerUpper, &firstIndex, &lastIndex);
        last  = lastIndex;
        if (count > kMaxSamples) {
            count = kMaxSamples;
        } else {
            const int32_t spare = firstIndex - lastIndex + kMaxSamples - 1;
            int32_t before = spare / 2;
            int32_t after  = spare - before;
            if (wideLast - lastIndex < after)
                after = wideLast - lastIndex;
            if (firstIndex - wideFirst < before)
                before = firstIndex - wideFirst;
            last  = lastIndex + after;
            count = last - (firstIndex - before) + 1;
        }
    }

    for (int i = 0; i < count; ++i)
        outSamples[count - 1 - i].CopyFrom(ring.At(path.m_first + last - i));
    return count;
}

/**
 * pcrSwingSolver::PlanWithSet @ 0x820D83C8 | size: 0x4CC
 *
 * With one ball sample the set is asked for a blend for that point, otherwise
 * for each step of the path, last one first.
 */
bool pcrSwingSolver::PlanWithSet(const pcrSwingSet* set, float strength, const vec3* toCreature,
                                 const vec3* /*creature*/, SwingPlan* plan) {
    plan->Clear();

    alignas(16) vec3 areaLower = {};
    alignas(16) vec3 areaUpper = {};
    GetPlayerArea(toCreature, &areaLower, &areaUpper);
    if (set->LeavesArea(&areaLower, &areaUpper))
        return false;

    alignas(16) gdBallPredictSample samples[kMaxSamples];
    for (gdBallPredictSample& sample : samples)
        sample.Clear();

    alignas(16) SwingPlan candidate;
    const int count = BallPath()->m_queue.m_ring.m_count > 1
        ? CollectSamples(set, samples, kMaxSamples)
        : pongBall_GetSample(this, samples);
    const float bounceTime = BallPath_TimeOfFirstBounced();

    const gdBallFudgeData* range = nullptr;
    const auto rangeAt = [&](float time) {
        range = &RangeOfZone(set->m_hitZone);
        const float distance = ClampToRange((time - bounceTime) * range->m_distPerSecond,
                                            range->m_minFudgeDist, range->m_maxFudgeDist);
        return distance * distance;
    };
    const auto isAcceptable = [&] {
        return (!set->m_bShortAndLow && !set->m_bForwardLunge)
            || SwingPlan_CanHitBall(&candidate);
    };

    bool found = false;
    float distanceSquared = -1.0f;
    if (count == 1) {
        alignas(16) vec3 position = samples[0].m_position;
        TransformPointInPlace(&position, toCreature);
        const float limit = rangeAt(samples[0].m_time);
        candidate.Clear();
        if (set->m_space->FindForPoint(&position, &candidate, &distanceSquared,
                                       &areaLower, &areaUpper, set->IsNotOverTable())) {
            FinishPlan(&candidate, set, &samples[0], strength, distanceSquared, limit);
            if (isAcceptable()) {
                plan->CopyFrom(candidate);
                found = true;
            }
        }
    } else if (count > 0) {
        alignas(16) vec3 position = samples[count - 1].m_position;
        TransformPointInPlace(&position, toCreature);
        vec3 next = position;
        for (int i = count - 2; i >= 0; --i) {
            distanceSquared = -1.0f;
            position = samples[i].m_position;
            TransformPointInPlace(&position, toCreature);
            const float limit = rangeAt(samples[i + 1].m_time);
            candidate.Clear();

            const bool avoidTable = set->IsNotOverTable();
            alignas(16) const vec3 step = { next.x - position.x, next.y - position.y,
                                            next.z - position.z, next.w - position.w };
            if (!set->m_space->FindForPath(&position, &step, &candidate, &distanceSquared,
                                           &areaLower, &areaUpper, avoidTable))
                continue;  // the original keeps the previous end of the step here

            FinishPlan(&candidate, set, &samples[i + 1], strength, distanceSquared, limit);
            if ((!plan->HasSnapshot() || candidate.IsBetterThan(plan)) && isAcceptable()) {
                plan->CopyFrom(candidate);
                found = true;
            }
            next = position;
        }
    }

    return found;
}

/**
 * pcrSwingSolver::FinishPlan @ 0x820D8898 | size: 0x2F8
 *
 * The contact is laid on the time of the sample; `strength` seconds before the
 * swing that this takes are left over. A plan whose locomotion is not ready is
 * laid again so that the blend out starts ten frames before the end.
 */
void pcrSwingSolver::FinishPlan(SwingPlan* plan, const pcrSwingSet* set, const gdBallPredictSample* sample,
                                float strength, float distanceSquared, float limit) const {
    const auto frameOf = [](float seconds) {
        return static_cast<int32_t>(__builtin_fmaf(seconds, kFrameRate, 1.0f));
    };
    const auto clipFrames = [&] { return frameOf(set->m_swings[0]->m_clip->m_duration); };
    const auto setTimes = [&](int32_t blendOutFrame) {
        const int16_t contactFrame = static_cast<int16_t>(set->m_contactFrame);
        const int32_t start = contactFrame - pcrSwingSet_GetContactToleranceFrames(set);
        plan->m_anticipationFrame = static_cast<int16_t>(set->m_anticipationFrame);
        plan->m_contactFrame = contactFrame;
        plan->m_blendOutFrame = static_cast<int16_t>(blendOutFrame);
        plan->m_blendEndFrame = static_cast<int16_t>(clipFrames() + set->m_blendEndFrameDelta - 1);
        plan->m_startDelay = strength;

        const float timeLeft = plan->m_snapshot.m_time - MatchTime();
        plan->m_timeUntilStart = -__builtin_fmaf(static_cast<float>(start), kFrameTime, -timeLeft) - strength;
    };

    plan->m_snapshot.CopyFrom(*sample);
    plan->m_contactPosition = sample->m_position;
    setTimes(static_cast<int32_t>(set->m_blendOutFrameDelta) + clipFrames() - 1);

    SwingPlan_UpdateInTime(plan, IsInputScoreLow(m_playerIndex) ? set->m_maxStartToContactTime
                                                                : set->m_farMaxStartToContactTime);
    plan->m_hitZone = static_cast<uint8_t>(set->m_hitZone);
    if (distanceSquared < limit)
        plan->m_flags |= SwingPlan::kNear;
    else
        plan->m_flags &= ~SwingPlan::kNear;
    plan->m_score = distanceSquared;

    if (SwingPlan_CanHitBall(plan) || set->m_entryPose == 1) {
        plan->m_entryPose = static_cast<uint8_t>(set->m_entryPose);
        return;
    }
    setTimes(frameOf(plan->m_clips.m_clips[0]->m_duration) - 10);
    plan->m_entryPose = 1;
}

/**
 * pcrSwingSolver::GetPlayerArea @ 0x820D8B90 | size: 0x174
 *
 * The corners change places if the matrix turns the first beyond the second.
 */
void pcrSwingSolver::GetPlayerArea(const vec3* toCreature, vec3* outLower, vec3* outUpper) const {
    *outLower = {};
    *outUpper = {};
    g_pGameData->GetPlayerArea(m_playerIndex, &outLower->x, &outUpper->x);

    for (vec3* point : { outLower, outUpper }) {
        const float x = point->x, y = point->y, z = point->z;
        const vec3* const m = toCreature;
        point->x = __builtin_fmaf(m[0].x, x, __builtin_fmaf(z, m[2].x, y * m[1].x)) + m[3].x;
        point->y = __builtin_fmaf(m[2].y, z, __builtin_fmaf(m[0].y, x, m[1].y * y)) + m[3].y;
        point->z = __builtin_fmaf(z, m[2].z, __builtin_fmaf(x, m[0].z, y * m[1].z)) + m[3].z;
    }
    if (outLower->x > outUpper->x || outLower->z > outUpper->z)
        std::swap(*outLower, *outUpper);
}

/** TransformPointInPlace @ 0x820D7DE0 | size: 0x84 */
vec3* TransformPointInPlace(vec3* point, const vec3* m) {
    const float x = point->x, y = point->y, z = point->z;
    point->x = __builtin_fmaf(m[0].x, x, __builtin_fmaf(m[1].x, y, m[2].x * z)) + m[3].x;
    point->y = __builtin_fmaf(m[2].y, z, __builtin_fmaf(m[0].y, x, m[1].y * y)) + m[3].y;
    point->z = __builtin_fmaf(m[2].z, z, __builtin_fmaf(m[0].z, x, m[1].z * y)) + m[3].z;
    return point;
}

/**
 * GetTargetMatrix @ 0x820D9730 | size: 0xB0
 *
 * Matrix at the target of the solver, turned half way round y unless its player stands on the side of positive z.
 */
void GetTargetMatrix(phMat44* matrix, const pcrSwingSolver& solver) {
    // Identity @ 0x825CB800
    *matrix = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};
    if (!g_pGameData->m_bFarSide[solver.m_playerIndex]) {
        ph_BuildRotationMatrixY(matrix, kPi);
    }
    matrix->row[3] = reinterpret_cast<const phVec4&>(solver.m_targetPosition);
}

/** pcrSwingSolver::Select @ 0x820D7F40 | size: 0x488 */
bool pcrSwingSolver::Select(const uint32_t* swingFlags, float strength,
                            bool fromITZ, bool fromSoft) {
    m_plan.Clear();

    alignas(16) vec3 creature[4];
    alignas(16) vec3 toCreature[4];
    GetTargetMatrix(reinterpret_cast<phMat44*>(creature), *this);
    Matrix_Invert(&toCreature[0].x, &creature[0].x);
    if (g_swingBallPath.m_frame != g_timeManager.m_frame)
        g_swingBallPath.Refresh(toCreature, m_playerIndex);

    bool found = false;
    const uint32_t ballFlags = BallFlags();
    if ((ballFlags & 0x1) && (ballFlags & 0x2)) {
        for (int i = 0; i < m_abortSets.GetCount() && !found; ++i)
            found = m_abortSets[i]->TryPlan(creature, &m_plan);
    } else {
        TableBox_Update(&creature[3]);

        for (int i = 0; i < m_sets.GetCount(); ++i) {
            if (!IsSetUsable(swingFlags, m_sets[i], fromITZ, fromSoft))
                continue;

            alignas(16) SwingPlan candidate;
            const bool planned = PlanWithSet(m_sets[i], strength, toCreature,
                                             creature, &candidate);
            const pcrSwingSet* set = m_sets[i];
            if (set->MatchesSpecialty(swingFlags))
                candidate.m_flags |= SwingPlan::kSpecialty;
            else
                candidate.m_flags &= ~SwingPlan::kSpecialty;

            if (planned) {
                if (SwingPlan_CanHitBall(&candidate))
                    g_categoryUsed[m_playerIndex][set->m_activationCategory] = 1;
                if (candidate.IsBetterThan(&m_plan)) {
                    m_plan.CopyFrom(candidate);
                    found = true;
                }
            }
        }

        const bool canReach = found
            && ((m_plan.m_flags & SwingPlan::kNear) || m_plan.m_timeUntilStart >= 0.0f);
        if (!canReach) {
            for (int i = 0; i < m_missSets.GetCount(); ++i) {
                const pcrSwingMissSet* misses = m_missSets[i];
                const int32_t player = m_playerIndex;
                bool planned = false;
                for (int k = 0; k < misses->m_misses.GetCount() && !planned; ++k)
                    planned = misses->m_misses[k]->TryPlan(creature, &m_plan, player);
                if (planned) {
                    found = true;
                    break;
                }
            }
        }
    }
    if (!found)
        return false;

    if (m_reservedAfterPlayerIndex && m_reservedStartPhaseFlag) {
        const float duration = m_plan.m_clips.m_clips[0]->m_duration;
        m_startPhase = duration > 0.0f
            ? static_cast<float>(m_plan.m_contactFrame) * kFrameTime / duration : 0.0f;
    }

    if (SwingPlan_CanHitBall(&m_plan)) {
        alignas(16) vec3 contact[4];
        SwingPlan_GetContactMatrix(contact, &m_plan);
        if (m_targetPosition.z < 0.0f) {
            ph_BuildRotationMatrixY(toCreature, kPi);
            toCreature[3] = {};
            Matrix_PostMultiply(contact, toCreature);
        }
        contact[3] = { contact[3].x + m_targetPosition.x, contact[3].y + m_targetPosition.y,
                       contact[3].z + m_targetPosition.z, contact[3].w + m_targetPosition.w };
        for (int row = 0; row < 4; ++row)
            m_plan.m_matrix[row] = contact[row];
    }
    return true;
}
