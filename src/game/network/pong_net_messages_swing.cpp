/**
 * pong_net_messages_swing.cpp — SwingStartedMessage and the swing plan it carries
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_messages_rally.hpp"

#include <algorithm>
#include <cfloat>

#include "game/network/pong_net_game_access.hpp"

struct pongPlayer;

extern "C" {
void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

extern void* g_pongMatchTiming;               // @ 0x8271A2E8
extern void* g_pPongNet;                      // @ 0x8271A328 — PONGNET
extern float lbl_82606574;                    // @ 0x82606574 — base of the times in a swing plan
extern uint8_t lbl_82619990[];                // @ 0x82619990 — 0x50 bytes per player

void* pongPlayer_E3F0_p45(pongPlayer* playerState, uint32_t slot);        // @ 0x820CE3F0
void pongPlayer_7358_g(pongPlayer* target, const pongPlayer* source);     // @ 0x820D7358, copies a plan
}

// The swing plan. Its own code is in the player and animation areas.
void ph_ctor_69F8(void* plan);                                            // @ 0x820D69F8
bool pongPlayer_IsLocoStateReady(void* plan);                             // @ 0x820D6AA0
void SinglesNetworkClient_74F8_h(void* plan, rage::netBitBuffer* buffer);    // @ 0x820D74F8
void SinglesNetworkClient_7688_g(void* plan, rage::netBitBuffer* buffer);    // @ 0x820D7688

void pongPlayer_6D90_p46(void* bits, const void* sourceBits);             // @ 0x821D6D90
void pongCreature_7990_p45(void* creature, int32_t* index, void* clip);   // @ 0x820C7990
void pongCreature_79F0_p45(void* creature, uint32_t* clip, const int32_t* index);   // @ 0x820C79F0
void pongRemotePlayer_StartJunkSwing(void* player, float delay);          // @ 0x82195690
void util_4D30(void* player, float* result);                              // @ 0x82194D30
bool gdBallPredictData_2A50_g(netPlayerHitRecord* record, float mergeTime,
                              const netBallHitData* hit, bool startCorrection);   // @ 0x82282A50
void ref_PostLoadProperties_CCB0(void* remotePlayer, const float* position,
                                 const float* unk);                       // @ 0x8239CCB0

using pongnet::Field;
using pongnet::Pointer;

namespace {

constexpr int kPlanInSwingSlot = 0x20;
constexpr int kSwingSlotCount = 5;
constexpr int kPredictedBits = 0x2608;   // TimedBitSet of the ball prediction
constexpr int kPredictedHit = 0x2630;    // netBallHitData of the ball prediction
constexpr float kFrameSeconds = 1.0f / 60.0f;   // @ 0x825CAF0C

void* GetPlayerState(void* player) {
    return Pointer(Pointer(player, 0x1C4), 0xBC);
}

pongPlayer* PlanOfSlot(void* swingSlot) {
    return reinterpret_cast<pongPlayer*>(static_cast<uint8_t*>(swingSlot) + kPlanInSwingSlot);
}

/** Received hit data with this update count, null if there is none. */
HitDataMessage* FindHitData(int16_t updateCount) {
    constexpr int kFirstHit = 0xF0;
    constexpr int kHitCount = 0x1B8;
    void* hitManager = Pointer(g_pPongNet, 0x18);
    for (int index = Field<int32_t>(hitManager, kHitCount) - 1; index >= 0; --index) {
        auto* hit = static_cast<HitDataMessage*>(Pointer(hitManager, kFirstHit + index * 4));
        if (hit->m_hit.UpdateCount() == updateCount) {
            return hit;
        }
    }
    return nullptr;
}

} // namespace

/**
 * @ 0x820CE380 | size: 0x6C (was SinglesNetworkClient_E380_wrh)
 *
 * Index of the selected swing (+0x78) of a player state, -1 if it is none of
 * its slots (+0x64). With several equal slots the first one counts.
 */
int SinglesNetworkClient_E380_wrh(void* playerState) {
    const auto selected = Field<uint32_t>(playerState, 0x78);
    for (int slot = 0; slot < kSwingSlotCount; ++slot) {
        if (Field<uint32_t>(playerState, 0x64 + slot * 4) == selected) {
            return slot;
        }
    }
    return -1;
}

// ── netSwingPlan ────────────────────────────────────────────────────────────

netSwingPlan::netSwingPlan() {
    ph_ctor_69F8(m_plan);
}

bool netSwingPlan::IsReady() {
    return pongPlayer_IsLocoStateReady(m_plan);
}

void netSwingPlan::Read(PongNetMessage::Buffer& buffer) {
    SinglesNetworkClient_74F8_h(m_plan, &buffer);
    buffer.ReadBytes(m_clipIndices, sizeof(m_clipIndices));
    uint32_t isSwinging = 0;
    buffer.ReadU32(&isSwinging, 1);
    m_isSwinging = isSwinging != 0;
}

void netSwingPlan::Write(PongNetMessage::Buffer& buffer) {
    SinglesNetworkClient_7688_g(m_plan, &buffer);
    buffer.AppendBytes(m_clipIndices, sizeof(m_clipIndices));
    buffer.AppendBool(m_isSwinging);
}

// ── SwingStartedMessage ─────────────────────────────────────────────────────

/** SwingStartedMessage::Read @ 0x823B9EA8 | size: 0x16C */
void SwingStartedMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_swing.Read(buffer);
    buffer.ReadFloat(&m_hitTime);
    buffer.ReadFloat(&m_positionX);
    buffer.ReadFloat(&m_positionZ);
    buffer.ReadFloat(&m_unk16C);
    buffer.ReadFloat(&m_unk170);
    buffer.ReadS16(&m_updateCount);
    buffer.ReadU8(&m_playerIndex, 8);
    uint8_t bits = 0;
    buffer.ReadU8(&bits, 8);
    m_predictionBits.SetFromByte(bits);
    buffer.ReadFloat(&m_predictionBits.m_unk08);
    buffer.ReadU8(&m_swingSlot, 8);
    buffer.ReadU8(&m_unk185, 8);
}

/** SwingStartedMessage::Write @ 0x823BA018 | size: 0x100. m_hasPredictionBits is not sent. */
void SwingStartedMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    m_swing.Write(buffer);
    buffer.AppendFloat(m_hitTime);
    buffer.AppendFloat(m_positionX);
    buffer.AppendFloat(m_positionZ);
    buffer.AppendFloat(m_unk16C);
    buffer.AppendFloat(m_unk170);
    buffer.AppendSigned(m_updateCount, 16);
    buffer.AppendUnsigned(m_playerIndex, 8);
    buffer.AppendUnsigned(m_predictionBits.ToByte(), 8);
    buffer.AppendFloat(m_predictionBits.m_unk08);
    buffer.AppendUnsigned(m_swingSlot, 8);
    buffer.AppendUnsigned(m_unk185, 8);
}

/** SwingStartedMessage::Set @ 0x823B9B60 | size: 0x344 */
void SwingStartedMessage::Set(uint8_t playerIndex) {
    m_playerIndex = playerIndex;
    m_hasPredictionBits = false;
    m_time = pongnet::GetClock()->GetTime();
    pongPlayer_6D90_p46(&m_predictionBits,
                        &Field<uint8_t>(pongnet::GetBallPrediction(), kPredictedBits));

    void* player = pongnet::FindPlayer(m_playerIndex);
    const float* position = pongnet::PlayerPosition(player);
    m_positionX = position[0];
    m_positionZ = position[2];
    const float* secondPosition =
        &Field<float>(lbl_82619990, 0x10 + pongnet::PlayerIndex(player) * 0x50);
    m_unk16C = secondPosition[0];
    m_unk170 = secondPosition[2];

    void* state = GetPlayerState(player);
    void* selected = pongPlayer_E3F0_p45(
        static_cast<pongPlayer*>(state), static_cast<uint32_t>(SinglesNetworkClient_E380_wrh(state)));
    m_swing.m_isSwinging = selected != nullptr && Field<int32_t>(state, 0xAC) == 0;
    if (!m_swing.m_isSwinging) {
        m_hitTime = -FLT_MAX;
        m_updateCount = -1;
        return;
    }

    m_swingSlot = static_cast<uint8_t>(SinglesNetworkClient_E380_wrh(state));
    m_unk185 = static_cast<uint8_t>(Field<int32_t>(state, 0xAC));
    pongPlayer_7358_g(reinterpret_cast<pongPlayer*>(&m_swing), PlanOfSlot(Pointer(state, 0x78)));
    std::fill_n(m_swing.m_clipIndices, netSwingPlan::kClipCount, static_cast<int16_t>(-1));
    for (int clip = 0; clip < netSwingPlan::kClipCount; ++clip) {
        if (void* pointer = pongnet::FromGuest(m_swing.Clips()[clip])) {
            int32_t index = 0;
            pongCreature_7990_p45(Pointer(player, 0x1C4), &index, pointer);
            m_swing.m_clipIndices[clip] = static_cast<int16_t>(index);
        }
    }
    m_swing.StartTime() -= lbl_82606574;
    m_swing.Time84() -= lbl_82606574;

    const auto& hit = Field<netBallHitData>(pongnet::GetBallPrediction(), kPredictedHit);
    if (!hit.IsFinalized() && !hit.IsServe() && m_swing.IsReady()) {
        m_updateCount = static_cast<int16_t>(hit.UpdateCount());
    } else {
        m_updateCount = -1;
        m_hitTime = -1.0f;
    }

    if (m_swing.IsReady()) {
        float estimate = 0.0f;
        util_4D30(player, &estimate);
        float extraTime = Field<float>(player, 0x5EC);
        if (extraTime == 0.0f) {
            extraTime = Field<float>(player, 0x208);
        }
        const float matchDelay = estimate - Field<float>(g_pongMatchTiming, 0x30);
        const float frameRatio = pongnet::GetMainClock()->m_pFrameTime->m_frameTimeRatio;
        m_hitTime = frameRatio * matchDelay + pongnet::GetClock()->GetTime() + extraTime;

        nop_8240E6D0("SwingStartedMessage: local realTime hit estimate:\t\t%s",
                     pongnet::FormatTime(m_hitTime));
    }
}

/**
 * Inlined in Use. Bends the predicted path of the ball to the hit data the
 * other machine has used for its swing, if there is time left.
 */
void SwingStartedMessage::MergePrediction(void* player) {
    const float timeLeft = m_hitTime - pongnet::GetFrameTime();
    if (!(timeLeft > kFrameSeconds)) {
        return;
    }
    float mergeTime = Field<float>(pongnet::GetNetworkTuning(), 0x110);
    if (timeLeft < mergeTime) {
        mergeTime = timeLeft;
    }
    nop_8240E6D0("re-merging to non-finalized data\nrealTime difference Estimate: %s\nmerge time: %f",
                 pongnet::FormatTime(timeLeft), mergeTime);

    // The original does not check whether the data was found; 0x82282A50 then
    // gets the address 0x10.
    HitDataMessage* hit = FindHitData(m_updateCount);
    const int ownIndex = pongnet::PlayerIndex(player);
    netPlayerHitRecord* records = &pongnet::PlayerHitRecord(player) - ownIndex;
    gdBallPredictData_2A50_g(&records[ownIndex == 0 ? 1 : 0], mergeTime, &hit->m_hit, true);
}

/** SwingStartedMessage::Use @ 0x823BA118 | size: 0x3F0 */
void SwingStartedMessage::Use() {
    void* player = pongnet::FindPlayer(m_playerIndex);
    const float now = pongnet::GetClock()->GetTime();
    // The hit time on the clock that drives the ball and the swings.
    const float hitTime = (m_hitTime - now) * pongnet::GetMainClock()->m_pFrameTime->m_frameRateRatio +
                          Field<float>(g_pongMatchTiming, 0x30);
    if (!m_swing.m_isSwinging) {
        pongRemotePlayer_StartJunkSwing(player, Field<float>(pongnet::GetNetworkTuning(), 0x124));
        return;
    }

    uint32_t clips[netSwingPlan::kClipCount] = {};
    for (int clip = 0; clip < netSwingPlan::kClipCount; ++clip) {
        const int32_t index = static_cast<uint16_t>(m_swing.m_clipIndices[clip]);
        if (index != 0xFFFF) {
            pongCreature_79F0_p45(Pointer(player, 0x1C4), &clips[clip], &index);
        }
    }
    std::copy_n(clips, netSwingPlan::kClipCount, m_swing.Clips());

    if (m_swing.IsReady() && m_updateCount != -1 && !m_hasPredictionBits) {
        MergePrediction(player);
    }
    if (m_hitTime > 0.0f) {
        m_swing.StartTime() = hitTime;
        Field<float>(&pongnet::PlayerHitRecord(player), 0x164) = hitTime;
    } else {
        m_swing.StartTime() += lbl_82606574;
        if (m_swing.StartTime() <= 0.0f) {
            m_swing.StartTime() = Field<float>(g_pongMatchTiming, 0x30) + 1.0f;
        }
    }
    pongnet::PostEvent(0x3844, pongnet::EventPlayer(pongnet::PlayerIndex(player)) | pongnet::kEvent40);
    if (m_hasPredictionBits) {
        pongPlayer_6D90_p46(&Field<uint8_t>(pongnet::GetBallPrediction(), kPredictedBits),
                            &m_predictionBits);
    }

    void* state = GetPlayerState(player);
    void* swing = pongPlayer_E3F0_p45(static_cast<pongPlayer*>(state), m_swingSlot);
    Field<uint32_t>(state, 0x78) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(swing));
    pongPlayer_7358_g(PlanOfSlot(swing), reinterpret_cast<pongPlayer*>(&m_swing));
    Field<int32_t>(state, 0xAC) = m_unk185;

    // Both positions get the height of the player.
    const float height = pongnet::PlayerPosition(player)[1];
    const float position[3] = {m_positionX, height, m_positionZ};
    const float secondPosition[3] = {m_unk16C, height, m_unk170};
    void* remotePlayer = Pointer(player, 0x1F4);
    if (Field<int32_t>(remotePlayer, 0x60) == 1) {
        ref_PostLoadProperties_CCB0(remotePlayer, position, secondPosition);
    }
    pongnet::PostEvent(0x381A, pongnet::kEvent40);
}
