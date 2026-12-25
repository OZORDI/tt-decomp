/**
 * replay_director.cpp — tells the replay manager what happens in a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/player/pong_blender.hpp"
#include "replay_director.hpp"

#include <cmath>

#include "../../anim/pcr_swing.hpp"
#include "../../anim/pcr_swing_blender.hpp"
#include "../ball/pong_ball.hpp"
#include "../creature/pong_creature.hpp"
#include "../match/match_timing.hpp"
#include "../match/pong_message_ids.hpp"
#include "../player/plyr_intensity_mgr.hpp"
#include "game/pong_lerp_queue.hpp"
#include "inline_camera_internal.hpp"
#include "pong_camera_graph.hpp"
#include "rage/sys_param.hpp"
#include "replay_data.hpp"
#include "game/data/gd_game_data.hpp"

extern gdReplayMgr* g_pReplayMgr;            // @ 0x8271A2EC  the gdReplayMgr
extern pongBallInstance** g_gameBallStatePtr; // @ 0x8271A2F4  points to a pointer to the ball
extern gmBallNode* g_activeBallNodePtr;      // @ 0x82606570  a gmBallNode
extern uint8_t  g_swapNearFar;               // @ 0x826064CC

int  GetPlayerID(void* pMessage, uint32_t reportError);      // @ 0x8225E408

sysParam PARAM_alwaysreplay("alwaysreplay");                     // @ 0x825D1D00
sysParam PARAM_replaybuffermax("replaybuffermax");               // @ 0x825D1D14
sysParam PARAM_replayignoreinterest("replayignoreinterest");     // @ 0x825D1D28

using namespace inlineCinematicParts;

namespace {

/** Swing types that count as focus shots here. */
constexpr int32_t kSoftSwing = 3;
constexpr int32_t kPartialFocusSwing = 9;

gdReplayMgr* GetReplay() {
    return g_pReplayMgr;
}

pongCineCamMgr* GetCineCamMgr() {
    return static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pCinematics;
}

/** Of the match, in seconds. */
float GetTime() {
    return static_cast<const pongMatchTiming*>(g_pongMatchTiming)->m_time;
}

pongBallInstance* GetBall() {
    return *g_gameBallStatePtr;
}

uint8_t GetCourtSide(int32_t playerId) {
    return g_pGameData->m_bFarSide[playerId];
}

/** The events know a player by the side of the table; 1 is positive Z. */
int32_t GetSideOfPlayer(int32_t playerId) {
    return GetCourtSide(playerId) == 0;
}

int32_t GetSender(const pongMessage& message) {
    return GetPlayerID(const_cast<pongMessage*>(&message), 1);
}

int32_t GetSideOfSender(const pongMessage& message) {
    return GetSideOfPlayer(GetSender(message));
}

/** Before the last step. */
const cmVec4& GetBallPosition() {
    auto* const pInstance = dynamic_cast<pongBallInstance*>(static_cast<rage::phInst*>(GetBall()));
    return reinterpret_cast<const cmVec4&>(pInstance->GetLastMatrix()->row[3]);
}

/** As kAttributeStroke has it. */
int32_t GetStroke(int32_t hitZone) {
    return hitZone >= HIT_ZONE_BH && hitZone <= HIT_ZONE_BH_JIT ? 1 : 0;
}

bool IsReplayWanted() {
    const plyrIntensityMgr& intensity = *static_cast<const plyrIntensityMgr*>(g_pIntensityMgr);
    float level = NotNegative(intensity.m_pointIntensity[0] + intensity.m_pointIntensity[1]);
    if (level - g_maxPointIntensity >= 0.0f) {
        level = g_maxPointIntensity;
    }
    return level / g_maxPointIntensity > intensity.m_rallyIntensityThreshold || intensity.m_isReplayDue;
}

}  // namespace

/** pongCSReplayDirector::Initialize @ 0x82422340 | size: 0x58 */
void pongCSReplayDirector::Initialize() {
    RegisterMessageSink(this, 0x127);
}

/** pongCSReplayDirector::Terminate @ 0x82422398 | size: 0x18 */
void pongCSReplayDirector::Terminate() {
    UnregisterMessageSink(this);
}

/** pongCSReplayDirector::GetTypeName @ 0x824223B0 | size: 0x10 */
const char* pongCSReplayDirector::GetTypeName() const {
    return "pongCSReplayDirector";
}

/** pongCSReplayDirector::IsType @ 0x82422460 | size: 0x38 */
bool pongCSReplayDirector::IsType(uint32_t typeId) const {
    return typeId == 0x825C2ABC || typeId == 0x825C93D0;
}

/** pongCSReplayDirector::Process @ 0x82422498 | size: 0x18F4 */
void pongCSReplayDirector::Process(const pongMessage* pMessage) {
    const uint16_t id = pMessage->m_id;
    if (id == msgGame::kEnterReplay && !GetReplay()->m_isWholeReplayRequested) {
        GetCineCamMgr()->SetRequest(pongCineCamMgr::kPlayReplay);
    }
    if (id == msgGame::kExitReplay) {
        GetCineCamMgr()->SetRequest(pongCineCamMgr::kStop);
    } else if (id == msgGame::kRallyCount) {
        Message_ReadArguments(pMessage, "i", &m_rallyCount);
    } else if (id == msgGame::kServeLet || id == msgGame::kPointScoredA || id == msgGame::kPointScoredB ||
               id == msgIntensity::kShowReplay) {
        MarkSegment();
    }

    const gdReplayMgr* const pReplay = GetReplay();
    if (pReplay->m_state == gdReplayMgr::kRecording && !pReplay->m_isWholeReplayRequested) {
        RecordEvent(*pMessage);
    }
}

/** The replay of the point begins with the recording and ends a little after now. */
void pongCSReplayDirector::MarkSegment() {
    constexpr float kSecondsPerMinute = 60.0f;               // @ 0x825C4948

    gdReplayMgr* const pReplay = GetReplay();
    const bool isDue = IsReplayWanted() && pReplay->HasSamples();
    if (PARAM_alwaysreplay.IsSet() || isDue) {
        pReplay->m_isReplayDue = true;
        pReplay->UpdateReplayDecision();
    }
    if (!pReplay->HasSamples()) {
        return;
    }
    if (pReplay->HasSegments()) {
        pReplay->m_pSegments->Clear();
        pReplay->UpdateReplayDecision();
    }
    float end = pReplay->m_replayEndDelay + GetTime();
    if (PARAM_replaybuffermax.IsSet()) {
        end += kSecondsPerMinute;
    }
    const float start = pReplay->GetStartTime();
    if (end > start) {
        pReplay->m_pSegments->Append() = {start, end, 1.0f, 0};
        pReplay->UpdateReplayDecision();
    }
}

gdEvent* pongCSReplayDirector::AddEvent() const {
    return GetReplay()->m_pTimeline->Add({GetTime(), 0.0f});
}

void pongCSReplayDirector::RecordEvent(const pongMessage& message) {
    constexpr float kMaxSwingSpeed = 4.0f;                   // @ 0x825C90BC

    const bool isEverythingRecorded = !PARAM_replayignoreinterest.IsSet();
    switch (message.m_id) {
        case msgBall::kBouncePaddleA:
        case msgBall::kBouncePaddleB:
            m_lastHitter = GetSideOfPlayer(message.m_id == msgBall::kBouncePaddleA ? 0 : 1);
            AddEvent()->SetPaddleHit(m_lastHitter);
            break;

        case msgIntensity::kEndOfTableGraze:
            if (isEverythingRecorded) {
                const int32_t tableEnd = GetBallPosition().z < 0.0f;
                AddEvent()->SetTableEndHit(m_lastHitter ^ 1, tableEnd);
            }
            break;

        case msgIntensity::kSideOfTableGraze:
            if (isEverythingRecorded) {
                const cmVec4& position = GetBallPosition();
                const int32_t tableEnd = position.z < 0.0f;
                const int32_t tableSide = position.x < 0.0f;
                AddEvent()->SetTableSideHit(m_lastHitter ^ 1, tableEnd, tableSide);
            }
            break;

        case msgBall::kHitApex:
            if (isEverythingRecorded) {
                float position[3];
                Message_ReadArguments(&message, "fff", &position[0], &position[1], &position[2]);
                if (position[1] >= g_activeBallNodePtr->m_popFlyMinHeight) {
                    AddEvent()->SetPopFly(m_lastHitter);
                }
            }
            break;

        case msgPlyr::kSwingAnimSwing:
            if (isEverythingRecorded) {
                RecordSwing(message);
            }
            break;

        case msgPlyr::kSwingAnimStart: {
            const int32_t player = GetSideOfSender(message);
            float speed;
            Message_ReadArguments(&message, "f", &speed);
            if (speed > 1.0f && speed < kMaxSwingSpeed) {
                AddEvent()->SetSwingSpeed(player, speed);
            }
            break;
        }

        case msgGame::kReturnOutA:
        case msgGame::kReturnOutB:
            if (g_pBallPredictManager->GetCorrectedPath()->m_queue.m_ring.m_count > 1) {
                gdBallPredictSample sample;
                sample.Clear();
                gdBallPredictManager_GetNext(g_pBallPredictManager, &sample);
                AddEvent()->SetReturnOut(sample.m_position.z < 0.0f, sample.m_position.x < 0.0f);
            }
            break;

        case msgBall::kBeyondTableEnd:
            if (isEverythingRecorded) {
                RecordBeyondTable();
            }
            break;

        case msgPlyr::kStartingPostPoint: {
            const int32_t player = GetSideOfSender(message);
            AddEvent()->SetEndOfPoint(player);
            break;
        }

        case msgGame::kServeLet: {
            const int32_t player = GetSideOfSender(message);
            AddEvent()->SetLet(player);
            break;
        }

        case msgBall::kCollidePlayerSoft:
        case msgBall::kCollidePlayerHard:
            if (!g_pGameData->IsOnlineMatch()) {
                const int32_t player = GetSideOfSender(message);
                AddEvent()->SetPlayerCollide(player);
            }
            break;

        case msgBall::kCollideNet: {
            const rage::BitSet outcome = g_pBallPredictManager->GetCorrectedPath()->m_outcome;
            const uint32_t flags = outcome.m_pWords[0];
            const bool isOver =
                (flags & gdBallPredictData::kOutcomeKnown) && !(flags & gdBallPredictData::kOutcomeNet);
            AddEvent()->SetNetCollide(m_lastHitter, isOver);
            break;
        }

        case msgGame::kServeHit: {
            AddEvent()->SetService();
            const int32_t player = GetSideOfSender(message);
            AddEvent()->SetServeHit(player);
            break;
        }

        case msgGame::kPointScoredA:
        case msgGame::kPointScoredB: {
            const int32_t player = GetSideOfPlayer(message.m_id == msgGame::kPointScoredA ? 0 : 1);
            AddEvent()->SetScore(player);
            break;
        }

        case msgGame::kServeToss: {
            const int32_t playerId = GetPlayerID(const_cast<pongMessage*>(&message), 1);
            const bool isPosZ = GetCourtSide(playerId) == 0;
            m_lastHitter = isPosZ;
            const pcrPlayback* const pServe = PlaybackOf(playerId);
            if (pServe->m_endTime > GetTime() && pServe->m_isServe) {
                g_swapNearFar = pServe->m_isKindOne ? !isPosZ : isPosZ;
                GetMatchCamera()->m_isLineParityNegX = g_swapNearFar;
            }
            break;
        }
    }
}

/** A player begins to swing. The event tells what is special about it. */
void pongCSReplayDirector::RecordSwing(const pongMessage& message) {
    pcrSwingSolver* const pSwing = GetPlayer(GetSender(message))->m_creature->m_blender->m_selectedSolver;
    const pongBallHitData& hit = g_playerShots[GetSender(message)].m_hit;
    if (!pSwing || !SwingPlan_CanHitBall(&pSwing->m_plan)) {
        const int32_t player = GetSideOfSender(message);
        AddEvent()->SetMiss(player);
    }
    if (hit.m_swingType == kPartialFocusSwing || hit.m_swingType == kSoftSwing) {
        const int32_t player = GetSideOfSender(message);
        AddEvent()->SetFocusShot(player);
    }
    const int32_t stroke = GetStroke(hit.m_hitZone);
    switch (hit.m_hitZone) {
        case HIT_ZONE_FH_LUNGE:
        case HIT_ZONE_FH_LUNGE_FAR:
        case HIT_ZONE_BH_LUNGE:
        case HIT_ZONE_BH_LUNGE_FAR: {
            const int32_t player = GetSideOfSender(message);
            AddEvent()->SetLunge(player, stroke);
            break;
        }
        case HIT_ZONE_FH_JIT:
        case HIT_ZONE_BH_JIT: {
            const int32_t player = GetSideOfSender(message);
            AddEvent()->SetJustInTime(player, stroke);
            break;
        }
        case HIT_ZONE_FH_OTT:
        case HIT_ZONE_BH_OTT: {
            const int32_t player = GetSideOfSender(message);
            AddEvent()->SetOverTheTable(player, stroke);
            break;
        }
        case HIT_ZONE_FH_SLAM:
        case HIT_ZONE_BH_SLAM: {
            const int32_t player = GetSideOfSender(message);
            AddEvent()->SetSlam(player, stroke);
            break;
        }
    }
}

/** The ball passes a player without having been hit. */
void pongCSReplayDirector::RecordBeyondTable() {
    const cmVec4 ball = reinterpret_cast<const cmVec4&>(GetBall()->Position());
    const pongTableDims& table = GetTable();
    const int32_t side = ball.z > 0.0f ? 0 : 1;
    const pongPlayer* const pPlayer = GetPlayer(ball.z > 0.0f ? GetSideOfPlayer(0) : !GetSideOfPlayer(0));
    if (pPlayer) {
        const pongCreature* const pCreature = pPlayer->m_creature;
        const float headX = pCreature->m_skeleton->m_boneMatrices[pCreature->m_headBone->m_index][12];
        if (std::fabs(headX - ball.x) > table.m_extentX * 0.5f) {
            AddEvent()->SetAlmostFarApart(side);
        }
    }
    if (!(ball.y >= table.m_surfaceY) && !(std::fabs(ball.x) > table.m_extentX * 0.5f)) {
        AddEvent()->SetAlmostWayLow(side);
    }
}
