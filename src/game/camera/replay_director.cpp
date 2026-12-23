/**
 * replay_director.cpp — tells the replay manager what happens in a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "replay_director.hpp"

#include <cmath>

#include "../../anim/pcr_swing.hpp"
#include "../../anim/pcr_swing_blender.hpp"
#include "../ball/pong_ball.hpp"
#include "../creature/pong_creature.hpp"
#include "../match/pong_message_ids.hpp"
#include "../player/plyr_intensity_mgr.hpp"
#include "inline_camera_internal.hpp"
#include "pong_camera_graph.hpp"
#include "rage/sys_param.hpp"
#include "replay_data.hpp"

extern uint32_t g_pReplayMgr;                // @ 0x8271A2EC  guest address of the gdReplayMgr
extern uint32_t g_gameBallStatePtr;          // @ 0x8271A2F4  guest address of a pointer to the ball
extern void*    g_pBallPredictManager;       // @ 0x8271A2F8  pongLerpCorrection
extern uint32_t g_activeBallNodePtr;         // @ 0x82606570  guest address of a gmBallNode
extern uint8_t  g_swapNearFar;               // @ 0x826064CC
extern uint8_t  lbl_825D2CB8[];              // @ 0x825D2CB8  type descriptor of rage::phInst
extern uint8_t  lbl_825D2CD4[];              // @ 0x825D2CD4  type descriptor of the ball's own class

void* rlEvent_Init(void* pObject, int offset, void* pFromType, void* pToType, int isReference);     // @ 0x82430978  dynamic_cast
int  GetPlayerID(void* pMessage, uint32_t reportError);      // @ 0x8225E408
void util_CE00(void* pReplay);               // @ 0x821CCE00  tells the sequence after the point about the replay

sysParam PARAM_alwaysreplay("alwaysreplay");                     // @ 0x825D1D00
sysParam PARAM_replaybuffermax("replaybuffermax");               // @ 0x825D1D14
sysParam PARAM_replayignoreinterest("replayignoreinterest");     // @ 0x825D1D28

using namespace inlineCinematicParts;

namespace {

/** Swing types that count as focus shots here. */
constexpr int32_t kSoftSwing = 3;
constexpr int32_t kPartialFocusSwing = 9;

gdReplayMgr* GetReplay() {
    return reinterpret_cast<gdReplayMgr*>(static_cast<uintptr_t>(g_pReplayMgr));
}

pongCineCamMgr* GetCineCamMgr() {
    return ReadGuestPtr<pongCineCamMgr>(g_pCameraMgr, 0x2C);
}

/** Of the match, in seconds. */
float GetTime() {
    return FieldAt<float>(g_pongMatchTiming, 0x30);
}

pongBallInstance* GetBall() {
    const uint32_t ball = *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(g_gameBallStatePtr));
    return reinterpret_cast<pongBallInstance*>(static_cast<uintptr_t>(ball));
}

uint8_t GetCourtSide(int32_t playerId) {
    return static_cast<const CreatureSlots*>(g_pGameData)->m_courtSide[playerId];
}

/** The events know a player by the side of the table; 1 is positive Z. */
int32_t GetSideOfPlayer(int32_t playerId) {
    return GetCourtSide(playerId) == 0;
}

int32_t GetSideOfSender(const pongMessage& message) {
    return GetSideOfPlayer(GetPlayerID(const_cast<pongMessage*>(&message), 1));
}

/** From the matrix of the ball's physics instance. */
const cmVec4& GetBallPosition() {
    void* const pInstance = rlEvent_Init(GetBall(), 0, lbl_825D2CB8, lbl_825D2CD4, 0);
    return FieldAt<cmVec4>(pongGuest::CallVirtual<const void*>(pInstance, 2), 0x30);
}

/** As kAttributeStroke has it. */
int32_t GetStroke(int32_t hitZone) {
    return hitZone >= HIT_ZONE_BACKHAND && hitZone <= HIT_ZONE_JUST_IN_TIME_BACKHAND ? 1 : 0;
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

/** pongCSReplayDirector::Create @ 0x82422340 | size: 0x58 */
void pongCSReplayDirector::Create() {
    RegisterMessageSink(this, 0x127);
}

/** pongCSReplayDirector::Destroy @ 0x82422398 | size: 0x18 */
void pongCSReplayDirector::Destroy() {
    UnregisterMessageSink(this);
}

/** pongCSReplayDirector::GetTypeName @ 0x824223B0 | size: 0x10 */
const char* pongCSReplayDirector::GetTypeName() const {
    return "pongCSReplayDirector";
}

/** pongCSReplayDirector::CreateObject @ 0x824223C0 | size: 0xA0 */
xmlNode* pongCSReplayDirector::CreateObject() {
    return new pongCSReplayDirector;
}

/** pongCSReplayDirector::IsType @ 0x82422460 | size: 0x38 */
bool pongCSReplayDirector::IsType(uint32_t typeId) const {
    return typeId == 0x825C2ABC || typeId == 0x825C93D0;
}

/** pongCSReplayDirector::OnMessage @ 0x82422498 | size: 0x18F4 */
void pongCSReplayDirector::OnMessage(const pongMessage* pMessage) {
    const uint16_t id = pMessage->m_id;
    if (id == msgGame::kEnterReplay && !GetReplay()->m_unk68CFB) {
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
    if (pReplay->m_state == gdReplayMgr::kRecording && !pReplay->m_unk68CFB) {
        RecordEvent(*pMessage);
    }
}

/** The replay of the point begins with the recording and ends a little after now. */
void pongCSReplayDirector::MarkSegment() {
    constexpr float kSecondsPerMinute = 60.0f;               // @ 0x825C4948

    gdReplayMgr* const pReplay = GetReplay();
    const bool isDue = IsReplayWanted() && pReplay->HasSamples();
    if (PARAM_alwaysreplay.IsSet() || isDue) {
        pReplay->m_unk68CFC = true;
        util_CE00(pReplay);
    }
    if (!pReplay->HasSamples()) {
        return;
    }
    if (pReplay->HasSegments()) {
        pReplay->m_pSegments->Clear();
        util_CE00(pReplay);
    }
    float end = pReplay->m_unk68D40 + GetTime();
    if (PARAM_replaybuffermax.IsSet()) {
        end += kSecondsPerMinute;
    }
    const float start = pReplay->GetStartTime();
    if (end > start) {
        pReplay->m_pSegments->Append() = {start, end, 1.0f, 0};
        util_CE00(pReplay);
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
                const gmBallNode* const pNode =
                    reinterpret_cast<const gmBallNode*>(static_cast<uintptr_t>(g_activeBallNodePtr));
                if (position[1] >= pNode->m_popFlyMinHeight) {
                    AddEvent()->SetPopFly(m_lastHitter);
                }
            }
            break;

        case msgPlyr::kSwingAnimSwing:
            if (isEverythingRecorded) {
                RecordSwing(GetPlayerID(const_cast<pongMessage*>(&message), 1));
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
            if (ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14)->m_queue.m_ring.m_count > 1) {
                pongLerpEntry sample;
                sample.Clear();
                BallPath_GetNext(static_cast<pongLerpCorrection*>(g_pBallPredictManager), &sample);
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
            if (!static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData))) {
                const int32_t player = GetSideOfSender(message);
                AddEvent()->SetPlayerCollide(player);
            }
            break;

        case msgBall::kCollideNet: {
            // The original looks at a copy of all flags.
            const uint32_t outcome = *ReadGuestPtr<uint32_t>(ReadGuestPtr<void>(g_pBallPredictManager, 0x14), 0x2608);
            const bool isOver =
                (outcome & gdBallPredictData::kOutcomeKnown) && !(outcome & gdBallPredictData::kOutcomeNet);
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
void pongCSReplayDirector::RecordSwing(int32_t playerId) {
    const int32_t player = GetSideOfPlayer(playerId);
    const pongBallHitData& hit = g_playerShots[playerId].m_hit;
    void* const pSwing = ReadGuestPtr<void>(ReadGuestPtr<void>(GetPlayer(playerId)->m_pUnk1C4, 0xBC), 0x78);
    if (!pSwing || !pongPlayer_IsLocoStateReady(static_cast<uint8_t*>(pSwing) + 0x20)) {
        AddEvent()->SetMiss(player);
    }
    if (hit.m_swingType == kPartialFocusSwing || hit.m_swingType == kSoftSwing) {
        AddEvent()->SetFocusShot(player);
    }
    const int32_t stroke = GetStroke(hit.m_hitZone);
    switch (hit.m_hitZone) {
        case HIT_ZONE_FOREHAND_LUNGE:
        case HIT_ZONE_FOREHAND_LUNGE_FAR:
        case HIT_ZONE_BACKHAND_LUNGE:
        case HIT_ZONE_BACKHAND_LUNGE_FAR:
            AddEvent()->SetLunge(player, stroke);
            break;
        case HIT_ZONE_JUST_IN_TIME_FOREHAND:
        case HIT_ZONE_JUST_IN_TIME_BACKHAND:
            AddEvent()->SetJustInTime(player, stroke);
            break;
        case HIT_ZONE_OVER_TABLE_FOREHAND:
        case HIT_ZONE_OVER_TABLE_BACKHAND:
            AddEvent()->SetOverTheTable(player, stroke);
            break;
        case HIT_ZONE_FOREHAND_SLAM:
        case HIT_ZONE_BACKHAND_SLAM:
            AddEvent()->SetSlam(player, stroke);
            break;
    }
}

/** The ball passes a player without having been hit. */
void pongCSReplayDirector::RecordBeyondTable() {
    const cmVec4 ball = reinterpret_cast<const cmVec4&>(GetBall()->m_position);
    const pongTableDims& table = GetTable();
    const int32_t side = ball.z > 0.0f ? 0 : 1;
    const PlayerView* const pPlayer = GetPlayer(ball.z > 0.0f ? GetSideOfPlayer(0) : !GetSideOfPlayer(0));
    if (pPlayer) {
        const pongCreature* const pCreature = reinterpret_cast<const pongCreature*>(pPlayer->m_pUnk1C4);
        const float headX = pCreature->m_skeleton->m_boneMatrices[pCreature->m_headBone->m_index][12];
        if (std::fabs(headX - ball.x) > table.m_extentX * 0.5f) {
            AddEvent()->SetAlmostFarApart(side);
        }
    }
    if (!(ball.y >= table.m_surfaceY) && !(std::fabs(ball.x) > table.m_extentX * 0.5f)) {
        AddEvent()->SetAlmostWayLow(side);
    }
}
