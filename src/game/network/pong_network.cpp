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
#include "game/network/pong_net_game_access.hpp"

using pongnet::Field;
using pongnet::FromGuest;
using pongnet::Pointer;
using rage::netBitBuffer;

extern "C" {
extern void* g_networkTimingObject;   // PONGNET @ 0x8271A328
extern uint8_t lbl_825DEEB0[];        // type descriptor of rage::snGamer
extern uint8_t lbl_825DEECC[];        // type descriptor of Gamer
}

// @ 0x82430978 — __RTDynamicCast, see net_io_dynamic_cast.cpp
void* rlEvent_Init(void* object, int sourceOffset, void* sourceType, void* targetType,
                   int isReference);
bool net_6BA0_fw(void* query, void* address, void* sessionInfo);   // @ 0x82426BA0, starts a QoS query
void snSession_Detach(void* query);                                // @ 0x82426C98, polls a QoS query
void* snSession_RetrieveConfig(void* tree, void* key);             // @ 0x823DC2B0, finds a connection
bool SinglesNetworkClient_4128_g(void* connections, int connection, netBitBuffer* buffer, int flags,
                                 uint16_t* sequence);              // @ 0x82414128, sends a message

namespace {

constexpr int kConnections = 0x40;        // in the session manager
constexpr int kNoConnection = -1;

/** Connections of the session manager, null without a session manager. */
void* GetConnections() {
    void* manager = pongnet::GetSessionManager();
    return manager != nullptr ? &Field<uint8_t>(manager, kConnections) : nullptr;
}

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

/** Number of the connection to a gamer, -1 without one. @ 0x823B4928 | size: 0x74 */
int FindGamerConnection(void* gamer) {
    constexpr int kGamerAddress = 0x28;
    void* connection = snSession_RetrieveConfig(&Field<uint8_t>(GetConnections(), 0x27C),
                                                &Field<uint8_t>(gamer, kGamerAddress));
    return connection != nullptr ? Field<int32_t>(connection, 0x54) : kNoConnection;
}

// ── settings of the connections ─────────────────────────────────────────────

/** 24 bytes that every connection gets a copy of. */
struct ConnectionPolicies {
    uint32_t m_unk00[3];
    uint32_t m_unkDelay0C;    // +0x0C  milliseconds
    uint32_t m_unkDelay10;    // +0x10  milliseconds
    uint32_t m_unk14;
};
static_assert(sizeof(ConnectionPolicies) == 24, "ConnectionPolicies");

/** @ 0x824170A0 | size: 0xB4 */
void SetConnectionPolicies(void* connection, const ConnectionPolicies& policies) {
    Field<ConnectionPolicies>(connection, 0x38) = policies;

    const uint32_t now = xact::GetTickCountMs();
    Field<uint32_t>(connection, 0x5C) = now + policies.m_unkDelay0C;
    Field<uint32_t>(connection, 0x60) = now + policies.m_unkDelay10;
    std::memset(&Field<uint8_t>(connection, 0x68), 0, 0x4C);
    std::memset(&Field<uint8_t>(connection, 0xB8), 0, 8);
    Field<uint8_t>(connection, 0xCE) &= 0xBF;
}

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Sessions
// ─────────────────────────────────────────────────────────────────────────────

/**
 * ApplyConnectionPolicies @ 0x82391C30 | size: 0xEC
 *
 * Gives the policies at +0x10 of the object at +0x04 to the connection manager
 * and to every open connection. The original registers an iterator with the list
 * so that connections can be removed meanwhile; nothing removes one here.
 */
void ApplyConnectionPolicies(void* self) {
    const auto& policies = Field<ConnectionPolicies>(Pointer(self, 0x04), 0x10);
    void* connections = GetConnections();
    Field<ConnectionPolicies>(connections, 0x1B8) = policies;

    constexpr int kFirstConnection = 0x214;
    constexpr int kNextConnection = 0x04;
    for (void* node = Pointer(connections, kFirstConnection); node != nullptr;
         node = Pointer(node, kNextConnection)) {
        SetConnectionPolicies(&Field<uint8_t>(node, 0x28), policies);
    }
}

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
    constexpr int kMessageFlags = 1;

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
        if (connection == kNoConnection) {
            continue;
        }
        netBitBuffer buffer;   // InitForMessage to Write: 0x823A9720
        buffer.InitForMessage();
        buffer.SetHeaderValue14(static_cast<uint16_t>(message.GetTypeId()));
        message.Write(buffer);
        SinglesNetworkClient_4128_g(GetConnections(), connection, &buffer, kMessageFlags, nullptr);
        buffer.Clear();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Gamers
// ─────────────────────────────────────────────────────────────────────────────

/**
 * IsGamerValueSet @ 0x823B4E18 | size: 0x64
 *
 * Two bits at position 46 of the buffer at +0xA5C of a gamer. True if they are
 * not 0. Their meaning is not known.
 */
bool IsGamerValueSet(void* gamer) {
    auto& buffer = Field<netBitBuffer>(gamer, 0xA5C);
    const int32_t readBit = buffer.m_readBit;
    buffer.m_readBit = 46;
    int32_t value = 0;
    buffer.ReadS32(&value, 2);
    buffer.m_readBit = readBit;
    return value != 0;
}

/** ReadGamerName @ 0x823F3EE8 | size: 0x6C. A name of up to 16 characters and a 64-bit number. */
bool ReadGamerName(netBitBuffer& buffer, netGamerName& gamer) {
    return buffer.ReadString(gamer.m_name) > 0 && buffer.ReadU64(&gamer.m_unk10);
}

// ─────────────────────────────────────────────────────────────────────────────
// SinglesNetworkClient
// ─────────────────────────────────────────────────────────────────────────────

/** SinglesNetworkClient::vfn_9 @ 0x823941D0 | size: 0x28 */
void SinglesNetworkClient::vfn_9() {
    void* tuningData = Pointer(g_networkTimingObject, 0x04);
    m_unk100E = true;
    m_unk100F = false;
    m_unk1010 = Field<float>(tuningData, 0x14C);
}

/**
 * netStopwatch::Update @ 0x823CCEF8 | size: 0x8C
 *
 * The stopwatch is at +0x11B4 of its owner. Which class that is is not known:
 * nothing calls the function directly.
 */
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
