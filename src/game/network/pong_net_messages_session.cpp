/**
 * pong_net_messages_session.cpp — connection, spectator and gamer messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_messages_session.hpp"

#include "game/data/gd_game_data.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_spectator_client.hpp"
#include "rage/network/sn_session.hpp"

extern "C" {
extern "C" void rage_DebugLog(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

}

using pongnet::PongNet;

namespace {

template <class T>
void ReadRaw(PongNetMessage::Buffer& buffer, T& value) {
    buffer.ReadBytes(&value, sizeof(value));
}

template <class T>
void WriteRaw(PongNetMessage::Buffer& buffer, const T& value) {
    buffer.AppendBytes(&value, sizeof(value));
}

Gamer* FindGamerInAnySession(netGamerId& id) {
    Gamer* const gamer = g_pLiveManager->FindGamer(0, id);
    return gamer != nullptr ? gamer : g_pLiveManager->FindGamer(1, id);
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
    buffer.ReadS32(&m_tournamentMatch, 32);
}

/** AcceptSpectatorMessage::Write @ 0x823BB7B8 | size: 0x90 */
void AcceptSpectatorMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    m_setup.Write(buffer);
    for (const netGamerId& gamer : m_gamers) {
        WriteRaw(buffer, gamer.m_id);
        buffer.AppendString(gamer.m_name);
    }
    buffer.AppendSigned(m_tournamentMatch, 32);
}

/** AcceptSpectatorMessage::Print @ 0x823BB9D8 | size: 0xCC */
void AcceptSpectatorMessage::Print() {
    const char* name0 = m_gamers[0].m_name[0] != '\0' ? m_gamers[0].m_name : "NULL";
    const char* name1 = m_gamers[1].m_name[0] != '\0' ? m_gamers[1].m_name : "NULL";
    rage_DebugLog("AcceptSpectatorMessage:\n\tcharacters <%d,%d> <%d,%d>\n\tlevel %d\n"
                  "from %s machine\ngamers <%s,%d> <%s,%d>",
                  m_setup.m_players[0].m_character, m_setup.m_players[0].m_variation,
                  m_setup.m_players[1].m_character, m_setup.m_players[1].m_variation,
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
    return dynamic_cast<SpectatorNetworkClient*>(PongNet::Get()->GetClient());
}

void AcceptSpectatorMessage::Apply() {
    pongnet::ApplyMatchSetup(m_setup);
    if (PongNet::Get()->m_clientIndex != PongNet::kSpectator) {
        return;
    }
    Gamer* localGamer = pongnet::GetLocalGamer();
    SpectatorNetworkClient* client = GetSpectatorClient();
    client->m_gamers[0] = m_gamers[0];
    client->m_gamers[1] = m_gamers[1];
    pongnet::SetTournamentMatch(localGamer, m_tournamentMatch);
}

/** AcceptSpectatorMessage::SetFromMatch @ 0x823BB528 | size: 0x1EC */
void AcceptSpectatorMessage::SetFromMatch() {
    constexpr int kSinglesMatch = 0, kSpectatorMatch = 2;

    gdGameData* const settings = pongnet::GetMatchSettings();
    m_setup.m_players[0].m_character = static_cast<int8_t>(settings->m_players[0].m_character);
    m_setup.m_players[0].m_variation = static_cast<int8_t>(settings->m_players[0].m_variation);
    m_setup.m_players[1].m_character = static_cast<int8_t>(settings->m_players[1].m_character);
    m_setup.m_players[1].m_variation = static_cast<int8_t>(settings->m_players[1].m_variation);
    m_setup.m_level = static_cast<int8_t>(settings->m_level);
    m_setup.m_loadingState = static_cast<int8_t>(PongNet::Get()->m_loadingState);
    m_setup.m_isHost = settings->m_bHost;
    Gamer* localGamer = pongnet::GetLocalGamer();
    m_tournamentMatch = pongnet::GetGamerValue(localGamer, pongnet::kTournamentMatch);

    if (pongnet::GetGameLogic() == nullptr) {
        return;
    }
    if (pongnet::GetNetworkMode() == kSinglesMatch) {
        m_gamers[0] = localGamer->GetId();
        if (g_pLiveManager->m_opponentPlayer != -1) {
            m_gamers[1] = *g_pLiveManager->GetOpponentId();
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
    m_viaForfeit = bit != 0;
}

/** Write @ 0x823BD088, shared with PostPointExitMessage */
void DropSpectatorConnection::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBool(m_viaForfeit);
}

// ── SpectatorQuitMessage ────────────────────────────────────────────────────

/** SpectatorQuitMessage::Read @ 0x823BB210 | size: 0x5C */
void SpectatorQuitMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadS32(&m_spectatorIndex, 32);
}

/** SpectatorQuitMessage::Write @ 0x823BB270 | size: 0x50 */
void SpectatorQuitMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendSigned(m_spectatorIndex, 32);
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
    g_pLiveManager->JoinSpectatorSession(m_sessionInfo, pongnet::GetLocalGamerIndex(), true);
}

// ── LeaveSpectatorSessionMessage ────────────────────────────────────────────

/** LeaveSpectatorSessionMessage::Use @ 0x823BBEF8 | size: 0xC8 */
void LeaveSpectatorSessionMessage::Use() {
    Gamer* localGamer = pongnet::GetLocalGamer();
    rage::snSession* session = pongnet::GetSession(1);
    // Only the presence in the map is tested, not the entry.
    if (session->HasMember(localGamer->GetId())) {
        session->Leave(static_cast<rage::snGamer*>(localGamer));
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
    Gamer* gamer = g_pLiveManager->FindGamer(0, m_gamer);
    const char* name = gamer != nullptr ? gamer->GetName() : "<Unknown>";
    rage_DebugLog("GamerReadyMessage: Gamer = '%s' %I64u", name, m_gamer.m_id);
}

/** GamerReadyMessage::Use @ 0x823BE6E0 | size: 0x88 */
void GamerReadyMessage::Use() {
    Gamer* gamer = g_pLiveManager->FindGamer(0, m_gamer);
    if (gamer != nullptr) {
        gamer->m_isReady = true;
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
    Gamer* gamer = FindGamerInAnySession(m_gamer);
    const char* name = gamer != nullptr ? gamer->GetName() : "<Unknown>";
    rage_DebugLog("GamerUpdateMessage: Gamer = '%s' %I64u", name, m_gamer.m_id);
}

/** GamerUpdateMessage::Use @ 0x823BEA08 | size: 0x5C */
void GamerUpdateMessage::Use() {
    Gamer* gamer = FindGamerInAnySession(m_gamer);
    if (gamer != nullptr) {
        pongnet::ReadGamerChanges(gamer, m_data);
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
    PostGameMessagef(msgNet::kStartLobbyCountdown, pongnet::kEventSendNow, "f", m_time);
}

/** CancelLobbyCountdownMessage::Use @ 0x823BF7C0 | size: 0x14 */
void CancelLobbyCountdownMessage::Use() {
    pongnet::PostEvent(msgNet::kCancelLobbyCountdown, pongnet::kEventSendNow);
}
