/**
 * pong_network.cpp — session functions of the network code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The other parts of the network code:
 *   pong_network_classes.cpp      NetworkClient, LogicNetworkClient
 *   pong_net_messages_*.cpp       the network messages
 *   pong_net_message*.cpp         their base class, pools and data types
 *   pong_net_state_machine.cpp    NetDataQuery, NetStateSync
 *   pong_net_ack.cpp, _averager.cpp, _events.cpp
 *   pong_network_props.cpp        plrPropMgr
 *   pong_network_helpers.cpp      functions of other classes
 *
 * The session objects are read by offset. Pointers in them are 32-bit guest
 * addresses.
 */
#include "game/network/pong_network.hpp"

#include <cfloat>
#include <cstring>

#include "game/drill/training_hud_values.hpp"
#include "game/network/msg_xact.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_spectator_client.hpp"

using pongnet::Field;
using pongnet::FindGamerConnection;
using pongnet::FromGuest;
using pongnet::Pointer;
using rage::netBitBuffer;

extern "C" {
extern void* g_pPongNet;              // PONGNET @ 0x8271A328
extern uint8_t lbl_825DEEB0[];        // type descriptor of rage::snGamer
extern uint8_t lbl_825DEECC[];        // type descriptor of Gamer
}

// @ 0x82430978 — __RTDynamicCast, see net_io_dynamic_cast.cpp
void* rlEvent_Init(void* object, int sourceOffset, void* sourceType, void* targetType,
                   int isReference);
bool net_6BA0_fw(void* query, void* address, void* sessionInfo);   // @ 0x82426BA0, starts a QoS query
void snSession_Detach(void* query);                                // @ 0x82426C98, polls a QoS query

namespace {

// ── members of a session ────────────────────────────────────────────────────

/** Node of the red-black tree of a session's members. */
struct GamerNode {
    uint32_t m_pGamer;            // +0x00
    uint32_t m_unk04;             // +0x04
    uint32_t m_pLeft;             // +0x08
    uint32_t m_pRight;            // +0x0C
    uint32_t m_parentAndColor;    // +0x10  the color is in bit 0

    static GamerNode* At(uint32_t address) { return static_cast<GamerNode*>(FromGuest(address)); }
    GamerNode* Parent() const { return At(m_parentAndColor & ~1u); }

    static GamerNode* Leftmost(GamerNode* node) {
        while (node != nullptr && node->m_pLeft != 0) {
            node = At(node->m_pLeft);
        }
        return node;
    }

    static GamerNode* First(void* session) {
        return Leftmost(static_cast<GamerNode*>(Pointer(session, 0xEAC)));
    }

    /** @ 0x8236C838 | size: 0x68 */
    GamerNode* Next() {
        if (m_pRight != 0) {
            return Leftmost(At(m_pRight));
        }
        GamerNode* node = this;
        GamerNode* parent = Parent();
        while (parent != nullptr && At(parent->m_pRight) == node) {
            node = parent;
            parent = node->Parent();
        }
        return parent;
    }
};

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Sessions
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UpdateSessionPings @ 0x822FDDC0 | size: 0x150
 *
 * Measures the connection to every session the search found. Returns false while
 * a result is missing. `self` is the object that shows the list of sessions; it
 * keeps an {index, latency} entry for each of them, probably to sort them.
 */
bool UpdateSessionPings(void* self) {
    // In the session manager
    constexpr int kSessionInfos = 0x12570, kSessionInfoSize = 0x180, kSessionAddress = 0x3C;
    constexpr int kSessionCount = 0x17050;
    constexpr int kQueries = 0x17058, kQuerySize = 0x68, kQueryResults = 0x1C;
    constexpr int kReports = 0x184A8, kReportSize = 0x14;
    // In self
    constexpr int kEntries = 0x15C4, kEntrySize = 8;
    constexpr int kSkipReports = 0x1754;
    constexpr int kLatencyUnknown = 999999;

    void* manager = pongnet::GetSessionManager();
    for (int i = 0; i < Field<int32_t>(manager, kSessionCount); ++i) {
        void* query = &Field<uint8_t>(manager, kQueries + i * kQuerySize);
        if (Field<uint32_t>(query, kQueryResults) == 0) {
            void* info = &Field<uint8_t>(manager, kSessionInfos + i * kSessionInfoSize);
            net_6BA0_fw(query, &Field<uint8_t>(info, kSessionAddress), info);
        }
        snSession_Detach(query);
    }

    for (int i = 0; i < Field<int32_t>(manager, kSessionCount); ++i) {
        if (Field<bool>(self, kSkipReports)) {
            return true;
        }
        void* report = &Field<uint8_t>(manager, kReports + i * kReportSize);
        const bool succeeded = Field<bool>(report, 0x10);
        const bool isDone = Field<bool>(report, 0x11);
        if (!isDone) {
            return false;
        }
        const uint32_t roundTripTime = Field<uint32_t>(report, 0x04);   // median, milliseconds
        void* entry = &Field<uint8_t>(self, kEntries + i * kEntrySize);
        Field<int32_t>(entry, 0) = i;
        Field<int32_t>(entry, 4) =
            succeeded ? static_cast<int32_t>(roundTripTime >> 1) : kLatencyUnknown;
    }
    return true;
}

/**
 * SendToOtherSessionMembers @ 0x823A87E8 | size: 0x150
 *
 * Sends a message to the members of session 1 that are not in session 0. The
 * original is made for LeaveSpectatorSessionMessage and takes the type from there.
 */
void SendToOtherSessionMembers(PongNetMessage& message) {
    constexpr int kGamerId = 0x60;

    void* match = pongnet::GetSession(0);
    void* session = pongnet::GetSession(1);
    if (session == nullptr) {
        return;   // the original reads address 0xEAC
    }
    for (GamerNode* node = GamerNode::First(session); node != nullptr; node = node->Next()) {
        void* gamer = rlEvent_Init(FromGuest(node->m_pGamer), 0, lbl_825DEEB0, lbl_825DEECC, 0);
        if (pongnet::IsGamerInSession(match, Field<netGamerId>(gamer, kGamerId))) {
            continue;
        }
        const int connection = FindGamerConnection(gamer);
        if (connection == pongnet::kNoConnection) {
            continue;
        }
        netBitBuffer buffer;
        pongnet::WriteMessage(buffer, message);
        pongnet::QueueMessage(connection, buffer, pongnet::kSendReliable, nullptr);
        buffer.Clear();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Connection settings of the session members
// ─────────────────────────────────────────────────────────────────────────────

namespace {

/** Gamer of a node of the member tree. */
void* NodeGamer(const GamerNode* node) {
    return rlEvent_Init(FromGuest(node->m_pGamer), 0, lbl_825DEEB0, lbl_825DEECC, 0);
}

void* LocalGamerOf(void* manager) {
    constexpr int kGamers = 0x18DA0, kGamerSize = 0xAE0, kMaxLocalGamers = 4;
    const auto index = static_cast<uint32_t>(pongnet::GetLocalGamerIndex());
    return index < kMaxLocalGamers ? &Field<uint8_t>(manager, kGamers + static_cast<int>(index) * kGamerSize)
                                   : nullptr;
}

constexpr int kRolePlayer = 0;
constexpr int kRoleSpectator = 1;

void SetGamerPolicies(void* gamer, bool isSpectator) {
    const int connection = FindGamerConnection(gamer);
    if (connection != pongnet::kNoConnection) {
        pongnet::PongNet::Get()->SetConnectionPolicies(connection, isSpectator);
    }
}

} // namespace

/** SetSpectatedPolicies @ 0x823B3068 | size: 0x118 — for all other members of session 1 */
void SetSpectatedPolicies(void* manager) {
    void* localGamer = LocalGamerOf(manager);
    for (GamerNode* node = GamerNode::First(pongnet::GetSession(1)); node != nullptr; node = node->Next()) {
        void* gamer = NodeGamer(node);
        if (gamer != localGamer) {
            SetGamerPolicies(gamer, true);
        }
    }
}

/** SetMatchPolicies @ 0x823B3180 | size: 0x1A0 — for all members of session 0 */
void SetMatchPolicies(void* manager) {
    void* localGamer = LocalGamerOf(manager);
    for (GamerNode* node = GamerNode::First(pongnet::GetSession(0)); node != nullptr; node = node->Next()) {
        void* gamer = NodeGamer(node);
        const bool isPlayer = gamer != localGamer && pongnet::GetGamerValue(gamer, pongnet::kGamerRole) != kRoleSpectator;
        SetGamerPolicies(gamer, !isPlayer);
    }
}

/** SetSpectatorPolicies @ 0x823B3320 | size: 0x158 — for members of session 1 that are not in session 0 */
void SetSpectatorPolicies(void* manager) {
    constexpr int kGamerId = 0x60;
    void* localGamer = LocalGamerOf(manager);
    for (GamerNode* node = GamerNode::First(pongnet::GetSession(1)); node != nullptr; node = node->Next()) {
        void* gamer = NodeGamer(node);
        if (gamer != localGamer &&
            !pongnet::IsGamerInSession(pongnet::GetSession(0), Field<netGamerId>(gamer, kGamerId))) {
            SetGamerPolicies(gamer, true);
        }
    }
}

/** SetMemberPolicies @ 0x823B2FD8 | size: 0x90 — a method of the session manager */
void SetMemberPolicies(void* manager) {
    if (pongnet::GetGamerValue(LocalGamerOf(manager), pongnet::kGamerRole) != kRolePlayer) {
        SetSpectatedPolicies(manager);
    } else {
        SetMatchPolicies(manager);
        SetSpectatorPolicies(manager);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Gamers
// ─────────────────────────────────────────────────────────────────────────────

/**
 * IsGamerValueSet @ 0x823B4E18 | size: 0x64
 *
 * True if two bits of the data of a gamer are not 0. Their meaning is not known.
 */
bool IsGamerValueSet(void* gamer) {
    return pongnet::GetGamerValue(gamer, pongnet::kGamerUnk46) != 0;
}

/** ReadGamerName @ 0x823F3EE8 | size: 0x6C. A name of up to 16 characters and a 64-bit number. */
bool ReadGamerName(netBitBuffer& buffer, netGamerName& gamer) {
    return buffer.ReadString(gamer.m_name) > 0 && buffer.ReadU64(&gamer.m_unk10);
}

/**
 * netStopwatch::Update @ 0x823CCEF8 | size: 0x8C */
void netStopwatch::Update() {
    if (m_startTime != FLT_MAX && m_state == kRunning) {
        m_currentTime = pongnet::GetMainClock()->GetTime();
        return;
    }
    m_startTime = FLT_MAX;
    m_currentTime = FLT_MAX;
    m_state = kStopped;
}

// ─────────────────────────────────────────────────────────────────────────────
// Names other files need. The first two are not decompiled.
// ─────────────────────────────────────────────────────────────────────────────

/**
 * 0x8221EFB8 | size: 0x80. Not network code: it updates four objects of 0x24
 * bytes at 0x82619AF0 with 0x8221FA50, then calls up to four functions from the
 * table at 0x825F2E18.
 */
extern "C" void SinglesNetworkClient_TickAll(void) {
    // TODO: needs 0x8221FA50
}

/**
 * 0x821C4FB0 | size: 0xDC. Not network code: unless the flag at +0x27F0 is set,
 * it gives the Flash variables "CMD_PLAY_ANIM", "t_status" and "CMD_UPDATE" new
 * values.
 */
void SinglesNetworkClient_4FB0_g(void* /*self*/) {
    // TODO: the screen is at +0x14 of the object at 0x8271A7C8, which is not known
    // yet. LockFlash, GetFlashContext and UnlockFlash of hudFlashBase do the rest.
}

/**
 * Name pong_drill.cpp uses for TrainingHud_SetSuccesses @ 0x822FA818. Can go when
 * the drill calls that function itself.
 */
void ComputeNetworkHash(void* trainingHud, int successCount) {
    TrainingHud_SetSuccesses(*static_cast<hudTrainingHUD*>(trainingHud), successCount);
}
