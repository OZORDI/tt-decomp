/**
 * pong_net_messages_rally.cpp — ball, serve and player movement messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "anim/pcr_serve_blender.hpp"
#include "game/player/pong_blender.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "game/creature/locomotion_controller.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/match/gm_logic.hpp"
#include "game/network/pong_net_messages_rally.hpp"

#include <cmath>
#include <cstring>

#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_remote_player.hpp"

extern "C" {
extern "C" void rage_DebugLog(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

extern float g_ballHitTime;                   // @ 0x8260657C
}


using pongnet::GetRemotePlayer;
using pongnet::PostEvent;
using pongnet::EventPlayer;
using pongnet::kEventSendNow;
using pongnet::kEventToEveryone;

namespace {

// Game events, named after the debug output or by what the messages do.

// A hit that is off by more than this many tolerances is a bad prediction.
constexpr float kToleranceFactor = 1.05f;   // @ 0x82079B74

void PostBouncePaddle(int playerIndex) {
    PostEvent(playerIndex == 0 ? msgBall::kBouncePaddleA : msgBall::kBouncePaddleB, kEventSendNow | kEventToEveryone);
}

const char* PaddleName(int playerIndex) {
    return playerIndex == 0 ? "A" : "B";
}

bool ReadBit(PongNetMessage::Buffer& buffer) {
    uint32_t bit = 0;
    buffer.ReadU32(&bit, 1);
    return bit != 0;
}

float ReadFloatIf(PongNetMessage::Buffer& buffer, bool isPresent) {
    float value = 0.0f;
    if (isPresent) {
        buffer.ReadFloat(&value);
    }
    return value;
}

// In network mode 2 the coordinator does not let a message move the player on.
bool IsFlagIgnored() {
    return pongnet::GetNetworkMode() == 2 && pongnet::GetGameLogic() != nullptr;
}

// The vectors of the movement messages are padded to 16 bytes.
vec3& AsVec3(PlayerMovementMessage::Vector& vector) {
    return reinterpret_cast<vec3&>(vector);
}

pongBlender* GetPlayerState(pongPlayer* player) {
    return pongnet::GetCreature(player)->m_blender;
}

bool IsCreatureState3Active(pongPlayer* player) {
    const pongLocomotionController* const locomotion = GetPlayerState(player)->m_locomotion;
    return locomotion->m_mode == 0 && locomotion->m_action == 3;
}

} // namespace

// ── HitDataMessage ──────────────────────────────────────────────────────────

/** HitDataMessage::HitDataMessage @ 0x823B59F8 | size: 0x58 */
HitDataMessage::HitDataMessage() = default;

/** HitDataMessage::Read @ 0x823B5B58 | size: 0x80 */
void HitDataMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_hit.Read(buffer);
    buffer.ReadFloat(&m_estimatedHitTime);
    buffer.ReadU8(&m_playerIndex, 8);
}

/** HitDataMessage::Write @ 0x823B5BD8 | size: 0x68 */
void HitDataMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    m_hit.Write(buffer);
    buffer.AppendFloat(m_estimatedHitTime);
    buffer.AppendUnsigned(m_playerIndex, 8);
}

/** HitDataMessage::Print @ 0x823B5C40 | size: 0x60 */
void HitDataMessage::Print() {
    rage_DebugLog("Estimated Hit Time = %s", pongnet::FormatTime(m_estimatedHitTime));
    m_hit.Print();
}

/** HitDataMessage::Set @ 0x823B5A50 | size: 0x104 */
void HitDataMessage::Set(uint8_t playerIndex) {
    m_playerIndex = playerIndex;
    m_time = pongnet::GetClock()->GetTime();
    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    m_hit = pongnet::PlayerHitRecord(player).m_hit;

    float unk = 0.0f;
    pongPlayer_GetHitTime(player, &unk);
    m_estimatedHitTime = pongPlayer_EstimateHitTime(&pongnet::HitTimingOf(player), unk, 1);
    if (m_hit.IsFinalized() && !m_hit.IsServe()) {
        PostEvent(msgNet::kSentSwingFinalized, kEventSendNow);
    }
}

/**
 * HitDataMessage::CanUse @ 0x823B5E50 | size: 0x180
 *
 * False if the message is older than what the game already knows.
 */
bool HitDataMessage::CanUse() const {
    const int gameCount = pongnet::MatchGameCount();
    if (gameCount != m_hit.GameCount()) {
        rage_DebugLog("rejecting hit data message:\ngame number <message(%d), game(%d)>",
                      m_hit.GameCount(), gameCount);
        return false;
    }
    const int servesThisGame = pongnet::MatchServesThisGame();
    if (servesThisGame != m_hit.ServesThisGame()) {
        rage_DebugLog("rejecting BallHitMessage:\n"
                      "total serves this game <message(%d), game(%d)>",
                      m_hit.ServesThisGame(), servesThisGame);
        return false;
    }

    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    const netBallHitData& known = pongnet::PlayerHitRecord(player).m_hit;
    if (known.RallyCount() > m_hit.RallyCount()) {
        rage_DebugLog("rejecting hit data message:\nrally count <message(%d), game(%d)>",
                      m_hit.RallyCount(), known.RallyCount());
        return false;
    }
    if (known.RallyCount() == m_hit.RallyCount()) {
        if (known.UpdateCount() >= m_hit.UpdateCount()) {
            rage_DebugLog("rejecting hit data message:\n"
                          "update count out of order <message(%d), game(%d)>",
                          m_hit.UpdateCount(), known.UpdateCount());
            return false;
        }
    } else if (m_hit.RallyCount() - known.RallyCount() == 1) {
        rage_DebugLog("rally counts only differ by 1:\n<message(%d), game(%d)>",
                      m_hit.UpdateCount(), known.UpdateCount());
    }
    rage_DebugLog("Can Use Rally Message games %d, rally count %d update %d",
                  m_hit.GameCount(), m_hit.RallyCount(), m_hit.UpdateCount());
    return true;
}

/** HitDataMessage::Use @ 0x823B5CA0 | size: 0x1B0 */
void HitDataMessage::Use() {
    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    const int playerIndex = pongnet::PlayerIndex(player);
    netPlayerHitRecord& record = pongnet::PlayerHitRecord(player);
    record.SetHit(m_hit);

    if (m_hit.IsFinalized()) {
        if (!m_hit.IsServe()) {
            PostEvent(msgNet::kReceivedSwingFinalized, EventPlayer(playerIndex) | kEventSendNow);
        }
        record.m_swingState = 2;
    } else if (m_hit.UpdateCount() > 0 && !m_hit.IsServe()) {
        PostEvent(msgNet::kRemoteSwingCharging, EventPlayer(playerIndex) | kEventSendNow);
    }

    if (pongnet::HasPendingHit(playerIndex) || !(m_estimatedHitTime >= 0.0f)) {
        return;
    }
    pongHitTiming::Estimates& received = pongnet::HitTimingOf(player).m_receivedEstimates;
    received.m_average.AddSample(m_estimatedHitTime);
    if (m_estimatedHitTime > received.m_maximum) {
        received.m_maximum = m_estimatedHitTime;
    }
    if (m_estimatedHitTime < received.m_minimum) {
        received.m_minimum = m_estimatedHitTime;
    }
}

// ── HitMessage ──────────────────────────────────────────────────────────────

/**
 * HitMessage::Use @ 0x823B6128 | size: 0x2B4
 *
 * The ball bounces off the paddle of the remote player. If the predicted time
 * has not come yet, a copy of the message is put back into the queue.
 */
void HitMessage::Use() {
    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    const int playerIndex = pongnet::PlayerIndex(player);
    if (pongnet::HasPendingHit(playerIndex)) {
        rage_DebugLog("PONGNET.GetNetBallHitManager().BallAlreadyHit() %s %d", ".\\message.cpp", 683);
        return;
    }

    pongnet::NetTimerBase* clock = pongnet::GetClock();
    const float expectedTime = pongnet::HitTimingOf(player).m_expectedHitTime;  // -1 if not set
    if (expectedTime != -1.0f) {
        const float late = expectedTime - clock->GetTime();
        rage_DebugLog("received BallHitMessage (which means we are late), "
                      "using message now, %f(s) late", late);
        g_ballHitTime = late;
    } else {
        const float now = clock->GetTime();
        const float tolerance = pongnet::GetHitTimeTolerance();
        float hitTime = pongnet::HitTimingOf(player).m_receivedEstimates.m_average.m_average;
        if (!pongnet::PlayerHitRecord(player).m_hit.IsFinalized()) {
            hitTime += tolerance * 2.0f;
        }
        if (now <= hitTime) {
            char hitTimeText[64];
            char nowText[64];
            pongnet::FormatTime(hitTimeText, hitTime);
            pongnet::FormatTime(nowText, now);
            rage_DebugLog("Avg Time (%s) not elapsed yet (%s), reinserting HitMessage",
                          hitTimeText, nowText);
            HitMessage* copy = Allocate();
            copy->Set(m_playerIndex, pongnet::GetHitTimeTolerance() * 2.0f + now);
            pongnet::GetClock()->Add(copy);
            return;
        }

        const float difference = hitTime - now;
        if (std::fabs(difference) <= tolerance * kToleranceFactor) {
            g_ballHitTime = 0.0f;
        } else {
            if (std::fabs(difference) >= 1.0f) {
                rage_DebugLog("Really bad prediction %f(s)", difference);
            }
            g_ballHitTime = difference;
        }
    }
    rage_DebugLog("sending msgBall::kBouncePaddle%s from %s", PaddleName(playerIndex), "HitMessage::Use");
    PostBouncePaddle(playerIndex);
}

// ── BallHitMessage ──────────────────────────────────────────────────────────

/** BallHitMessage::Read @ 0x823B65F8 | size: 0x68 */
void BallHitMessage::Read(Buffer& buffer) {
    PlayerTimedMessage::Read(buffer);
    buffer.ReadU16(&m_rallyCount, 16);
    buffer.ReadU8(&m_gameCount, 8);
    buffer.ReadS16(&m_servesThisGame);
}

/** BallHitMessage::Write @ 0x823B6660 | size: 0x84 */
void BallHitMessage::Write(Buffer& buffer) {
    PlayerTimedMessage::Write(buffer);
    buffer.AppendUnsigned(m_rallyCount, 16);
    buffer.AppendUnsigned(m_gameCount, 8);
    buffer.AppendSigned(m_servesThisGame, 16);
}

/** BallHitMessage::Set @ 0x823B6508 | size: 0x80 */
void BallHitMessage::Set(uint8_t playerIndex, float time) {
    m_time = time;
    m_playerIndex = playerIndex;
    m_gameCount = static_cast<uint8_t>(pongnet::MatchGameCount());
    pongPlayer* player = pongnet::FindPlayer(playerIndex);
    m_rallyCount = pongnet::PlayerHitRecord(player).m_hit.RallyCount();
    m_servesThisGame = static_cast<int16_t>(pongnet::MatchServesThisGame());
}

/** BallHitMessage::CanUse @ 0x823B66E8 | size: 0xFC — see HitDataMessage::CanUse */
bool BallHitMessage::CanUse() const {
    const int gameCount = pongnet::MatchGameCount();
    if (gameCount != m_gameCount) {
        rage_DebugLog("rejecting BallHitMessage:\ngame number <message(%d), game(%d)>",
                      m_gameCount, gameCount);
        return false;
    }
    const int servesThisGame = pongnet::MatchServesThisGame();
    if (servesThisGame != m_servesThisGame) {
        rage_DebugLog("rejecting BallHitMessage:\n"
                      "total serves this game <message(%d), game(%d)>",
                      m_servesThisGame, servesThisGame);
        return false;
    }
    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    const uint16_t knownRallyCount = pongnet::PlayerHitRecord(player).m_hit.RallyCount();
    if (knownRallyCount > m_rallyCount) {
        rage_DebugLog("rejecting BallHitMessage:\nrally count <message(%d), game(%d)>",
                      m_rallyCount, knownRallyCount);
        return false;
    }
    return true;
}

/** BallHitMessage::Use @ 0x823B6588 | size: 0x70 */
void BallHitMessage::Use() {
    const int playerIndex = pongnet::PlayerIndex(pongnet::FindPlayer(m_playerIndex));
    g_ballHitTime = 0.0f;
    rage_DebugLog("sending msgBall::kBouncePaddle from %s", "BallHitMessage::Use");
    PostBouncePaddle(playerIndex);
}

// ── SpectatorBallHitMessage ─────────────────────────────────────────────────

/** SpectatorBallHitMessage::Read @ 0x823B6B00 | size: 0x44 */
void SpectatorBallHitMessage::Read(Buffer& buffer) {
    PlayerTimedMessage::Read(buffer);
    m_hit.Read(buffer);
}

/** SpectatorBallHitMessage::Write @ 0x823B6B48 | size: 0x5C */
void SpectatorBallHitMessage::Write(Buffer& buffer) {
    PlayerTimedMessage::Write(buffer);
    m_hit.Write(buffer);
}

/** SpectatorBallHitMessage::Set @ 0x823B68F0 | size: 0x60 */
void SpectatorBallHitMessage::Set(uint8_t playerIndex, float time) {
    m_time = time;
    m_playerIndex = playerIndex;
    m_hit = pongnet::PlayerHitRecord(pongnet::FindPlayer(playerIndex)).m_hit;
}

/** SpectatorBallHitMessage::Use @ 0x823B6950 | size: 0x1AC */
void SpectatorBallHitMessage::Use() {
    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    const int playerIndex = pongnet::PlayerIndex(player);
    netPlayerHitRecord& record = pongnet::PlayerHitRecord(player);
    record.SetHit(m_hit);
    if (!m_hit.IsServe()) {
        PostEvent(msgNet::kRemoteSwingCharging, EventPlayer(playerIndex) | kEventSendNow);
        PostEvent(msgNet::kReceivedSwingFinalized, EventPlayer(playerIndex) | kEventSendNow);
        record.m_swingState = 2;
    }

    const float late = pongnet::GetClock()->GetTime() - m_time;
    if (std::fabs(late) <= pongnet::GetHitTimeTolerance() * kToleranceFactor) {
        g_ballHitTime = 0.0f;
    } else {
        if (std::fabs(late) >= 1.0f) {
            rage_DebugLog("message arrived late %f(s)", late);
        }
        g_ballHitTime = late;
    }
    rage_DebugLog("sending msgBall::kBouncePaddle%s from %s", PaddleName(playerIndex),
                  "SpectatorBallHitMessage::Use");
    PostBouncePaddle(playerIndex);
}

// ── ServeUnlockMessage ──────────────────────────────────────────────────────

/** ServeUnlockMessage::Print @ 0x823B6C90 | size: 0x3C */
void ServeUnlockMessage::Print() {
    rage_DebugLog("unlocking serve %s", pongnet::PongNet::Get()->FormatCurrentTime(pongnet::kMatchClock));
}

/** ServeUnlockMessage::Use @ 0x823B6CD0 | size: 0x54 */
void ServeUnlockMessage::Use() {
    Print();
    pongnet::UnlockServe(pongnet::FindPlayer(m_playerIndex));
}

// ── RemoteServeReadyMessage ─────────────────────────────────────────────────

/** RemoteServeReadyMessage::Read @ 0x823B6ED8 | size: 0x48 */
void RemoteServeReadyMessage::Read(Buffer& buffer) {
    PlayerTimedMessage::Read(buffer);
    buffer.ReadU16(&m_pingMs, 16);
}

/** RemoteServeReadyMessage::Write @ 0x823B6F20 | size: 0x60 */
void RemoteServeReadyMessage::Write(Buffer& buffer) {
    PlayerTimedMessage::Write(buffer);
    buffer.AppendUnsigned(m_pingMs, 16);
}

/** RemoteServeReadyMessage::Print @ 0x823B6E98 | size: 0x3C */
void RemoteServeReadyMessage::Print() {
    rage_DebugLog("Remote Player Is Ready To Serve %s", pongnet::PongNet::Get()->FormatCurrentTime(pongnet::kMatchClock));
}

/** RemoteServeReadyMessage::Set @ 0x823B6E50 | size: 0x48 */
void RemoteServeReadyMessage::Set(uint8_t playerIndex, float time) {
    m_time = time;
    m_playerIndex = playerIndex;
    pongnet::LockServe(pongnet::FindPlayer(playerIndex));
}

// ── SignalReadyToServeMessage ───────────────────────────────────────────────

/**
 * SignalReadyToServeMessage::Use @ 0x823B8808 | size: 0xD0
 *
 * The numbers are states of the network coordinator, whose names are unknown.
 */
void SignalReadyToServeMessage::Use() {
    switch (pongnet::GetNetworkMode()) {
    case 0: {
        const int state = pongnet::GetGameLogic()->m_currentState;
        if (state == 0x1A) {
            PostEvent(msgCS::kCutSceneSkip, kEventSendNow, int32_t{-1});
        } else if (state >= 0x17 && state <= 0x19) {
            PostGameMessagef(msgNet::kPostSignalReadyToServeMessage, kEventSendNow, "i", m_playerIndex);
            return;
        } else if (state <= 8) {
            return;
        }
        break;
    }
    case 2:
        return;
    default:
        break;
    }
    pongPlayer_EnterServeMode(pongnet::FindPlayer(m_playerIndex));
}

// ── ServeReadyMessage ───────────────────────────────────────────────────────

/** ServeReadyMessage::Read @ 0x823B8B10 | size: 0x68 */
void ServeReadyMessage::Read(Buffer& buffer) {
    PlayerActionMessage::Read(buffer);
    buffer.ReadFloat(&m_positionX);
    buffer.ReadFloat(&m_positionZ);
}

/** ServeReadyMessage::Write @ 0x823B8B78 | size: 0x68 */
void ServeReadyMessage::Write(Buffer& buffer) {
    PlayerActionMessage::Write(buffer);
    buffer.AppendFloat(m_positionX);
    buffer.AppendFloat(m_positionZ);
}

/** ServeReadyMessage::Set @ 0x823B8A00 | size: 0xA0 */
void ServeReadyMessage::Set(uint8_t playerIndex) {
    PlayerActionMessage::Set(playerIndex);
    const float* position = pongnet::PlayerPosition(pongnet::FindPlayer(playerIndex));
    m_positionX = position[0];
    m_positionZ = position[2];
}

/** ServeReadyMessage::Use @ 0x823B8AA0 | size: 0x6C */
void ServeReadyMessage::Use() {
    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    alignas(16) const vec3 position = {
        m_positionX, pongnet::PlayerPosition(player)[1], m_positionZ, 0.0f};
    GetRemotePlayer(player)->PrepareServe(position);
}

// ── ServeAbortMessage ───────────────────────────────────────────────────────

/** ServeAbortMessage::Use @ 0x823B8CC8 | size: 0x58 */
void ServeAbortMessage::Use() {
    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    alignas(16) vec3 position;
    std::memcpy(&position, pongnet::PlayerPosition(player), sizeof(position));
    GetRemotePlayer(player)->AbortServe(position);
}

// ── ServeStartedMessage ─────────────────────────────────────────────────────

/** ServeStartedMessage::Read @ 0x823B8F68 | size: 0xE8 */
void ServeStartedMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_hit.Read(buffer);
    buffer.ReadFloat(&m_positionX);
    buffer.ReadFloat(&m_positionZ);
    buffer.ReadFloat(&m_endPositionX);
    buffer.ReadFloat(&m_endPositionZ);
    buffer.ReadU8(&m_playerIndex, 8);
    buffer.ReadU8(&m_isInnerIdle, 8);
    buffer.ReadU8(&m_transformIndex, 8);
}

/** ServeStartedMessage::Write @ 0x823B9050 | size: 0xAC */
void ServeStartedMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    m_hit.Write(buffer);
    buffer.AppendFloat(m_positionX);
    buffer.AppendFloat(m_positionZ);
    buffer.AppendFloat(m_endPositionX);
    buffer.AppendFloat(m_endPositionZ);
    buffer.AppendUnsigned(m_playerIndex, 8);
    buffer.AppendUnsigned(m_isInnerIdle, 8);
    buffer.AppendUnsigned(m_transformIndex, 8);
}

/** ServeStartedMessage::Set @ 0x823B8E10 | size: 0x158 */
void ServeStartedMessage::Set(uint8_t playerIndex) {
    m_playerIndex = playerIndex;
    pongPlayer* player = pongnet::FindPlayer(playerIndex);
    if (pongnet::PlayerRemoteFlag(player) == 1) {
        rage_DebugLog("RemotePlayer cannot send ServeStartedMessage");
    }
    m_hit = pongnet::PlayerHitRecord(player).m_hit;
    m_time = pongnet::GetFrameTime();

    const float* position = pongnet::PlayerPosition(player);
    m_positionX = position[0];
    m_positionZ = position[2];
    const vec3& endPosition = PlaybackOf(pongnet::PlayerIndex(player))->m_endPosition;
    m_endPositionX = endPosition.x;
    m_endPositionZ = endPosition.z;

    m_isInnerIdle = IsCreatureState3Active(player) ? 1 : 0;
    m_transformIndex = static_cast<uint8_t>(GetPlayerState(player)->m_serveBlender->m_blend);
}

/** ServeStartedMessage::Use @ 0x823B9100 | size: 0x190 */
void ServeStartedMessage::Use() {
    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    if (pongnet::PlayerRemoteFlag(player) == 0) {
        rage_DebugLog("RemotePlayer cannot send ServeStartedMessage");
    }
    pongnet::PlayerHitRecord(player).SetHit(m_hit);

    GetPlayerState(player)->m_serveBlender->m_blend = m_transformIndex;

    // Both positions get the height of the player.
    const float height = pongnet::PlayerPosition(player)[1];
    alignas(16) const vec3 position = {m_positionX, height, m_positionZ, 0.0f};
    alignas(16) const vec3 secondPosition = {m_endPositionX, height, m_endPositionZ, 0.0f};
    pongPlayer_StartRemoteServe(player, m_time, position, secondPosition);
    GetRemotePlayer(player)->m_isServeResponseSuppressed = m_isInnerIdle == 0;

    const int target = EventPlayer(pongnet::PlayerIndex(player)) | kEventSendNow;
    if (IsCreatureState3Active(player) && m_isInnerIdle != 0) {
        PostEvent(msgNet::kServeStartedResponse, target);
    }
    PostEvent(msgNet::kServeStartReceived, target);
}

// ── ServeFaultMessage ───────────────────────────────────────────────────────

/** ServeFaultMessage::Read @ 0x823B93C0 | size: 0x6C */
void ServeFaultMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadU8(&m_eventArgument, 8);
    buffer.ReadS16(&m_servesThisGame);
}

/** ServeFaultMessage::Write @ 0x823B9430 | size: 0x64 */
void ServeFaultMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendUnsigned(m_eventArgument, 8);
    buffer.AppendSigned(m_servesThisGame, 16);
}

/** ServeFaultMessage::Set @ 0x823B9378 | size: 0x48 */
void ServeFaultMessage::Set(uint8_t eventArgument) {
    m_eventArgument = eventArgument;
    m_servesThisGame = static_cast<int16_t>(pongnet::MatchServesThisGame());
    m_time = pongnet::GetFrameTime();
}

/** ServeFaultMessage::Use @ 0x823B9498 | size: 0x90 */
void ServeFaultMessage::Use() {
    const int servesThisGame = pongnet::MatchServesThisGame();
    if (m_servesThisGame != servesThisGame) {
        rage_DebugLog("ignoring ServeFaultMessage game(%d) message(%d)",
                      servesThisGame, m_servesThisGame);
        return;
    }
    PostEvent(msgGame::kServeFault, pongnet::SendNowUnlessLoading(), static_cast<int32_t>(m_eventArgument));
}

// ── ServeLetMessage ─────────────────────────────────────────────────────────

/** ServeLetMessage::Read @ 0x823B9658 | size: 0x6C */
void ServeLetMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadS8(&m_playerIndex);
    buffer.ReadS16(&m_servesThisGame);
}

/** ServeLetMessage::Write @ 0x823B96C8 | size: 0x68 */
void ServeLetMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendSigned(m_playerIndex, 8);
    buffer.AppendSigned(m_servesThisGame, 16);
}

/** ServeLetMessage::Set @ 0x823B9610 | size: 0x48 */
void ServeLetMessage::Set(int8_t playerIndex) {
    m_playerIndex = playerIndex;
    m_servesThisGame = static_cast<int16_t>(pongnet::MatchServesThisGame());
    m_time = pongnet::GetFrameTime();
}

/** ServeLetMessage::Use @ 0x823B9730 | size: 0x78 */
void ServeLetMessage::Use() {
    const int servesThisGame = pongnet::MatchServesThisGame();
    if (m_servesThisGame != servesThisGame) {
        rage_DebugLog("ignoring ServeLetMessage game(%d) message(%d)",
                      servesThisGame, m_servesThisGame);
        return;
    }
    PostEvent(msgGame::kServeLet, EventPlayer(m_playerIndex));
}

// ── PlayerUpdateMessage ─────────────────────────────────────────────────────

/** PlayerUpdateMessage::Read @ 0x823B7DD8 | size: 0x80 */
void PlayerUpdateMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadU8(&m_playerIndex, 8);
    m_state.Read(buffer);
}

/** PlayerUpdateMessage::Write @ 0x823B7E58 | size: 0x5C */
void PlayerUpdateMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendUnsigned(m_playerIndex, 8);
    m_state.Write(buffer);
}

/** PlayerUpdateMessage::Use @ 0x823B7EB8 | size: 0x40 */
void PlayerUpdateMessage::Use() {
    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    if (player != nullptr) {
        pongPlayer_ReadSyncedValues(player, m_state);
    }
}

// ── PlayerMovementMessage ───────────────────────────────────────────────────

/** PlayerMovementMessage::Read @ 0x823B8110 | size: 0x130 */
void PlayerMovementMessage::Read(Buffer& buffer) {
    uint32_t present = 0;
    buffer.ReadU32(&present, 4);
    m_playerIndex = ReadBit(buffer) ? 1 : 0;
    m_position.x = ReadFloatIf(buffer, (present & 1) != 0);
    m_position.y = 0.0f;
    m_position.z = ReadFloatIf(buffer, (present & 2) != 0);
    m_input.x = ReadFloatIf(buffer, (present & 4) != 0);
    m_input.y = 0.0f;
    m_input.z = ReadFloatIf(buffer, (present & 8) != 0);
    m_placesMarker = ReadBit(buffer);
}

/** PlayerMovementMessage::Write @ 0x823B8240 | size: 0x118 */
void PlayerMovementMessage::Write(Buffer& buffer) {
    const uint32_t present = (m_position.x != 0.0f ? 1 : 0) | (m_position.z != 0.0f ? 2 : 0) |
                             (m_input.x != 0.0f ? 4 : 0) | (m_input.z != 0.0f ? 8 : 0);
    buffer.AppendUnsigned(present, 4);
    buffer.AppendUnsigned(m_playerIndex, 1);
    if (present & 1) {
        buffer.AppendFloat(m_position.x);
    }
    if (present & 2) {
        buffer.AppendFloat(m_position.z);
    }
    if (present & 4) {
        buffer.AppendFloat(m_input.x);
    }
    if (present & 8) {
        buffer.AppendFloat(m_input.z);
    }
    buffer.AppendBool(m_placesMarker);
}

/** PlayerMovementMessage::Set @ 0x823B8020 | size: 0xF0 */
void PlayerMovementMessage::Set(uint8_t playerIndex) {
    m_playerIndex = playerIndex;
    const pongCreature* creature = pongnet::GetCreature(pongnet::FindPlayer(playerIndex));
    const float* position = creature->m_instance->Position();
    m_position = {position[0], position[1], position[2]};
    m_input = {creature->m_mover->m_inputX, 0.0f, creature->m_mover->m_inputZ};
    m_placesMarker = pongnet::GetMatchLogicState() == 5;
}

/** PlayerMovementMessage::Use @ 0x823B8358 | size: 0x90 */
void PlayerMovementMessage::Use() {
    if (IsFlagIgnored()) {
        m_placesMarker = false;
    }
    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    if (player != nullptr) {
        m_position.y = pongnet::PlayerPosition(player)[1];
        pongPlayer_MoveRemotePlayer(player, AsVec3(m_position), AsVec3(m_input), m_placesMarker);
    }
}

// ── PlayerStopMessage ───────────────────────────────────────────────────────

/** PlayerStopMessage::Read @ 0x823B84D0 | size: 0xD4 */
void PlayerStopMessage::Read(Buffer& buffer) {
    uint32_t present = 0;
    buffer.ReadU32(&present, 2);
    m_playerIndex = ReadBit(buffer) ? 1 : 0;
    m_position.x = ReadFloatIf(buffer, (present & 1) != 0);
    m_position.y = 0.0f;
    m_position.z = ReadFloatIf(buffer, (present & 2) != 0);
    m_placesMarker = ReadBit(buffer);
}

/** PlayerStopMessage::Write @ 0x823B85A8 | size: 0xB0 */
void PlayerStopMessage::Write(Buffer& buffer) {
    const bool hasX = m_position.x != 0.0f;
    const bool hasZ = m_position.z != 0.0f;
    buffer.AppendUnsigned((hasX ? 1 : 0) | (hasZ ? 2 : 0), 2);
    buffer.AppendUnsigned(m_playerIndex, 1);
    if (hasX) {
        buffer.AppendFloat(m_position.x);
    }
    if (hasZ) {
        buffer.AppendFloat(m_position.z);
    }
    buffer.AppendBool(m_placesMarker);
}

/** PlayerStopMessage::Use @ 0x823B8658 | size: 0x8C */
void PlayerStopMessage::Use() {
    if (IsFlagIgnored()) {
        m_placesMarker = false;
    }
    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    if (player != nullptr) {
        m_position.y = pongnet::PlayerPosition(player)[1];
        player->HandlePlayerStop(&AsVec3(m_position), m_placesMarker);
    }
}

// ── JunkSwingStartedMessage ─────────────────────────────────────────────────

/** Read @ 0x823B5FE0, shared with PlayerTimedMessage */
void JunkSwingStartedMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadU8(&m_playerIndex, 8);
}

/** Write @ 0x823BA5F0, shared with PlayerTimedMessage */
void JunkSwingStartedMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendUnsigned(m_playerIndex, 8);
}

/** JunkSwingStartedMessage::Use @ 0x823BA640 | size: 0x98 */
void JunkSwingStartedMessage::Use() {
    float delay = 0.0f;
    if (m_startsAtOnce == 0) {
        delay = pongnet::GetFrameTime() - m_time + pongnet::GetNetworkTuning()->m_junkSwingSpeedUp;
        if (delay < 0.0f) {
            delay = 0.0f;
        }
    }
    pongRemotePlayer_StartJunkSwing(pongnet::FindPlayer(m_playerIndex), delay);
}
