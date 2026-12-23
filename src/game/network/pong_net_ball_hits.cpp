/**
 * pong_net_ball_hits.cpp — hits of the ball that the network code keeps track of
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_ball_hits.hpp"

#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_messages_rally.hpp"
#include "game/network/pong_remote_player.hpp"

extern "C" {
void nop_8240E6D0(const char* format, ...);       // @ 0x8240E6D0 — debug print, empty in retail
extern void* g_pongMatchTiming;                   // @ 0x8271A2E8 — match clock
}

int GetPlayerID(void* message, uint32_t reportError);    // @ 0x8225E408

namespace pongnet {

// ── netBallHitRecord ────────────────────────────────────────────────────────

netBallHitRecord::Pool* netBallHitRecord::s_pPool = nullptr;

/** netBallHitRecord::Free @ 0x823D00C8 | size: 0x6C */
void netBallHitRecord::Free() {
    s_pPool->Free(this);
}

// ── PongBallHitDataStack ────────────────────────────────────────────────────

/** PongBallHitDataStack::Insert @ 0x823D0220 | size: 0x114. A record older than all others is lost. */
void PongBallHitDataStack::Insert(netBallHitRecord* record) {
    const uint16_t updateCount = record->m_hit.UpdateCount();
    if (m_count == 0 || m_records[m_count - 1]->m_hit.UpdateCount() < updateCount) {
        Push(record);
        return;
    }
    for (int index = m_count - 1; index >= 0; --index) {
        if (m_records[index]->m_hit.UpdateCount() > updateCount) {
            for (int moved = m_count; moved > index; --moved) {
                m_records[moved] = m_records[moved - 1];
            }
            m_records[index] = record;
            ++m_count;
            return;
        }
    }
    nop_8240E6D0("PongBallHitDataStack::Insert failed");
}

/** PongBallHitDataStack::Clear @ 0x823D0338 | size: 0xAC */
void PongBallHitDataStack::Clear() {
    while (netBallHitRecord* record = Pop()) {
        record->m_time = -FLT_MAX;
        record->m_playerIndex = -1;
        record->m_unk04 = 0;
        m_onRemove.Invoke(record);
    }
}

// ── Events ──────────────────────────────────────────────────────────────────

/** EventBase::Reset @ 0x823CF590 | size: 0x18 */
void EventBase::Reset() {
    m_time = -1.0f;
    m_playerIndex = -1;
}

/** EventSwingStart::Reset @ 0x823CF5A8 | size: 0x20 */
void EventSwingStart::Reset() {
    EventBase::Reset();
    m_isFromHit = false;
}

void EventBase::CopyFrom(const EventBase& other) {
    m_time = other.m_time;
    m_playerIndex = other.m_playerIndex;
}

void EventSwingStart::CopyFrom(const EventSwingStart& other) {
    EventBase::CopyFrom(other);
    m_isFromHit = other.m_isFromHit;
}

template <class Event>
typename NetEventList<Event>::Node* NetEventList<Event>::RemoveFirst() {
    Node* node = m_pFirst;
    if (node != nullptr) {
        m_pFirst = node->m_pNext;
        if (m_pFirst == nullptr) {
            m_pLast = nullptr;
        }
        --m_count;
        node->m_pNext = nullptr;
    }
    return node;
}

/*
 * NetEventList<Event>, one copy for each kind of event:
 *
 *   function      EventBase               EventSwingStart
 *   constructor   inlined                 0x823D0618 | size: 0xC8
 *   Add           0x823D03E8 | size: 0x134    0x823D06E0 | size: 0x13C
 *   Clear         0x823D0520 | size: 0xF4     0x823D0820 | size: 0xF4
 */
template <class Event>
void NetEventList<Event>::Add(const Event& event) {
    Node* node = m_pool.Allocate();
    if (node == nullptr) {
        node = RemoveFirst();
    }
    node->m_event.CopyFrom(event);
    if (m_pLast != nullptr) {
        m_pLast->m_pNext = node;
    } else {
        m_pFirst = node;
    }
    m_pLast = node;
    ++m_count;
}

template <class Event>
void NetEventList<Event>::Clear() {
    while (Node* node = RemoveFirst()) {
        m_pool.Free(node);
    }
}

template class NetEventList<EventBase>;
template class NetEventList<EventSwingStart>;

// ── NetBallHitManager ───────────────────────────────────────────────────────

namespace {

// Game events. The names say what the handler does with them; the first two are
// posted by the player code.
enum GameEvent : uint16_t {
    kBallHitByPlayer0 = 0x0003,
    kBallHitByPlayer1 = 0x0004,
    kRallyReset = 0x0844,
    kSwingChosen = 0x380B,
    kHitFinalized = 0x380F,
    kHitUpdated = 0x3810,
};

constexpr float kUnknownTime = -1.0f;             // @ 0x825C5938
constexpr float kSecondsPerFrame = 1.0f / 30.0f;   // @ 0x82079BB8

/** Part of the clip that an animation state plays. */
struct animationClip {
    uint8_t m_unk00[0x1C];
    int32_t m_frame;              // +0x1C
};

/**
 * Time of a frame of the animation in the recovery state of a player (0x80 of
 * the player state). False if it plays none. That the frame is the one of the
 * hit follows only from where the result is stored.
 */
bool GetRecoveryHitTime(int playerIndex, float* time) {
    void* recovery = GetPlayer(playerIndex)->m_pOpponent->m_pPlayerState->m_pRecoveryState;
    auto* clip = static_cast<animationClip*>(Pointer(recovery, 0x24));
    if (clip == nullptr) {
        return false;
    }
    *time = static_cast<float>(clip->m_frame) * kSecondsPerFrame + Field<float>(recovery, 0x30);
    return true;
}

}  // namespace

/** NetBallHitManager::NetBallHitManager @ 0x823CF5C8 | size: 0x1BC */
NetBallHitManager::NetBallHitManager() {
    static const auto freeRecord = [](netBallHitRecord* record) { record->Free(); };
    using FreeFunction = void (*)(netBallHitRecord*);
    const netCallback onRemove{nullptr, reinterpret_cast<void*>(static_cast<FreeFunction>(freeRecord)),
                               nullptr, netCallback::kWithEvent};
    m_receivedHits.m_onRemove = onRemove;
    m_ownHits.m_onRemove = onRemove;
}

/** NetBallHitManager::~NetBallHitManager @ 0x823CF788 | size: 0x88 */
NetBallHitManager::~NetBallHitManager() {
    Reset();
}

/** NetBallHitManager::CreateRecord @ 0x823D0138 | size: 0xE4 */
netBallHitRecord* NetBallHitManager::CreateRecord(int playerIndex) {
    netBallHitRecord* record = netBallHitRecord::s_pPool->Allocate();
    if (record == nullptr) {
        nop_8240E6D0("NetBallHitManagerFreeList::Get() failed");   // the original goes on, too
    }
    record->m_time = Field<float>(g_pongMatchTiming, 0x30);
    record->m_playerIndex = playerIndex;
    record->m_hit = lbl_8261A3D0[playerIndex].m_hit;
    return record;
}

void NetBallHitManager::ClearRecords() {
    m_receivedHits.Clear();
    m_ownHits.Clear();
}

/** NetBallHitManager::Reset @ 0x823CF810 | size: 0x68 */
void NetBallHitManager::Reset() {
    ClearRecords();
    m_hitTime = 0.0f;
    m_hits.Clear();
    m_swings.Clear();
    m_sampleTimer = 0.0f;
    m_isSampleDue = false;
}

void NetBallHitManager::AddHit(int playerIndex) {
    EventBase hit;
    hit.m_time = GetClock()->GetTime();
    hit.m_playerIndex = playerIndex;
    m_hits.Add(hit);
}

void NetBallHitManager::AddSwing(int playerIndex, bool isFromHit) {
    EventSwingStart swing;
    swing.m_time = GetClock()->GetTime();
    swing.m_playerIndex = playerIndex;
    swing.m_isFromHit = isFromHit;
    m_swings.Add(swing);
}

/** NetBallHitManager::OnEvent @ 0x823CF878 | size: 0x424 */
bool NetBallHitManager::OnEvent(const pongGameEvent& event) {
    const auto getPlayer = [&event] { return GetPlayerID(const_cast<pongGameEvent*>(&event), 1); };

    switch (event.m_id) {
    case kSwingChosen:
        ClearRecords();
        m_ownHits.Push(CreateRecord(getPlayer()));
        if (!GetRecoveryHitTime(getPlayer(), &m_hitTime)) {
            m_hitTime = kUnknownTime;
        }
        AddSwing(getPlayer(), false);
        return true;

    case kHitFinalized:
        ClearRecords();
        if (pongPlayer* player = GetPlayer(getPlayer()); player->IsLocomotionReady()) {
            float hitTime = 0.0f;
            player = GetPlayer(getPlayer());
            pongPlayer_GetHitTime(player, &hitTime);
            m_hitTime = pongPlayer_EstimateHitTime(&Field<uint8_t>(player, 0x1F8), hitTime, 1);
            AddSwing(getPlayer(), false);
        } else {
            m_hitTime = kUnknownTime;
        }
        m_isSampleDue = true;
        m_sampleTimer = 0.99f;
        return true;

    case kBallHitByPlayer0:
        AddHit(0);
        return true;

    case kBallHitByPlayer1:
        AddHit(1);
        return true;

    case kHitUpdated:
        if (!m_isSampleDue) {
            return false;
        }
        m_ownHits.Push(CreateRecord(getPlayer()));
        return true;

    case kRallyReset:
        m_hits.Clear();
        m_swings.Clear();
        return true;

    default:
        return false;
    }
}

/** NetBallHitManager::OnMessage @ 0x823CFCA0 | size: 0x424 */
bool NetBallHitManager::OnMessage(int32_t messageType, int playerIndex) {
    constexpr int kExpectedHitTime = 0x17E0;    // of a player
    constexpr int kSwingDelay = 0x11C;          // of the match settings

    if (messageType == HitDataMessage::s_type.m_id) {
        if (m_hitTime == kUnknownTime) {
            m_hitTime = Field<float>(GetPlayer(playerIndex), kExpectedHitTime);
        }
        m_receivedHits.Insert(CreateRecord(playerIndex));
        const bool hasSwing = m_swings.IsLastOf(playerIndex);
        if (m_hits.IsLastOf(playerIndex)) {
            if (hasSwing) {
                PostEvent(0x381B, EventPlayer(playerIndex) | kEvent40);
            }
        } else if (!hasSwing) {
            AddSwing(playerIndex, true);
            PostEvent(0x384C, EventPlayer(playerIndex) | kEvent40);
        }
        PostEvent(0x2A, kEvent40);
        return true;
    }

    if (messageType == ServeStartedMessage::s_type.m_id) {
        ClearRecords();
        m_receivedHits.Insert(CreateRecord(playerIndex));
        GetRecoveryHitTime(playerIndex, &m_hitTime);
        AddSwing(playerIndex, false);
        PostEvent(0x2A, kEvent40);
        return true;
    }

    if (messageType == SwingStartedMessage::s_type.m_id) {
        ClearRecords();
        if (GetPlayer(playerIndex)->IsLocomotionReady()) {
            if (m_hitTime != kUnknownTime) {
                const float lastHitTime =
                    m_hits.m_pLast != nullptr ? m_hits.m_pLast->m_event.m_time : kUnknownTime;
                m_hitTime = Field<float>(GetMatchSettings(), kSwingDelay) * 2.0f + lastHitTime;
            }
            PostEvent(0x2A, kEvent40);
            AddSwing(playerIndex, false);
        } else {
            m_hitTime = kUnknownTime;
            PostEvent(0x2B, kEvent40);
        }
        m_sampleTimer = 0.0f;
        return true;
    }
    return false;
}

void NetBallHitManager::UpdateSampleTimer(float samplesPerSecond, float frameLength) {
    const auto previous = static_cast<int32_t>(m_sampleTimer);
    m_sampleTimer = samplesPerSecond * frameLength + m_sampleTimer;
    m_isSampleDue = previous < static_cast<int32_t>(m_sampleTimer);
}

} // namespace pongnet
