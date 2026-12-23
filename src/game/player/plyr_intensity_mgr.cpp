/**
 * plyr_intensity_mgr.cpp — How exciting the match is for each player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * DetectEvents turns the messages of the match into named events (0x4001 and
 * up), which come back through ApplyEvent and raise the intensities. Update
 * lets them sink again.
 */

#include "plyr_intensity_mgr.hpp"

#include "ai_player.hpp"
#include "pong_player_internal.hpp"

#include "rage/audio/aud_text_file.hpp"
#include "../match/match_score.hpp"
#include "../match/pong_context.hpp"

#include <cmath>
#include <cstdio>

using namespace pongGuest;

extern void* g_pCharDataMgr;                 // @ 0x8271A2E4  characters at +0x18
extern void* g_pCutScenePlayer;              // @ 0x8271A340  +0x08 set while a cut scene plays
extern "C" float g_audRealFrameTime;         // @ 0x825CAF0C  1/60
extern "C" uint32_t g_frameNumber;           // @ 0x825CAEE0  number of the frame
extern uint8_t lbl_825D2CB8[];               // @ 0x825D2CB8  type descriptor of rage::phInst
extern uint8_t lbl_825D2CD4[];               // @ 0x825D2CD4  type descriptor of pongBallInstance

extern "C" int Message_GetPlayerID(void* message, uint32_t reportError);                    // @ 0x8225E408 (was SinglesNetworkClient_GetPlayerID_E408)
extern int GetSlotCharacter(int slot);       // @ 0x821C9B70
extern bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume);  // @ 0x822E5908
// @ 0x82430978 — __RTDynamicCast, see net_io_dynamic_cast.cpp
extern void* g_pIntensityMgr;    // @ 0x8271A308
extern void* rage_DynamicCast(void* object, int sourceOffset, void* sourceType, void* targetType, int isReference);

namespace rage {
struct cmVec4;
float cmAngleBetween(const cmVec4& a, const cmVec4& b);  // @ 0x8223ABE0  unsigned
}

// ── Tuning, read from $/tune/intensity/intensity.tune ───────────────────

float g_replayThreshold      = 0.8f;   // @ 0x825C808C  "PointIntensityReplayThresh"
float g_cutsceneThreshold    = 0.25f;  // @ 0x825C8090  "PointIntensityCutsceneThresh"
float g_miniEmoteThreshold   = 0.5f;   // @ 0x825C8094  "MiniEmotePointIntensityThresh"
float g_maxPointIntensity    = 10.0f;  // @ 0x825C8098  "MaxPointIntensity"
float g_maxGameIntensity     = 10.0f;  // @ 0x825C809C  "MaxGameIntensity"
float g_maxMatchIntensity    = 7.0f;   // @ 0x825C80A0  "MaxMatchIntensity"
/** Upper ends of the five levels of GetPointLevel; the last is not read. */
float g_pointRanges[5] = {0.2f, 0.4f, 0.6f, 0.8f, 1.0f};  // @ 0x825C80A4  "PointIntensityRangeLow" ... "High"
float g_gameRanges[5]  = {0.2f, 0.4f, 0.6f, 0.8f, 1.0f};  // @ 0x825C80B8  "GameIntensityRangeLow" ... "High"
float g_midMatchIntensity    = 1.0f;   // @ 0x825C80CC  "MidMatchIntensity"
float g_endMatchIntensity    = 2.0f;   // @ 0x825C80D0  "EndMatchIntensity"
float g_biasMatchWeight      = 0.2f;   // @ 0x825C80D4  "PlayerBiasMatchWeight"
float g_biasRegionalWeight   = 0.4f;   // @ 0x825C80D8  "PlayerBiasRegionalWeight"
float g_biasRelationshipWeight = 0.4f; // @ 0x825C80DC  "PlayerBiasRelationshipWeight"
float g_lobHeight            = 2.0f;   // @ 0x825C80E0  "LobHeightMeters"
int32_t g_deepRallyStart     = 20;     // @ 0x825C80E4  "DeepRallyStartingThreshold"
int32_t g_deepRallyIncrement = 5;      // @ 0x825C80E8  "DeepRallyThresholdIncrement"
float g_deepRallySeconds     = 25.0f;  // @ 0x825C80EC  "DeepRallyTimerSeconds"
float g_deepRallyDescentTime = 3.0f;   // @ 0x825C80F0  "DeepRallyDescentTime"
float g_deepFocusDescentTime = 3.0f;   // @ 0x825C80F4  "DeepFocusDescentTime"
int32_t g_rallyMusicStart    = 10;     // @ 0x825C80F8  "RallyMusicStartThreshold"
float g_startMatchIntensity  = 0.0f;   // @ 0x82606434  "StartMatchIntensity"

uint32_t g_lastMissedSwingFrame = 0;   // @ 0x8271A3A0
uint32_t g_lastBallHitPlayerFrame = 0; // @ 0x8271A3A4

namespace {

constexpr int kToAll = 0x80;
constexpr int kNow = 0x40;

/** Messages of the match that this file reads. The names say what is done with them here. */
enum MatchMessage : int {
    MESSAGE_BOUNCE_SIDE_0   = 0x001,
    MESSAGE_BOUNCE_SIDE_1   = 0x002,
    MESSAGE_HIT_PLAYER_0    = 0x003,
    MESSAGE_HIT_PLAYER_1    = 0x004,
    MESSAGE_NET_TOUCHED     = 0x007,
    MESSAGE_BALL_ON_BODY_A  = 0x008,
    MESSAGE_BALL_ON_BODY_B  = 0x009,
    MESSAGE_BALL_APEX       = 0x00B,
    MESSAGE_SWING_MISSED    = 0x00E,
    MESSAGE_POINT_ABORTED_A = 0x80B,
    MESSAGE_POINT_ABORTED_B = 0x80C,
    MESSAGE_POINT_START     = 0x820,
    MESSAGE_SERVE_LET       = 0x823,
    MESSAGE_SERVE_FAULT     = 0x824,
    MESSAGE_ACE             = 0x826,
    MESSAGE_OUT_PLAYER_0    = 0x827,
    MESSAGE_OUT_PLAYER_1    = 0x828,
    MESSAGE_NET_PLAYER_0    = 0x829,
    MESSAGE_NET_PLAYER_1    = 0x82A,
    MESSAGE_POINT_PLAYER_0  = 0x82D,
    MESSAGE_POINT_PLAYER_1  = 0x82E,
    MESSAGE_GAME_OVER       = 0x831,
    MESSAGE_DEUCE           = 0x832,
    MESSAGE_GAME_POINT_PLAYER_0 = 0x833,
    MESSAGE_GAME_POINT_PLAYER_1 = 0x834,
    MESSAGE_GAME_PLAYER_0   = 0x835,
    MESSAGE_GAME_PLAYER_1   = 0x836,
    MESSAGE_MATCH_START     = 0x840,
    MESSAGE_GAME_START      = 0x841,
    MESSAGE_RALLY_COUNT     = 0x846,
    MESSAGE_SWING_STARTED   = 0x1008,
};

void PostEvent(pongMatchEvent event, int targets) {
    PostGameMessage(event, targets, 0, nullptr);
}

const plyrIntensityFactors& Factors(const plyrIntensityMgr* manager, int32_t player) {
    return *GuestPtr<plyrIntensityFactors>(manager->m_pFactors[player]);
}

pongPlayer* PlayerOfSlot(int32_t slot) {
    const int32_t player = FieldAt<int32_t>(g_pPlayerMgr, 0x84 + 4 * slot);
    return ReadGuestPtr<pongPlayer>(g_pPlayerMgr, 0x74 + 4 * player);
}

/** Matrix of the ball. */
const vec3* GetBallMatrix() {
    void* const object = ReadGuestPtr<void>(GuestPtr<void>(g_gameBallStatePtr), 0);
    void* const ball = rage_DynamicCast(object, 0, lbl_825D2CB8, lbl_825D2CD4, 0);
    return CallVirtual<const vec3*>(ball, 2);
}

bool IsLunge(int32_t hitZone) {
    return hitZone == 2 || hitZone == 10;
}
bool IsFarLunge(int32_t hitZone) {
    return hitZone == 3 || hitZone == 11;
}

/** Whether more than `seconds` have passed since a frame. */
bool HasPassed(uint32_t sinceFrame, float seconds) {
    const uint32_t frames = g_frameNumber - sinceFrame;
    return static_cast<float>(static_cast<int64_t>(frames)) > seconds / g_audRealFrameTime;
}

int32_t FindLevel(float share, const float (&ranges)[5]) {
    for (int32_t level = 0; level < 4; ++level) {
        if (share < ranges[level])
            return level;
    }
    return 4;
}

}  // namespace

// ── State ────────────────────────────────────────────────────────────────

/** plyrIntensityMgr::Create @ 0x822BF8E8 | size: 0xC8 (was xe_F8E8) */
void plyrIntensityMgr::Create() {
    plyrIntensityMgr* const mgr = new plyrIntensityMgr();       // the original leaves the other fields to Reset
    mgr->m_vtable = 0x820592D4;
    mgr->m_rallyIntensityThreshold = 0.8f;
    mgr->m_emotePointFactor = 0.3f;
    mgr->m_emoteGameFactor = 0.5f;
    mgr->m_emoteMatchFactor = 0.2f;
    mgr->m_rallyPointFactor = 0.3f;
    mgr->m_rallyGameFactor = 0.5f;
    mgr->m_rallyMatchFactor = 0.2f;
    g_pIntensityMgr = mgr;
}

/** plyrIntensityMgr::Reset @ 0x82199F28 | size: 0x148 (was util_9F28) */
void plyrIntensityMgr::Reset() {
    void* const players = g_pPlayerMgr;
    const uint32_t* const characters = ReadGuestPtr<uint32_t>(g_pCharDataMgr, 0x18);
    for (int32_t i = 0; i < 2; ++i) {
        m_pointIntensity[i] = 0.0f;
        m_lastPointIntensity[i] = 0.0f;
        m_previousPointIntensity[i] = 0.0f;
        m_gameIntensity[i] = 0.0f;

        int32_t character = 0;
        if (players)
            character = GetSlotCharacter(i);
        else
            nop_8240E6D0("PLAYERMANAGER does not exist yet, there is no loaded character!");
        m_pFactors[i] = FieldAt<uint32_t>(GuestPtr<void>(characters[character]), 0x40);
        m_pointDecayTime[i] = Factors(this, i).m_pointIntDecTime;
        m_gameDecayTime[i] = Factors(this, i).m_gameIntDecTime;
        m_emotion[i] = 0.0f;
        m_rallyEmotion[i] = 0.0f;
    }

    m_matchIntensity = 0.0f;
    m_deepFocus = 0.0f;
    m_deepRally = 0.0f;
    m_lastDeepRally = 0.0f;
    m_deepRallyTime = 0.0f;
    m_lastBounceSide = -1;
    m_lastSwingPlayer = -1;
    m_lastHitPlayer = -1;
    m_canDoubleBounce = 1;
    m_hasHitEdge = 0;
    m_hasExtremeAngle = 0;
    m_hasFocusShot = 0;
    m_hasSoftShot = 0;
    m_hasSlamShot = 0;
    m_hasHitNet = 0;
    m_isDecaying = 0;
    m_wasReplayShown = 0;
    m_wasCutsceneShown = 0;
    m_wasMiniEmoteShown = 0;
    m_unk67 = 0;
    m_isShowForced = 0;
    m_rallyCount = 0;
    m_longestRally = 0;
    m_totalRallyCount = 0;
    m_pointCount = 0;
    m_deepRallyCount = g_deepRallyStart;
    m_isDeepRallyFalling = 0;
    m_hasDeepRallyFallen = 0;
    m_gameNumber = 0;
    m_isGameOver = 0;
    m_isPointRunning = 0;
}

/**
 * plyrIntensityMgr::Update @ 0x8219A070 | size: 0x2B8 (was pg_A070_h)
 *
 * Lets the intensities of the point and the game sink in steps while a point
 * runs, and moves the two values of a deep rally. Not during a pause, a replay
 * or a cut scene.
 */
void plyrIntensityMgr::Update() {
    if (MatchSlots()->m_trainingType > 0 || FieldAt<uint8_t>(g_pShell, 0x240))
        return;

    if (FieldAt<uint32_t>(GuestPtr<void>(g_pReplayMgr), 0x68CF0) == 0 && !FieldAt<uint8_t>(g_pCutScenePlayer, 0x08) &&
        m_isDecaying) {
        const float step = g_cm_frameTime;
        for (int32_t i = 0; i < 2; ++i) {
            m_pointDecayTime[i] -= step;
            m_gameDecayTime[i] -= step;
            if (m_pointDecayTime[i] <= 0.0f) {
                m_pointIntensity[i] -= Factors(this, i).m_pointIntDecAmount;
                m_pointDecayTime[i] = Factors(this, i).m_pointIntDecTime;
            }
            if (m_gameDecayTime[i] <= 0.0f) {
                m_gameIntensity[i] -= Factors(this, i).m_gameIntDecAmount;
                m_gameDecayTime[i] = Factors(this, i).m_gameIntDecTime;
            }
        }
    }

    if (!m_isDeepRallyFalling && m_rallyCount >= m_deepRallyCount) {
        m_deepRallyTime += g_audRealFrameTime;
        if (m_deepRallyTime > g_deepRallySeconds) {
            PostEvent(EVENT_DEEP_RALLY_BEGIN_DESCENT, kToAll);
            m_deepRallyTime = 0.0f;
            m_isDeepRallyFalling = 1;
            m_deepRallyCount += g_deepRallyIncrement;
        }
    }
    if (m_isDeepRallyFalling) {
        Float_Approach(&m_deepRally, 1.0f, 1.0f / g_deepRallyDescentTime, g_audRealFrameTime);
        if (m_deepRally >= 1.0f && !m_hasDeepRallyFallen) {
            PostEvent(EVENT_DEEP_RALLY_END_DESCENT, kToAll);
            m_hasDeepRallyFallen = 1;
        }
    }

    // Both players have reached the third step of their meters.
    gdGameData* const slots = MatchSlots();
    if (slots->m_unkAC[0][2].m_isSet && slots->m_unkAC[1][2].m_isSet)
        Float_Approach(&m_deepFocus, 1.0f, 1.0f / g_deepFocusDescentTime, g_audRealFrameTime);
    else
        Float_Approach(&m_deepFocus, 0.0f, 10.0f, g_audRealFrameTime);     // @ 0x825C8A50
}

/** Intensity of the point for both players together, within the maximum. */
float plyrIntensityMgr::GetTotalPointIntensity() const {
    return ClampToRange(m_pointIntensity[0] + m_pointIntensity[1], 0.0f, g_maxPointIntensity);
}

/** plyrIntensityMgr::GetPointLevel @ 0x8219A328 | size: 0x88. 0 to 4. */
int32_t plyrIntensityMgr::GetPointLevel() const {
    return FindLevel(GetTotalPointIntensity() / g_maxPointIntensity, g_pointRanges);
}

/** plyrIntensityMgr::GetGameLevel @ 0x8219A3B0 | size: 0x98. 0 to 4. */
int32_t plyrIntensityMgr::GetGameLevel() const {
    const float average = (m_gameIntensity[1] + m_gameIntensity[0]) * 0.5f;
    return FindLevel(ClampToRange(average, 0.0f, g_maxGameIntensity) / g_maxGameIntensity, g_gameRanges);
}

/**
 * plyrIntensityMgr::GetMatchProgress @ 0x8219A448 | size: 0xC0
 *
 * How much of the match has been played, in half games out of the most there
 * can be.
 */
float plyrIntensityMgr::GetMatchProgress() const {
    const gdGameData* const slots = MatchSlots();
    if (slots->m_bTimedPoints)
        return ClampToRange(slots->m_logicTime / slots->m_timeLimit, 0.0f, 1.0f);

    const int32_t mostHalfGames = slots->m_gamesSetting == 0 ? 2 : slots->m_gamesSetting == 1 ? 6 : 10;
    int32_t halfGames = 0;
    if (m_gameNumber != 0)
        halfGames = m_gameNumber * 2 - (m_isGameOver == 0 ? 1 : 0);
    return static_cast<float>(static_cast<int64_t>(halfGames)) / static_cast<float>(static_cast<int64_t>(mostHalfGames));
}

// ── From messages to events ──────────────────────────────────────────────

/** plyrIntensityMgr::HandleMessage [1] @ 0x8219C528 | size: 0x88 (was atSingleton_rtti_92D4_1) */
void plyrIntensityMgr::HandleMessage(const pongMessage* message) {
    if (MatchSlots()->m_trainingType > 0 || FieldAt<uint8_t>(g_pShell, 0x240))
        return;
    DetectEvents(message);
    ApplyEvent(message);
}

void plyrIntensityMgr::HandlePointStart() {
    for (int32_t i = 0; i < 2; ++i) {
        m_lastPointIntensity[i] = m_pointIntensity[i];
        m_pointIntensity[i] = 0.0f;
        m_previousPointIntensity[i] = 0.0f;
        m_emotion[i] = 0.0f;
        m_rallyEmotion[i] = 0.0f;
    }
    m_lastBounceSide = -1;
    m_canDoubleBounce = 1;
    m_hasHitEdge = 0;
    m_hasExtremeAngle = 0;
    m_hasFocusShot = 0;
    m_hasSoftShot = 0;
    m_hasSlamShot = 0;
    m_hasHitNet = 0;
    m_isDecaying = 1;
    m_wasReplayShown = 0;
    m_wasCutsceneShown = 0;
    m_wasMiniEmoteShown = 0;
    m_isShowForced = 0;
    m_unk67 = 0;
    m_isPointRunning = 1;
}

/** The later the game in the match, the higher the intensity it starts with. */
void plyrIntensityMgr::HandleGameStart() {
    const MatchScore* const score = static_cast<const MatchScore*>(g_pMatchData);
    const gdGameData* const slots = MatchSlots();
    m_isGameOver = 0;
    m_gameNumber = score->m_games[1] + score->m_games[0] + 1;
    const uint32_t game = static_cast<uint32_t>(m_gameNumber);

    if (slots->m_bTimedPoints || slots->m_gamesSetting == 2) {
        if (game <= 2)
            m_matchIntensity += g_startMatchIntensity;
        else if (game <= 4)
            m_matchIntensity += g_midMatchIntensity;
        else
            m_matchIntensity += g_endMatchIntensity;
    } else if (slots->m_gamesSetting == 1 && game <= 3) {
        if (game <= 1)
            m_matchIntensity += g_startMatchIntensity;
        else if (game == 2)
            m_matchIntensity += g_midMatchIntensity;
        else
            m_matchIntensity += g_endMatchIntensity;
    }
    m_gameIntensity[0] = m_matchIntensity;
    m_gameIntensity[1] = m_matchIntensity;
}

void plyrIntensityMgr::HandleRallyCount(int32_t count) {
    m_rallyCount = count;
    if (count > m_longestRally)
        m_longestRally = count;
    if (count == m_deepRallyCount)
        PostEvent(EVENT_DEEP_RALLY_THRESHOLD_REACHED, kToAll);
    if (count == g_rallyMusicStart)
        PostEvent(EVENT_RALLY_MUSIC_THRESHOLD_REACHED, kNow);

    const plyrIntensityFactors& factors = Factors(this, m_lastBounceSide < 0 ? 0 : m_lastBounceSide);
    const float hits = static_cast<float>(static_cast<int64_t>(count));
    if (hits == factors.m_rallyThreshCount)
        PostEvent(EVENT_RALLY_THRESHOLD, kToAll);
    else if (hits > factors.m_rallyThreshCount && count % static_cast<int32_t>(factors.m_rallyOffsetCount) == 0)
        PostEvent(EVENT_RALLY_OFFSET, kToAll);
}

/** The ball bounced on one half of the table. */
void plyrIntensityMgr::HandleBounce(int32_t side) {
    const vec3& ball = GetBallMatrix()[3];
    const float distance = Factors(this, side).m_edgeOfTableDist;
    const float toEnd  = TableDims()->m_extentZ * 0.5f - std::fabs(ball.z);
    const float toSide = TableDims()->m_extentX * 0.5f - std::fabs(ball.x);
    if (toEnd <= distance) {
        PostEvent(EVENT_END_OF_TABLE, kToAll);
        PostEvent(EVENT_END_OF_TABLE_GRAZE, kToAll);
        m_hasHitEdge = 1;
    } else if (toSide <= distance) {
        PostEvent(EVENT_SIDE_OF_TABLE, kToAll);
        PostEvent(EVENT_SIDE_OF_TABLE_GRAZE, kToAll);
        m_hasHitEdge = 1;
    }

    const int32_t other = side == 0 ? 1 : 0;
    if (m_lastBounceSide == side && m_canDoubleBounce) {
        const uint8_t target = SlotMask(static_cast<uint32_t>(other));
        m_canDoubleBounce = 0;
        PostEvent(EVENT_DOUBLE_BOUNCE, target);
        // As in the original the target is negated here, so no player gets these two.
        if (m_hasFocusShot) {
            m_hasFocusShot = 0;
            PostEvent(EVENT_FOCUS_SHOT_MISSED, !target);
        }
        if (m_hasSoftShot) {
            m_hasSoftShot = 0;
            PostEvent(EVENT_SOFT_SHOT_MISSED, !target);
        }
        return;
    }

    if (m_canDoubleBounce)
        m_lastBounceSide = side;
    const uint8_t target = SlotMask(static_cast<uint32_t>(other));
    if (m_hasFocusShot) {
        m_hasFocusShot = 0;
        PostEvent(EVENT_FOCUS_SHOT_LANDED, target);
    }
    if (m_hasSoftShot) {
        m_hasSoftShot = 0;
        PostEvent(EVENT_SOFT_SHOT_LANDED, target);
    }
    if (m_hasSlamShot) {
        m_hasSlamShot = 0;
        PostEvent(EVENT_SLAM_SHOT_LANDED, target);
    }
}

/** A player hit the ball. */
void plyrIntensityMgr::HandleHit(int32_t player) {
    const uint8_t target = SlotMask(static_cast<uint32_t>(player));
    m_lastHitPlayer = player;

    const pongBallHitData* const shot = ShotEntry(player);
    if (shot->m_swingType == 3) {
        m_hasSoftShot = 1;
        PostEvent(EVENT_SOFT_SHOT, target);
    } else if (shot->m_hitZone == 4 || shot->m_hitZone == 12) {
        PostEvent(EVENT_SLAM_SHOT, target);
    }

    if (ShotEntry(PlayerOfSlot(player)->m_inputSlotIdx)->m_swingType >= 8) {
        m_hasFocusShot = 1;
        PostEvent(EVENT_FOCUS_SHOT, target);
    }
    const int32_t hitZone = ShotEntry(PlayerOfSlot(player)->m_inputSlotIdx)->m_hitZone;
    if (IsLunge(hitZone))
        PostEvent(EVENT_LUNGE_SHOT_HIT, target);
    else if (IsFarLunge(hitZone))
        PostEvent(EVENT_FAR_LUNGE_SHOT_HIT, target);

    void* const ball = rage_DynamicCast(ReadGuestPtr<void>(GuestPtr<void>(g_gameBallStatePtr), 0), 0,
                                        lbl_825D2CB8, lbl_825D2CD4, 0);
    if (m_hasHitNet) {
        m_hasHitNet = 0;
        PostEvent(EVENT_HIT_NET_RET, target);
    }
    if (m_hasHitEdge) {
        m_hasHitEdge = 0;
        PostEvent(EVENT_EDGE_OF_TABLE_RET, target);
    }
    if (m_hasExtremeAngle) {
        m_hasExtremeAngle = 0;
        PostEvent(EVENT_EXTREME_ANGLE_RET, target);
    }

    const plyrIntensityFactors& factors = Factors(this, player);
    const float farDistance = factors.m_farShotDist * factors.m_farShotDist;
    const vec3& position = CallVirtual<const vec3*>(ball, 2)[3];
    if (farDistance <= position.x * position.x + position.y * position.y + position.z * position.z)
        PostEvent(EVENT_FAR_SHOT, target);

    alignas(16) vec3 across;  // the fourth component is not set
    across.x = 1.0f;
    across.y = 0.0f;
    across.z = 0.0f;
    const float angle = rage::cmAngleBetween(reinterpret_cast<const rage::cmVec4&>(across),
                                           reinterpret_cast<const rage::cmVec4&>(CallVirtual<const vec3*>(ball, 2)[3]));
    if (angle * 57.2957764f <= Factors(this, player).m_extremeAngleDegrees) {
        PostEvent(EVENT_EXTREME_ANGLE, target);
        m_hasExtremeAngle = 1;
    }
}

/** Reported at most once in two seconds. */
void plyrIntensityMgr::HandleMissedSwing(int32_t player) {
    const pongPlayer* const object = PlayerOfSlot(player);
    if (!object || m_lastSwingPlayer != player)
        return;
    const int32_t hitZone = ShotEntry(object->m_inputSlotIdx)->m_hitZone;
    pongMatchEvent event = EVENT_WHIFFER;
    if (IsLunge(hitZone))
        event = EVENT_LUNGE_SHOT_MISS;
    else if (IsFarLunge(hitZone))
        event = EVENT_FAR_LUNGE_SHOT_MISS;
    PostEvent(event, SlotMask(static_cast<uint32_t>(player)));
}

void plyrIntensityMgr::HandlePointScored(int32_t winner) {
    m_lastDeepRally = m_deepRally;
    if (m_deepRally > 0.001f)
        PostEvent(EVENT_DEEP_RALLY_END, kToAll);
    m_totalRallyCount += m_rallyCount;
    ++m_pointCount;
    m_deepRally = 0.0f;
    m_deepRallyTime = 0.0f;
    m_isDeepRallyFalling = 0;
    m_hasDeepRallyFallen = 0;
    m_rallyCount = 0;

    const uint8_t target = SlotMask(static_cast<uint32_t>(winner));
    PostEvent(EVENT_POINT_SCORED, target);
    if (m_hasHitNet) {
        m_hasHitNet = 0;
        PostEvent(EVENT_HIT_NET_NO_RET, kToAll);
    }
    // As in the original the target is negated here, so no player gets these two.
    if (m_hasExtremeAngle) {
        m_hasExtremeAngle = 0;
        PostEvent(EVENT_EXTREME_ANGLE_MISS, !target);
    }
    if (m_hasHitEdge) {
        m_hasHitEdge = 0;
        PostEvent(EVENT_EDGE_OF_TABLE_MISS, !target);
    }

    m_isDecaying = 0;
    m_unk67 = 0;
    m_pointDecayTime[0] = Factors(this, 0).m_pointIntDecTime;
    m_pointDecayTime[1] = Factors(this, 1).m_pointIntDecTime;
    m_isPointRunning = 0;
}

/**
 * plyrIntensityMgr::DetectEvents @ 0x8219A508 | size: 0x133C (was SinglesNetworkClient_A508_h)
 *
 * Posts the match events that follow from a message of the match.
 */
void plyrIntensityMgr::DetectEvents(const pongMessage* message) {
    void* const sender = const_cast<pongMessage*>(message);
    const int id = message->m_id;
    switch (id) {
    case MESSAGE_SWING_STARTED:
        m_lastSwingPlayer = Message_GetPlayerID(sender, 1);
        break;
    case MESSAGE_POINT_START:
        HandlePointStart();
        break;
    case MESSAGE_POINT_ABORTED_A:
    case MESSAGE_POINT_ABORTED_B:
        m_isPointRunning = 0;
        m_deepFocus = 0.0f;
        m_deepRally = 0.0f;
        break;
    case MESSAGE_MATCH_START:
        Reset();
        break;
    case MESSAGE_GAME_START:
        HandleGameStart();
        break;
    case MESSAGE_GAME_OVER:
        m_isGameOver = 1;
        break;

    case MESSAGE_ACE:
        PostEvent(EVENT_SERVICE_ACE, SlotMask(static_cast<uint32_t>(Message_GetPlayerID(sender, 1))));
        break;
    case MESSAGE_NET_PLAYER_0:
    case MESSAGE_NET_PLAYER_1:
        PostEvent(EVENT_RETURN_NET, id == MESSAGE_NET_PLAYER_0 ? 1 : 2);
        break;
    case MESSAGE_OUT_PLAYER_0:
    case MESSAGE_OUT_PLAYER_1: {
        const int target = id == MESSAGE_OUT_PLAYER_0 ? 1 : 2;
        PostEvent(EVENT_RETURN_OUT, target);
        if (m_hasFocusShot) {
            m_hasFocusShot = 0;
            PostEvent(EVENT_FOCUS_SHOT_MISSED, target);
        }
        if (m_hasSoftShot) {
            m_hasSoftShot = 0;
            PostEvent(EVENT_SOFT_SHOT_MISSED, target);
        }
        if (m_hasSlamShot) {
            m_hasSlamShot = 0;
            PostEvent(EVENT_SLAM_SHOT_MISSED, target);
        }
        break;
    }
    case MESSAGE_POINT_PLAYER_0:
    case MESSAGE_POINT_PLAYER_1:
        HandlePointScored(id == MESSAGE_POINT_PLAYER_0 ? 0 : 1);
        break;
    case MESSAGE_GAME_PLAYER_0:
    case MESSAGE_GAME_PLAYER_1:
        m_isDecaying = 0;
        m_unk67 = 0;
        m_gameDecayTime[0] = Factors(this, 0).m_gameIntDecTime;
        m_gameDecayTime[1] = Factors(this, 1).m_gameIntDecTime;
        m_isShowForced = 1;
        break;
    case MESSAGE_GAME_POINT_PLAYER_0:
    case MESSAGE_GAME_POINT_PLAYER_1: {
        PostEvent(EVENT_GAME_POINT, id == MESSAGE_GAME_POINT_PLAYER_0 ? 1 : 2);
        const MatchScore* const score = static_cast<const MatchScore*>(g_pMatchData);
        const int32_t pointsToWin = MatchSlots()->m_pointsToWin;
        if (score->m_points[0] >= pointsToWin && score->m_points[1] >= pointsToWin)
            m_isShowForced = 1;
        break;
    }
    case MESSAGE_DEUCE:
        PostEvent(EVENT_DEUCE, kToAll);
        break;
    case MESSAGE_SERVE_LET: {
        m_isDecaying = 0;
        m_unk67 = 1;
        const int server = Message_GetPlayerID(sender, 1);
        PostEvent(EVENT_SERVE_LET, server == 0 ? 2 : 1);
        m_isPointRunning = 0;
        break;
    }
    case MESSAGE_SERVE_FAULT:
        PostEvent(EVENT_SERVE_FAULT, kToAll);
        break;

    case MESSAGE_BALL_APEX:
        if (m_rallyCount > 0 && m_isPointRunning && GetBallMatrix()[3].y >= g_lobHeight)
            PostEvent(EVENT_LOB_APEX, kToAll);
        break;
    case MESSAGE_NET_TOUCHED:
        m_hasHitNet = 1;
        break;
    case MESSAGE_HIT_PLAYER_0:
    case MESSAGE_HIT_PLAYER_1:
        HandleHit(id == MESSAGE_HIT_PLAYER_0 ? 0 : 1);
        break;
    case MESSAGE_BOUNCE_SIDE_0:
        HandleBounce(0);
        break;
    case MESSAGE_BOUNCE_SIDE_1:
        if (m_isPointRunning)
            HandleBounce(1);
        break;
    case MESSAGE_RALLY_COUNT: {
        int32_t count = 0;
        Message_ReadArguments(message, "i", &count);
        HandleRallyCount(count);
        break;
    }
    case MESSAGE_SWING_MISSED:
        if (HasPassed(g_lastMissedSwingFrame, 2.0f))
            HandleMissedSwing(Message_GetPlayerID(sender, 1));
        g_lastMissedSwingFrame = g_frameNumber;
        break;
    case MESSAGE_BALL_ON_BODY_A:
    case MESSAGE_BALL_ON_BODY_B:
        if (HasPassed(g_lastBallHitPlayerFrame, 3.0f))  // @ 0x825C2EA0
            PostEvent(EVENT_BALL_HIT_PLAYER, kToAll);
        g_lastBallHitPlayerFrame = g_frameNumber;
        break;
    default:
        break;
    }
}

// ── From events to intensities ───────────────────────────────────────────

/** Adds one of the factors to a player's intensity for the point. */
void plyrIntensityMgr::Raise(int32_t player, float plyrIntensityFactors::*factor) {
    m_previousPointIntensity[player] = m_pointIntensity[player];
    m_pointIntensity[player] += Factors(this, player).*factor;
    pongPlayer_UpdateTiredness(PlayerOfSlot(player), false);
}

void plyrIntensityMgr::RaiseBoth(float plyrIntensityFactors::*factor) {
    m_previousPointIntensity[0] = m_pointIntensity[0];
    m_previousPointIntensity[1] = m_pointIntensity[1];
    m_pointIntensity[0] += Factors(this, 0).*factor;
    m_pointIntensity[1] += Factors(this, 1).*factor;
    pongPlayer_UpdateTiredness(PlayerOfSlot(0), false);
    pongPlayer_UpdateTiredness(PlayerOfSlot(1), false);
}

/** After a point: an exciting one raises the intensity of the game, a dull one lowers it. */
void plyrIntensityMgr::UpdateGameIntensities() {
    const MatchScore* const score = static_cast<const MatchScore*>(g_pMatchData);
    const gdGameData* const slots = MatchSlots();
    for (int32_t i = 0; i < 2; ++i) {
        const plyrIntensityFactors& factors = Factors(this, i);
        const float share = 1.0f / g_maxPointIntensity * GetTotalPointIntensity();
        if (share >= factors.m_npiMinInc)
            m_gameIntensity[i] += factors.m_npiMinIncVal;
        else if (share <= factors.m_npiMaxDec)
            m_gameIntensity[i] += factors.m_npiMaxDecVal;

        const int32_t points = score->m_points[1] + score->m_points[0];
        if (points == 1) {
            m_lastPointIntensity[0] = m_pointIntensity[0];
            m_lastPointIntensity[1] = m_pointIntensity[1];
        }

        // Some totals count more; which ones depends on the length of the game.
        bool isSpecial;
        if (slots->m_bTimedPoints || slots->m_pointsSetting == 0)
            isSpecial = points == 2 || points == 3 || points == 4;
        else if (slots->m_pointsSetting == 1)
            isSpecial = points == 3 || points == 5 || points == 6;
        else if (slots->m_pointsSetting == 2)
            isSpecial = points == 5 || points == 8 || points == 10;
        else
            isSpecial = slots->m_pointsSetting == 3 && (points == 8 || points == 14 || points == 19);
        if (isSpecial)
            m_gameIntensity[i] += 2.0f;
    }
}

/**
 * plyrIntensityMgr::ApplyEvent @ 0x8219B848 | size: 0xCE0 (was atSingleton_B848)
 *
 * Raises the intensities by what an event is worth to each player, then asks
 * for a replay, a cut scene or an emote when a player's intensity is high
 * enough for it. Each of the three is asked for once per point.
 */
void plyrIntensityMgr::ApplyEvent(const pongMessage* event) {
    void* const sender = const_cast<pongMessage*>(event);
    const auto player = [sender] { return Message_GetPlayerID(sender, 1); };
    switch (event->m_id) {
    case EVENT_SERVICE_ACE:       Raise(player(), &plyrIntensityFactors::m_aceServe); break;
    case EVENT_RETURN_NET:        Raise(player(), &plyrIntensityFactors::m_hitNetNoPlay); break;
    case EVENT_POINT_SCORED: {
        const int32_t winner = player();
        m_previousPointIntensity[winner] = m_pointIntensity[winner];
        m_pointIntensity[winner] += Factors(this, winner).m_pointWin;
        UpdateGameIntensities();
        UpdateEmotion(winner);
        UpdateRallyEmotion(winner);
        pongPlayer_UpdateTiredness(PlayerOfSlot(winner), false);
        break;
    }
    case EVENT_GAME_POINT:        Raise(player(), &plyrIntensityFactors::m_gamePoint); break;
    case EVENT_DEUCE:             RaiseBoth(&plyrIntensityFactors::m_deuce); break;
    case EVENT_SERVE_LET:         Raise(player(), &plyrIntensityFactors::m_serviceNet); break;
    case EVENT_FOCUS_SHOT:        Raise(player(), &plyrIntensityFactors::m_focusShotSucc); break;
    case EVENT_FAR_LUNGE_SHOT_HIT: Raise(player(), &plyrIntensityFactors::m_lungeRet); break;
    case EVENT_FAR_SHOT:          Raise(player(), &plyrIntensityFactors::m_farShot); break;
    case EVENT_EXTREME_ANGLE:     Raise(player(), &plyrIntensityFactors::m_extremeAngleShot); break;
    case EVENT_END_OF_TABLE:
    case EVENT_SIDE_OF_TABLE:     RaiseBoth(&plyrIntensityFactors::m_edgeOfTable); break;
    case EVENT_DOUBLE_BOUNCE:     Raise(player(), &plyrIntensityFactors::m_doubleBounce); break;
    case EVENT_RALLY_THRESHOLD:   RaiseBoth(&plyrIntensityFactors::m_rallyThresh); break;
    case EVENT_RALLY_OFFSET:      RaiseBoth(&plyrIntensityFactors::m_rallyOffset); break;
    case EVENT_EDGE_OF_TABLE_RET: Raise(player(), &plyrIntensityFactors::m_edgeOfTableRet); break;
    case EVENT_EXTREME_ANGLE_RET: Raise(player(), &plyrIntensityFactors::m_extremeAngleRet); break;
    case EVENT_HIT_NET_RET:       RaiseBoth(&plyrIntensityFactors::m_hitNetRet); break;
    case EVENT_HIT_NET_NO_RET:    RaiseBoth(&plyrIntensityFactors::m_hitNetNoRet); break;
    case EVENT_SLAM_SHOT:         Raise(player(), &plyrIntensityFactors::m_slamShot); break;
    default: break;
    }

    const float scale = 1.0f / g_maxPointIntensity;
    const float first = scale * ClampToRange(m_pointIntensity[0], 0.0f, g_maxPointIntensity);
    const float second = scale * ClampToRange(m_pointIntensity[1], 0.0f, g_maxPointIntensity);

    const auto request = [&](float threshold, uint8_t& wasShown, uint8_t& isDue, pongMatchEvent show) {
        if (!(first >= threshold) && !(second >= threshold) && !m_isShowForced) {
            isDue = 0;
            return;
        }
        if (!wasShown) {
            isDue = 1;
            PostEvent(show, kToAll);
        }
        wasShown = 1;
    };
    request(g_replayThreshold, m_wasReplayShown, m_isReplayDue, EVENT_SHOW_REPLAY);
    request(g_cutsceneThreshold, m_wasCutsceneShown, m_isCutsceneDue, EVENT_SHOW_CUTSCENE);
    request(g_miniEmoteThreshold, m_wasMiniEmoteShown, m_isMiniEmoteDue, EVENT_SHOW_MINI_EMOTE);
}

namespace {

/** Weighted sum of the three intensities of a player, each as a share of its maximum. */
float WeighIntensities(const plyrIntensityMgr* manager, int32_t player, float pointFactor, float gameFactor,
                       float matchFactor) {
    const float point = 1.0f / g_maxPointIntensity
                      * ClampToRange(manager->m_pointIntensity[player], 0.0f, g_maxPointIntensity);
    const float game = 1.0f / g_maxGameIntensity
                     * ClampToRange(manager->m_gameIntensity[player], 0.0f, g_maxGameIntensity);
    const float match = ClampToRange(manager->m_matchIntensity, 0.0f, g_maxMatchIntensity) / g_maxMatchIntensity;
    return __builtin_fmaf(point, pointFactor, game * gameFactor) + match * matchFactor;
}

}  // namespace

/**
 * plyrIntensityMgr::UpdateEmotion @ 0x8219C5B0 | size: 0x148 (was atSingleton_C5B0_wrh)
 *
 * Positive for the winner of the point and negative for the other player. A
 * winner whose third tracked column is set gets the most there is.
 */
void plyrIntensityMgr::UpdateEmotion(int32_t winner) {
    m_emotion[0] = WeighIntensities(this, 0, m_emotePointFactor, m_emoteGameFactor, m_emoteMatchFactor);
    m_emotion[1] = WeighIntensities(this, 1, m_emotePointFactor, m_emoteGameFactor, m_emoteMatchFactor);
    m_emotion[winner == 0 ? 1 : 0] *= -1.0f;
    if (MatchSlots()->m_unkAC[winner][2].m_isSet)
        m_emotion[winner] = 1.0f;
}

/** plyrIntensityMgr::UpdateRallyEmotion @ 0x8219C6F8 | size: 0x118 (was atSingleton_C6F8_wrh) */
void plyrIntensityMgr::UpdateRallyEmotion(int32_t winner) {
    m_rallyEmotion[0] = WeighIntensities(this, 0, m_rallyPointFactor, m_rallyGameFactor, m_rallyMatchFactor);
    m_rallyEmotion[1] = WeighIntensities(this, 1, m_rallyPointFactor, m_rallyGameFactor, m_rallyMatchFactor);
    m_rallyEmotion[winner == 0 ? 1 : 0] *= -1.0f;
}

// ── Tuning file ──────────────────────────────────────────────────────────

/**
 * plyrIntensityMgr::LoadTuning @ 0x8219C810 | size: 0x700 (was ph_C810)
 *
 * The values have to be in this order, but each of them may be left out.
 */
void plyrIntensityMgr::LoadTuning() {
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/intensity");
    char name[0x40];
    std::snprintf(name, sizeof(name), "intensity");
    auto* const stream = static_cast<fiStreamBuf*>(fiStreamBuf_OpenAll(&g_assetManager, name, "tune", 0, 1));
    // As in the original the folder stays on the stack when there is no file.
    if (!stream)
        return;

    rage::fiAsciiTokenizer tokenizer;
    rage::audOpenTokenizer(&tokenizer, name, stream);
    const auto readFloat = [&tokenizer](const char* key, float& value) {
        if (fiAsciiTokenizer_CheckToken(&tokenizer, key, true))
            value = tokenizer.rage::fiAsciiTokenizer::GetFloat();
    };
    const auto readInt = [&tokenizer](const char* key, int32_t& value) {
        if (fiAsciiTokenizer_CheckToken(&tokenizer, key, true))
            value = tokenizer.rage::fiAsciiTokenizer::GetInt();
    };
    readFloat("EmotePointFactor", m_emotePointFactor);
    readFloat("EmoteGameFactor", m_emoteGameFactor);
    readFloat("EmoteMatchFactor", m_emoteMatchFactor);
    readFloat("RallyPointFactor", m_rallyPointFactor);
    readFloat("RallyGameFactor", m_rallyGameFactor);
    readFloat("RallyMatchFactor", m_rallyMatchFactor);
    readFloat("RallyIntensityThreshold", m_rallyIntensityThreshold);
    readFloat("PointIntensityReplayThresh", g_replayThreshold);
    readFloat("MaxPointIntensity", g_maxPointIntensity);
    readFloat("MaxGameIntensity", g_maxGameIntensity);
    readFloat("MaxMatchIntensity", g_maxMatchIntensity);
    readFloat("PointIntensityRangeLow", g_pointRanges[0]);
    readFloat("PointIntensityRangeLowMed", g_pointRanges[1]);
    readFloat("PointIntensityRangeMed", g_pointRanges[2]);
    readFloat("PointIntensityRangeMedHigh", g_pointRanges[3]);
    readFloat("PointIntensityRangeHigh", g_pointRanges[4]);
    readFloat("GameIntensityRangeLow", g_gameRanges[0]);
    readFloat("GameIntensityRangeLowMed", g_gameRanges[1]);
    readFloat("GameIntensityRangeMed", g_gameRanges[2]);
    readFloat("GameIntensityRangeMedHigh", g_gameRanges[3]);
    readFloat("GameIntensityRangeHigh", g_gameRanges[4]);
    readFloat("StartMatchIntensity", g_startMatchIntensity);
    readFloat("MidMatchIntensity", g_midMatchIntensity);
    readFloat("EndMatchIntensity", g_endMatchIntensity);
    readFloat("PlayerBiasMatchWeight", g_biasMatchWeight);
    readFloat("PlayerBiasRegionalWeight", g_biasRegionalWeight);
    readFloat("PlayerBiasRelationshipWeight", g_biasRelationshipWeight);
    readFloat("LobHeightMeters", g_lobHeight);
    readInt("DeepRallyStartingThreshold", g_deepRallyStart);
    readInt("DeepRallyThresholdIncrement", g_deepRallyIncrement);
    readFloat("DeepRallyTimerSeconds", g_deepRallySeconds);
    readFloat("DeepRallyDescentTime", g_deepRallyDescentTime);
    readFloat("DeepFocusDescentTime", g_deepFocusDescentTime);
    readInt("RallyMusicStartThreshold", g_rallyMusicStart);
    readFloat("PointIntensityCutsceneThresh", g_cutsceneThreshold);
    readFloat("MiniEmotePointIntensityThresh", g_miniEmoteThreshold);

    fiStreamBuf_Close(stream);
    --g_assetManager.m_folderDepth;
}
