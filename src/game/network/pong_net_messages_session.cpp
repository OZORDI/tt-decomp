/**
 * pong_net_messages_session.cpp — connection, spectator and gamer messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_messages_session.hpp"

#include "game/network/pong_net.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_spectator_client.hpp"

extern "C" {
extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

// Type descriptors for rlEvent_Init
extern uint8_t lbl_825DEEB0[];                // @ 0x825DEEB0 — rage::snGamer
extern uint8_t lbl_825DEECC[];                // @ 0x825DEECC — Gamer
extern uint8_t lbl_825DEE1C[];                // @ 0x825DEE1C — LogicNetworkClient
extern uint8_t lbl_825DEE40[];                // @ 0x825DEE40 — SpectatorNetworkClient
}

// @ 0x82430978 — __RTDynamicCast, see net_io_dynamic_cast.cpp
void* rlEvent_Init(void* object, int sourceOffset, void* sourceType, void* targetType,
                   int isReference);
void SinglesNetworkClient_D910_g(void* sessionManager, void* sessionInfo,
                                 int localGamerIndex, bool unk);       // @ 0x823AD910
void SinglesNetworkClient_6F48_w(void* session, void* localGamer);     // @ 0x823E6F48
void SinglesNetworkClient_4E80_g(void* localGamer, int32_t value);     // @ 0x823B4E80
void atSingleton_5338_g(void* gamer, netDataBlock* data);              // @ 0x823B5338

netGamerId* PongNetRoundRobinCoordinator_CF68_g(void* sessionManager);  // @ 0x823ACF68, id of the opponent

using pongnet::Field;
using pongnet::PongNet;

namespace {

constexpr int kGamerName = 0x4C;      // char[], shown in the debug output
constexpr int kGamerIsReady = 0x1C6;  // bool

template <class T>
void ReadRaw(PongNetMessage::Buffer& buffer, T& value) {
    buffer.ReadBytes(&value, sizeof(value));
}

template <class T>
void WriteRaw(PongNetMessage::Buffer& buffer, const T& value) {
    buffer.AppendBytes(&value, sizeof(value));
}

// The member of a session with this id, or null. @ 0x823ACCF8
void* FindGamer(int session, netGamerId& id) {
    void* gamer = pongnet::FindGamerInSession(pongnet::GetSession(session), id);
    return rlEvent_Init(gamer, 0, lbl_825DEEB0, lbl_825DEECC, 0);
}

void* FindGamerInAnySession(netGamerId& id) {
    void* gamer = FindGamer(0, id);
    return gamer != nullptr ? gamer : FindGamer(1, id);
}

} // namespace

// ── AcceptMessage ───────────────────────────────────────────────────────────

/** AcceptMessage::Read @ 0x823BB350 | size: 0x5C */
void AcceptMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    ReadRaw(buffer, m_info);
}

/** AcceptMessage::Write @ 0x823BB3B0 | size: 0x50 */
void AcceptMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    WriteRaw(buffer, m_info);
}

// ── AcceptSpectatorMessage ──────────────────────────────────────────────────

/** AcceptSpectatorMessage::Read @ 0x823BB718 | size: 0x9C */
void AcceptSpectatorMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_setup.Read(buffer);
    for (netGamerId& gamer : m_gamers) {
        ReadRaw(buffer, gamer.m_id);
        buffer.ReadString(gamer.m_name);
    }
    buffer.ReadS32(&m_unk40, 32);
}

/** AcceptSpectatorMessage::Write @ 0x823BB7B8 | size: 0x90 */
void AcceptSpectatorMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    m_setup.Write(buffer);
    for (const netGamerId& gamer : m_gamers) {
        WriteRaw(buffer, gamer.m_id);
        buffer.AppendString(gamer.m_name);
    }
    buffer.AppendSigned(m_unk40, 32);
}

/** AcceptSpectatorMessage::Print @ 0x823BB9D8 | size: 0xCC */
void AcceptSpectatorMessage::Print() {
    const char* name0 = m_gamers[0].m_name[0] != '\0' ? m_gamers[0].m_name : "NULL";
    const char* name1 = m_gamers[1].m_name[0] != '\0' ? m_gamers[1].m_name : "NULL";
    nop_8240E6D0("AcceptSpectatorMessage:\n\tcharacters <%d,%d> <%d,%d>\n\tlevel %d\n"
                 "from %s machine\ngamers <%s,%d> <%s,%d>",
                 m_setup.m_players[0].m_character, m_setup.m_players[0].m_unk01,
                 m_setup.m_players[1].m_character, m_setup.m_players[1].m_unk01,
                 m_setup.m_level, m_setup.m_isHost ? "host" : "peer",
                 name0, static_cast<int>(m_gamers[0].m_id),
                 name1, static_cast<int>(m_gamers[1].m_id));
}

/**
 * AcceptSpectatorMessage::Use @ 0x823BB848 | size: 0x40
 * with AcceptSpectatorMessage::Apply @ 0x823BB888 | size: 0x14C
 */
void AcceptSpectatorMessage::Use() {
    Apply();
    Print();
}

/** Client in use, null if it is not the one of a spectator. */
static SpectatorNetworkClient* GetSpectatorClient() {
    return static_cast<SpectatorNetworkClient*>(
        rlEvent_Init(PongNet::Get()->GetClient(), 0, lbl_825DEE1C, lbl_825DEE40, 0));
}

void AcceptSpectatorMessage::Apply() {
    pongnet::ApplyMatchSetup(m_setup);
    if (PongNet::Get()->m_clientIndex != PongNet::kSpectator) {
        return;
    }
    void* localGamer = pongnet::GetLocalGamer();
    SpectatorNetworkClient* client = GetSpectatorClient();
    client->m_gamers[0] = m_gamers[0];
    client->m_gamers[1] = m_gamers[1];
    SinglesNetworkClient_4E80_g(localGamer, m_unk40);
}

/** AcceptSpectatorMessage::SetFromMatch @ 0x823BB528 | size: 0x1EC */
void AcceptSpectatorMessage::SetFromMatch() {
    constexpr int kLevel = 0x28, kUnk4C = 0x4C, kUnk50 = 0x50, kUnk58 = 0x58, kUnk5C = 0x5C;
    constexpr int kIsHost = 0x14D;       // the offsets before are in the match settings, too
    constexpr int kGamerId = 0x60;       // in a gamer
    constexpr int kOpponentIndex = 0x1F4B4;   // in the session manager
    constexpr int kSinglesMatch = 0, kSpectatorMatch = 2;

    void* settings = pongnet::GetMatchSettings();
    m_setup.m_players[0].m_character = static_cast<int8_t>(Field<int32_t>(settings, kUnk4C));
    m_setup.m_players[0].m_unk01 = static_cast<int8_t>(Field<int32_t>(settings, kUnk50));
    m_setup.m_players[1].m_character = static_cast<int8_t>(Field<int32_t>(settings, kUnk58));
    m_setup.m_players[1].m_unk01 = static_cast<int8_t>(Field<int32_t>(settings, kUnk5C));
    m_setup.m_level = static_cast<int8_t>(Field<int32_t>(settings, kLevel));
    m_setup.m_unk05 = static_cast<int8_t>(PongNet::Get()->m_loadingState);
    m_setup.m_isHost = Field<bool>(settings, kIsHost);
    void* localGamer = pongnet::GetLocalGamer();
    m_unk40 = pongnet::GetGamerValue(localGamer, pongnet::kGamerUnk48);

    if (pongnet::GetNetworkCoordinator() == nullptr) {
        return;
    }
    if (pongnet::GetNetworkMode() == kSinglesMatch) {
        m_gamers[0] = Field<netGamerId>(localGamer, kGamerId);
        void* manager = pongnet::GetSessionManager();
        if (Field<int32_t>(manager, kOpponentIndex) != -1) {
            m_gamers[1] = *PongNetRoundRobinCoordinator_CF68_g(manager);
        } else {
            m_gamers[1] = netGamerId();
        }
    } else if (pongnet::GetNetworkMode() == kSpectatorMatch) {
        const SpectatorNetworkClient* client = GetSpectatorClient();
        m_gamers[0] = client->m_gamers[0];
        m_gamers[1] = client->m_gamers[1];
    }
}

// ── DropSpectatorConnection ─────────────────────────────────────────────────

/** Read @ 0x823BD010, shared with PostPointExitMessage */
void DropSpectatorConnection::Read(Buffer& buffer) {
    ReadTime(buffer);
    uint32_t bit = 0;
    buffer.ReadU32(&bit, 1);
    m_unk08 = bit != 0;
}

/** Write @ 0x823BD088, shared with PostPointExitMessage */
void DropSpectatorConnection::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBool(m_unk08);
}

// ── SpectatorQuitMessage ────────────────────────────────────────────────────

/** SpectatorQuitMessage::Read @ 0x823BB210 | size: 0x5C */
void SpectatorQuitMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadS32(&m_unk08, 32);
}

/** SpectatorQuitMessage::Write @ 0x823BB270 | size: 0x50 */
void SpectatorQuitMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendSigned(m_unk08, 32);
}

// ── JoinSpectatorSessionMessage ─────────────────────────────────────────────

/** JoinSpectatorSessionMessage::Read @ 0x823BBD80 | size: 0x14 */
void JoinSpectatorSessionMessage::Read(Buffer& buffer) {
    ReadRaw(buffer, m_sessionInfo);
}

/** JoinSpectatorSessionMessage::Write @ 0x823BBD98 | size: 0x14 */
void JoinSpectatorSessionMessage::Write(Buffer& buffer) {
    WriteRaw(buffer, m_sessionInfo);
}

/** JoinSpectatorSessionMessage::Use @ 0x823BBDB0 | size: 0x20 */
void JoinSpectatorSessionMessage::Use() {
    SinglesNetworkClient_D910_g(pongnet::GetSessionManager(), m_sessionInfo,
                                pongnet::GetLocalGamerIndex(), true);
}

// ── LeaveSpectatorSessionMessage ────────────────────────────────────────────

/** LeaveSpectatorSessionMessage::Use @ 0x823BBEF8 | size: 0xC8 */
void LeaveSpectatorSessionMessage::Use() {
    void* localGamer = pongnet::GetLocalGamer();
    void* session = pongnet::GetSession(1);
    // Only the presence in the map is tested, not the entry.
    if (pongnet::IsGamerInSession(session, Field<netGamerId>(localGamer, 0x60))) {
        SinglesNetworkClient_6F48_w(session, localGamer);
    }
}

// ── GamerReadyMessage ───────────────────────────────────────────────────────

/** GamerReadyMessage::Read @ 0x823BE630 | size: 0x5C */
void GamerReadyMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    ReadRaw(buffer, m_gamer);
}

/** GamerReadyMessage::Write @ 0x823BE690 | size: 0x50 */
void GamerReadyMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    WriteRaw(buffer, m_gamer);
}

/**
 * GamerReadyMessage::Print @ 0x823BE768 | size: 0xBC
 *
 * The original passes the whole netGamerId to the variadic function and so
 * prints the first eight bytes of the name as the number. The same goes for
 * GamerUpdateMessage. The id is printed here.
 */
void GamerReadyMessage::Print() {
    void* gamer = FindGamer(0, m_gamer);
    const char* name = gamer != nullptr ? &Field<char>(gamer, kGamerName) : "<Unknown>";
    nop_8240E6D0("GamerReadyMessage: Gamer = '%s' %I64u", name, m_gamer.m_id);
}

/** GamerReadyMessage::Use @ 0x823BE6E0 | size: 0x88 */
void GamerReadyMessage::Use() {
    void* gamer = FindGamer(0, m_gamer);
    if (gamer != nullptr) {
        Field<bool>(gamer, kGamerIsReady) = true;
    }
}

// ── GamerUpdateMessage ──────────────────────────────────────────────────────

/** GamerUpdateMessage::Read @ 0x823BE928 | size: 0x80 */
void GamerUpdateMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    ReadRaw(buffer, m_gamer);
    m_data.Read(buffer);
}

/** GamerUpdateMessage::Write @ 0x823BE9A8 | size: 0x5C */
void GamerUpdateMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    WriteRaw(buffer, m_gamer);
    m_data.Write(buffer);
}

/** GamerUpdateMessage::Print @ 0x823BEA68 | size: 0x78 */
void GamerUpdateMessage::Print() {
    void* gamer = FindGamerInAnySession(m_gamer);
    const char* name = gamer != nullptr ? &Field<char>(gamer, kGamerName) : "<Unknown>";
    nop_8240E6D0("GamerUpdateMessage: Gamer = '%s' %I64u", name, m_gamer.m_id);
}

/** GamerUpdateMessage::Use @ 0x823BEA08 | size: 0x5C */
void GamerUpdateMessage::Use() {
    void* gamer = FindGamerInAnySession(m_gamer);
    if (gamer != nullptr) {
        atSingleton_5338_g(gamer, &m_data);
    }
}

// ── PlayerCacheMessage ──────────────────────────────────────────────────────

/** PlayerCacheMessage::Read @ 0x823BF8D8 | size: 0x110 */
void PlayerCacheMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_cache.Read(buffer);
}

/** PlayerCacheMessage::Write @ 0x823BF9E8 | size: 0x1BC */
void PlayerCacheMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    m_cache.Write(buffer);
}

// ── lobby countdown ─────────────────────────────────────────────────────────

/** StartLobbyCountdownMessage::Use @ 0x823BF658 | size: 0x3C */
void StartLobbyCountdownMessage::Use() {
    pongnet::PostEvent(0x3842, pongnet::kEvent40, m_time);
}

/** CancelLobbyCountdownMessage::Use @ 0x823BF7C0 | size: 0x14 */
void CancelLobbyCountdownMessage::Use() {
    pongnet::PostEvent(0x3843, pongnet::kEvent40);
}
