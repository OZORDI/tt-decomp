/**
 * pong_net_messages_rally.cpp — ball, serve and player movement messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_messages_rally.hpp"

#include <cmath>
#include <cstring>

#include "game/network/pong_net_game_access.hpp"

extern "C" {
extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

extern void* g_networkTimingObject;           // @ 0x8271A328 — PONGNET
extern float g_ballHitTime;                   // @ 0x8260657C
extern uint8_t lbl_82619990[];                // @ 0x82619990 — 0x50 bytes per player
}

bool pongPlayer_D6B8_g(void* unkBC);                                       // @ 0x820CD6B8
void SinglesNetworkClient_CE68(void* unk1F4, const float* position,
                               const float* unk);                          // @ 0x8239CE68
void PlayerMovementMessage_D258_2hr(void* unk1F4, float x, float z);       // @ 0x8239D258
void pongPlayer_5598_h(void* player, float* position, bool flag);          // @ 0x82195598
void pongPlayer_52C0_g(void* player, netDataBlock* state);                 // @ 0x821952C0
void pongPlayer_EnterServeMode(void* player);                              // @ 0x82192668
void pongRemotePlayer_StartJunkSwing(void* player, float delay);           // @ 0x82195690
void ServeStartedMessage_5728(void* player, const float* position,
                              const float* unk, float time);               // @ 0x82195728
void ServeReadyMessage_D468_fw(void* unk1F4, const float* position);       // @ 0x8239D468
void pongPlayer_D588_h(void* unk1F4, const float* position);               // @ 0x8239D588
void util_4D30(void* player, float* result);                               // @ 0x82194D30
float pongPlayer_6E40_p33(void* unk1F8, float unk, int32_t unk2);          // @ 0x821A6E40

using pongnet::Field;
using pongnet::Pointer;
using pongnet::PostEvent;
using pongnet::EventPlayer;
using pongnet::kEvent40;
using pongnet::kEvent80;

namespace {

// Game events, named after the debug output or by what the messages do.
constexpr int kEventBouncePaddleA = 3;   // msgBall::kBouncePaddleA
constexpr int kEventBouncePaddleB = 4;   // msgBall::kBouncePaddleB

// A hit that is off by more than this many tolerances is a bad prediction.
constexpr float kToleranceFactor = 1.05f;   // @ 0x82079B74

void PostBouncePaddle(int playerIndex) {
    PostEvent(playerIndex == 0 ? kEventBouncePaddleA : kEventBouncePaddleB, kEvent40 | kEvent80);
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
    return pongnet::GetNetworkMode() == 2 && pongnet::GetNetworkCoordinator() != nullptr;
}

// Fields +0x1C and +0x24 of the state object look like a pending and a current
// state; the names are not confirmed.
bool IsCreatureState3Active(void* player) {
    void* unkBC = Pointer(Pointer(player, 0x1C4), 0xBC);
    void* state = Pointer(unkBC, 0x94);
    return Field<int32_t>(state, 0x1C) == 0 && Field<int32_t>(state, 0x24) == 3;
}

} // namespace

// ── HitDataMessage ──────────────────────────────────────────────────────────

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
    static char s_text[pongnet::kTimeTextSize];   // @ 0x8271B1DC
    pongnet::FormatTime(s_text, m_estimatedHitTime);
    nop_8240E6D0("Estimated Hit Time = %s", s_text);
    m_hit.Print();
}

/** HitDataMessage::Set @ 0x823B5A50 | size: 0x104 */
void HitDataMessage::Set(uint8_t playerIndex) {
    m_playerIndex = playerIndex;
    m_time = pongnet::GetClock()->GetTime();
    void* player = pongnet::FindPlayer(m_playerIndex);
    m_hit = pongnet::PlayerHitRecord(player).m_hit;

    float unk = 0.0f;
    util_4D30(player, &unk);
    m_estimatedHitTime = pongPlayer_6E40_p33(&Field<uint8_t>(player, 0x1F8), unk, 1);
    if (m_hit.IsFinalized() && !m_hit.IsServe()) {
        PostEvent(0x3811, kEvent40);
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
        nop_8240E6D0("rejecting hit data message:\ngame number <message(%d), game(%d)>",
                     m_hit.GameCount(), gameCount);
        return false;
    }
    const int servesThisGame = pongnet::MatchServesThisGame();
    if (servesThisGame != m_hit.ServesThisGame()) {
        nop_8240E6D0("rejecting BallHitMessage:\n"
                     "total serves this game <message(%d), game(%d)>",
                     m_hit.ServesThisGame(), servesThisGame);
        return false;
    }

    void* player = pongnet::FindPlayer(m_playerIndex);
    const netBallHitData& known = pongnet::PlayerHitRecord(player).m_hit;
    if (known.RallyCount() > m_hit.RallyCount()) {
        nop_8240E6D0("rejecting hit data message:\nrally count <message(%d), game(%d)>",
                     m_hit.RallyCount(), known.RallyCount());
        return false;
    }
    if (known.RallyCount() == m_hit.RallyCount()) {
        if (known.UpdateCount() >= m_hit.UpdateCount()) {
            nop_8240E6D0("rejecting hit data message:\n"
                         "update count out of order <message(%d), game(%d)>",
                         m_hit.UpdateCount(), known.UpdateCount());
            return false;
        }
    } else if (m_hit.RallyCount() - known.RallyCount() == 1) {
        nop_8240E6D0("rally counts only differ by 1:\n<message(%d), game(%d)>",
                     m_hit.UpdateCount(), known.UpdateCount());
    }
    nop_8240E6D0("Can Use Rally Message games %d, rally count %d update %d",
                 m_hit.GameCount(), m_hit.RallyCount(), m_hit.UpdateCount());
    return true;
}

/** HitDataMessage::Use @ 0x823B5CA0 | size: 0x1B0 */
void HitDataMessage::Use() {
    void* player = pongnet::FindPlayer(m_playerIndex);
    const int playerIndex = pongnet::PlayerIndex(player);
    netPlayerHitRecord& record = pongnet::PlayerHitRecord(player);
    record.SetHit(m_hit);

    if (m_hit.IsFinalized()) {
        if (!m_hit.IsServe()) {
            PostEvent(0x3812, EventPlayer(playerIndex) | kEvent40);
        }
        record.m_unk100 = 2;
    } else if (m_hit.UpdateCount() > 0 && !m_hit.IsServe()) {
        PostEvent(0x3819, EventPlayer(playerIndex) | kEvent40);
    }

    if (pongnet::HasPendingHit(playerIndex) || !(m_estimatedHitTime >= 0.0f)) {
        return;
    }
    void* hitTiming = &Field<uint8_t>(player, 0x1F8);
    Field<FloatAverager<20>>(hitTiming, 0x151C).AddSample(m_estimatedHitTime);
    float& latest = Field<float>(hitTiming, 0x15E0);
    float& earliest = Field<float>(hitTiming, 0x15E4);
    if (m_estimatedHitTime > latest) {
        latest = m_estimatedHitTime;
    }
    if (m_estimatedHitTime < earliest) {
        earliest = m_estimatedHitTime;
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
    void* player = pongnet::FindPlayer(m_playerIndex);
    const int playerIndex = pongnet::PlayerIndex(player);
    if (pongnet::HasPendingHit(playerIndex)) {
        nop_8240E6D0("PONGNET.GetNetBallHitManager().BallAlreadyHit() %s %d", ".\\message.cpp", 683);
        return;
    }

    pongnet::Clock* clock = pongnet::GetClock();
    const float expectedTime = Field<float>(player, 0x17E0);   // -1 if not set
    if (expectedTime != -1.0f) {
        const float late = expectedTime - clock->GetTime();
        nop_8240E6D0("received BallHitMessage (which means we are late), "
                     "using message now, %f(s) late", late);
        g_ballHitTime = late;
    } else {
        const float now = clock->GetTime();
        const float tolerance = pongnet::GetHitTimeTolerance();
        float hitTime = Field<float>(player, 0x1724);
        if (!pongnet::PlayerHitRecord(player).m_hit.IsFinalized()) {
            hitTime += tolerance * 2.0f;
        }
        if (now <= hitTime) {
            char hitTimeText[64];
            char nowText[64];
            pongnet::FormatTime(hitTimeText, hitTime);
            pongnet::FormatTime(nowText, now);
            nop_8240E6D0("Avg Time (%s) not elapsed yet (%s), reinserting HitMessage",
                         hitTimeText, nowText);
            HitMessage* copy = Allocate();
            copy->Set(m_playerIndex, pongnet::GetHitTimeTolerance() * 2.0f + now);
            pongnet::QueueMessage(pongnet::GetClock(), copy);
            return;
        }

        const float difference = hitTime - now;
        if (std::fabs(difference) <= tolerance * kToleranceFactor) {
            g_ballHitTime = 0.0f;
        } else {
            if (std::fabs(difference) >= 1.0f) {
                nop_8240E6D0("Really bad prediction %f(s)", difference);
            }
            g_ballHitTime = difference;
        }
    }
    nop_8240E6D0("sending msgBall::kBouncePaddle%s from %s", PaddleName(playerIndex), "HitMessage::Use");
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
    void* player = pongnet::FindPlayer(playerIndex);
    m_rallyCount = pongnet::PlayerHitRecord(player).m_hit.RallyCount();
    m_servesThisGame = static_cast<int16_t>(pongnet::MatchServesThisGame());
}

/** BallHitMessage::CanUse @ 0x823B66E8 | size: 0xFC — see HitDataMessage::CanUse */
bool BallHitMessage::CanUse() const {
    const int gameCount = pongnet::MatchGameCount();
    if (gameCount != m_gameCount) {
        nop_8240E6D0("rejecting BallHitMessage:\ngame number <message(%d), game(%d)>",
                     m_gameCount, gameCount);
        return false;
    }
    const int servesThisGame = pongnet::MatchServesThisGame();
    if (servesThisGame != m_servesThisGame) {
        nop_8240E6D0("rejecting BallHitMessage:\n"
                     "total serves this game <message(%d), game(%d)>",
                     m_servesThisGame, servesThisGame);
        return false;
    }
    void* player = pongnet::FindPlayer(m_playerIndex);
    const uint16_t knownRallyCount = pongnet::PlayerHitRecord(player).m_hit.RallyCount();
    if (knownRallyCount > m_rallyCount) {
        nop_8240E6D0("rejecting BallHitMessage:\nrally count <message(%d), game(%d)>",
                     m_rallyCount, knownRallyCount);
        return false;
    }
    return true;
}

/** BallHitMessage::Use @ 0x823B6588 | size: 0x70 */
void BallHitMessage::Use() {
    const int playerIndex = pongnet::PlayerIndex(pongnet::FindPlayer(m_playerIndex));
    g_ballHitTime = 0.0f;
    nop_8240E6D0("sending msgBall::kBouncePaddle from %s", "BallHitMessage::Use");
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
    void* player = pongnet::FindPlayer(m_playerIndex);
    const int playerIndex = pongnet::PlayerIndex(player);
    netPlayerHitRecord& record = pongnet::PlayerHitRecord(player);
    record.SetHit(m_hit);
    if (!m_hit.IsServe()) {
        PostEvent(0x3819, EventPlayer(playerIndex) | kEvent40);
        PostEvent(0x3812, EventPlayer(playerIndex) | kEvent40);
        record.m_unk100 = 2;
    }

    const float late = pongnet::GetClock()->GetTime() - m_time;
    if (std::fabs(late) <= pongnet::GetHitTimeTolerance() * kToleranceFactor) {
        g_ballHitTime = 0.0f;
    } else {
        if (std::fabs(late) >= 1.0f) {
            nop_8240E6D0("message arrived late %f(s)", late);
        }
        g_ballHitTime = late;
    }
    nop_8240E6D0("sending msgBall::kBouncePaddle%s from %s", PaddleName(playerIndex),
                 "SpectatorBallHitMessage::Use");
    PostBouncePaddle(playerIndex);
}

// ── ServeUnlockMessage ──────────────────────────────────────────────────────

/** ServeUnlockMessage::Print @ 0x823B6C90 | size: 0x3C */
void ServeUnlockMessage::Print() {
    nop_8240E6D0("unlocking serve %s", pongnet::FormatCurrentTime());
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
    buffer.ReadU16(&m_unk0C, 16);
}

/** RemoteServeReadyMessage::Write @ 0x823B6F20 | size: 0x60 */
void RemoteServeReadyMessage::Write(Buffer& buffer) {
    PlayerTimedMessage::Write(buffer);
    buffer.AppendUnsigned(m_unk0C, 16);
}

/** RemoteServeReadyMessage::Print @ 0x823B6E98 | size: 0x3C */
void RemoteServeReadyMessage::Print() {
    nop_8240E6D0("Remote Player Is Ready To Serve %s", pongnet::FormatCurrentTime());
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
        const int state = Field<int32_t>(pongnet::GetNetworkCoordinator(), 0x0C);
        if (state == 0x1A) {
            PostEvent(0x2804, kEvent40, int32_t{-1});
        } else if (state >= 0x17 && state <= 0x19) {
            PostEvent(0x3823, kEvent40, static_cast<int32_t>(m_playerIndex));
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
    void* player = pongnet::FindPlayer(m_playerIndex);
    alignas(16) const float position[4] = {
        m_positionX, pongnet::PlayerPosition(player)[1], m_positionZ, 0.0f};
    ServeReadyMessage_D468_fw(Pointer(player, 0x1F4), position);
}

// ── ServeAbortMessage ───────────────────────────────────────────────────────

/** ServeAbortMessage::Use @ 0x823B8CC8 | size: 0x58 */
void ServeAbortMessage::Use() {
    void* player = pongnet::FindPlayer(m_playerIndex);
    alignas(16) float position[4];
    std::memcpy(position, pongnet::PlayerPosition(player), sizeof(position));
    pongPlayer_D588_h(Pointer(player, 0x1F4), position);
}

// ── ServeStartedMessage ─────────────────────────────────────────────────────

/** ServeStartedMessage::Read @ 0x823B8F68 | size: 0xE8 */
void ServeStartedMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_hit.Read(buffer);
    buffer.ReadFloat(&m_positionX);
    buffer.ReadFloat(&m_positionZ);
    buffer.ReadFloat(&m_unkD8);
    buffer.ReadFloat(&m_unkDC);
    buffer.ReadU8(&m_playerIndex, 8);
    buffer.ReadU8(&m_unkE1, 8);
    buffer.ReadU8(&m_unkE2, 8);
}

/** ServeStartedMessage::Write @ 0x823B9050 | size: 0xAC */
void ServeStartedMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    m_hit.Write(buffer);
    buffer.AppendFloat(m_positionX);
    buffer.AppendFloat(m_positionZ);
    buffer.AppendFloat(m_unkD8);
    buffer.AppendFloat(m_unkDC);
    buffer.AppendUnsigned(m_playerIndex, 8);
    buffer.AppendUnsigned(m_unkE1, 8);
    buffer.AppendUnsigned(m_unkE2, 8);
}

/** ServeStartedMessage::Set @ 0x823B8E10 | size: 0x158 */
void ServeStartedMessage::Set(uint8_t playerIndex) {
    m_playerIndex = playerIndex;
    void* player = pongnet::FindPlayer(playerIndex);
    if (pongnet::PlayerRemoteFlag(player) == 1) {
        nop_8240E6D0("RemotePlayer cannot send ServeStartedMessage");
    }
    m_hit = pongnet::PlayerHitRecord(player).m_hit;
    m_time = pongnet::GetFrameTime();

    const float* position = pongnet::PlayerPosition(player);
    m_positionX = position[0];
    m_positionZ = position[2];
    const float* secondPosition =
        &Field<float>(lbl_82619990, 0x10 + pongnet::PlayerIndex(player) * 0x50);
    m_unkD8 = secondPosition[0];
    m_unkDC = secondPosition[2];

    m_unkE1 = IsCreatureState3Active(player) ? 1 : 0;
    void* unkBC = Pointer(Pointer(player, 0x1C4), 0xBC);
    m_unkE2 = static_cast<uint8_t>(Field<int32_t>(Pointer(unkBC, 0x80), 0x28));
}

/** ServeStartedMessage::Use @ 0x823B9100 | size: 0x190 */
void ServeStartedMessage::Use() {
    void* player = pongnet::FindPlayer(m_playerIndex);
    if (pongnet::PlayerRemoteFlag(player) == 0) {
        nop_8240E6D0("RemotePlayer cannot send ServeStartedMessage");
    }
    pongnet::PlayerHitRecord(player).SetHit(m_hit);

    void* unkBC = Pointer(Pointer(player, 0x1C4), 0xBC);
    Field<int32_t>(Pointer(unkBC, 0x80), 0x28) = m_unkE2;

    // Both positions get the height of the player.
    const float height = pongnet::PlayerPosition(player)[1];
    alignas(16) const float position[4] = {m_positionX, height, m_positionZ, 0.0f};
    alignas(16) const float secondPosition[4] = {m_unkD8, height, m_unkDC, 0.0f};
    ServeStartedMessage_5728(player, position, secondPosition, m_time);
    Field<bool>(Pointer(player, 0x1F4), 0x168) = m_unkE1 == 0;

    const int target = EventPlayer(pongnet::PlayerIndex(player)) | kEvent40;
    if (IsCreatureState3Active(player) && m_unkE1 != 0) {
        PostEvent(0x380C, target);
    }
    PostEvent(0x3829, target);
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
        nop_8240E6D0("ignoring ServeFaultMessage game(%d) message(%d)",
                     servesThisGame, m_servesThisGame);
        return;
    }
    PostEvent(0x824, pongnet::EventTargetUnlessState8(), static_cast<int32_t>(m_eventArgument));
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
        nop_8240E6D0("ignoring ServeLetMessage game(%d) message(%d)",
                     servesThisGame, m_servesThisGame);
        return;
    }
    PostEvent(0x823, EventPlayer(m_playerIndex));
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
    void* player = pongnet::FindPlayer(m_playerIndex);
    if (player != nullptr) {
        pongPlayer_52C0_g(player, &m_state);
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
    m_unk20.x = ReadFloatIf(buffer, (present & 4) != 0);
    m_unk20.y = 0.0f;
    m_unk20.z = ReadFloatIf(buffer, (present & 8) != 0);
    m_unk31 = ReadBit(buffer);
}

/** PlayerMovementMessage::Write @ 0x823B8240 | size: 0x118 */
void PlayerMovementMessage::Write(Buffer& buffer) {
    const float values[] = {m_position.x, m_position.z, m_unk20.x, m_unk20.z};
    uint32_t present = 0;
    for (int index = 0; index < 4; ++index) {
        if (values[index] != 0.0f) {
            present |= 1u << index;
        }
    }
    buffer.AppendUnsigned(present, 4);
    buffer.AppendUnsigned(m_playerIndex, 1);
    for (float value : values) {
        if (value != 0.0f) {
            buffer.AppendFloat(value);
        }
    }
    buffer.AppendBool(m_unk31);
}

/** PlayerMovementMessage::Set @ 0x823B8020 | size: 0xF0 */
void PlayerMovementMessage::Set(uint8_t playerIndex) {
    m_playerIndex = playerIndex;
    void* unk1C4 = Pointer(pongnet::FindPlayer(playerIndex), 0x1C4);
    void* unkA8 = Pointer(unk1C4, 0xA8);
    m_position = Field<Vector>(Pointer(unk1C4, 0xA4), 0x40);
    m_unk20.x = Field<float>(unkA8, 0x30);
    m_unk20.y = 0.0f;
    m_unk20.z = Field<float>(unkA8, 0x34);

    void* coordinator = pongnet::GetNetworkCoordinator();
    m_unk31 = pongnet::GetNetworkMode() == 0 && coordinator != nullptr &&
              Field<int32_t>(coordinator, 0x0C) == 5;
}

/**
 * PlayerMovementMessage_54B0_h @ 0x821954B0 | size: 0xE4
 *
 * Moves a remote player. Its counterpart for PlayerStopMessage is 0x82195598,
 * pongPlayer::SendServeOrMovementMessage.
 */
void PlayerMovementMessage_54B0_h(void* player, float* position, float* unk, uint8_t flag) {
    void* unk1F4 = Pointer(player, 0x1F4);
    if (!Field<bool>(unk1F4, 0x16B)) {
        if (flag != 0) {
            PlayerMovementMessage_D258_2hr(unk1F4, position[0], position[2]);
        }
        return;
    }
    void* unk1C4 = Pointer(player, 0x1C4);
    if (pongPlayer_D6B8_g(Pointer(unk1C4, 0xBC))) {
        return;
    }
    void* unkA8 = Pointer(unk1C4, 0xA8);
    Field<float>(unkA8, 0x20) = 0.0f;
    Field<float>(unkA8, 0x24) = 0.0f;
    Field<uint8_t>(unkA8, 0x40) |= 0x10;
    SinglesNetworkClient_CE68(unk1F4, position, unk);
}

/** PlayerMovementMessage::Use @ 0x823B8358 | size: 0x90 */
void PlayerMovementMessage::Use() {
    if (IsFlagIgnored()) {
        m_unk31 = false;
    }
    void* player = pongnet::FindPlayer(m_playerIndex);
    if (player != nullptr) {
        m_position.y = pongnet::PlayerPosition(player)[1];
        PlayerMovementMessage_54B0_h(player, &m_position.x, &m_unk20.x, m_unk31);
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
    m_unk21 = ReadBit(buffer);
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
    buffer.AppendBool(m_unk21);
}

/** PlayerStopMessage::Use @ 0x823B8658 | size: 0x8C */
void PlayerStopMessage::Use() {
    if (IsFlagIgnored()) {
        m_unk21 = false;
    }
    void* player = pongnet::FindPlayer(m_playerIndex);
    if (player != nullptr) {
        m_position.y = pongnet::PlayerPosition(player)[1];
        pongPlayer_5598_h(player, &m_position.x, m_unk21);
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
    if (m_unk09 == 0) {
        void* unk04 = Pointer(g_networkTimingObject, 0x04);
        delay = pongnet::GetFrameTime() - m_time + Field<float>(unk04, 0x124);
        if (delay < 0.0f) {
            delay = 0.0f;
        }
    }
    pongRemotePlayer_StartJunkSwing(pongnet::FindPlayer(m_playerIndex), delay);
}
