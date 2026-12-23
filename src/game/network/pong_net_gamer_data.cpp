/**
 * pong_net_gamer_data.cpp — the data that a gamer shows to the others
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_gamer_data.hpp"

#include <cstring>
#include <initializer_list>

#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_session_gamers.hpp"

namespace pongnet {

namespace {

constexpr int kMaxSessionGamers = 32;

/** Marks the data as changed if the gamer takes part in a session. */
void MarkChanged(Gamer* gamer, uint32_t change) {
    if (gamer->IsLocal() && gamer->m_isShared) {
        gamer->m_changes |= change;
    }
}

} // namespace

int32_t GetGamerValue(Gamer* gamer, const netGamerValue& value) {
    rage::netBitBuffer& data = gamer->m_netData;
    const int32_t readBit = data.m_readBit;
    data.m_readBit = value.m_bit;
    int32_t result = 0;
    data.ReadS32(&result, value.m_bitCount);
    data.m_readBit = readBit;
    return result;
}

void SetGamerValue(Gamer* gamer, const netGamerValue& value, int32_t newValue) {
    rage::netBitBuffer& data = gamer->m_netData;
    const int32_t writeBit = data.m_writeBit;
    data.m_writeBit = value.m_bit;
    data.WriteSigned(newValue, value.m_bitCount);
    data.m_writeBit = writeBit;
    MarkChanged(gamer, value.m_change);
}

/** GetGamerCharacter @ 0x823B47B8 | size: 0x54 */
int32_t GetGamerCharacter(Gamer* gamer) {
    return GetGamerValue(gamer, kGamerCharacter);
}

/** GetGamerVariation @ 0x823B4810 | size: 0x54 */
int32_t GetGamerVariation(Gamer* gamer) {
    return GetGamerValue(gamer, kGamerVariation);
}

/** GetGamerRole @ 0x823B4B48 | size: 0x54 */
int32_t GetGamerRole(Gamer* gamer) {
    return GetGamerValue(gamer, kGamerRole);
}

/** GetGamerUnk41 @ 0x823B4D28 | size: 0x54 */
int32_t GetGamerUnk41(Gamer* gamer) {
    return GetGamerValue(gamer, kGamerUnk41);
}

/** IsPlaying @ 0x823B4E18 | size: 0x64 */
bool IsPlaying(Gamer* gamer) {
    return GetGamerValue(gamer, kIsPlaying) != 0;
}

/** IsSessionGamer @ 0x823B5748 | size: 0x70 */
bool IsSessionGamer(Gamer* gamer) {
    const int32_t role = GetGamerValue(gamer, kGamerRole);
    return role == kRolePlayer || role == kRoleSpectator;
}

/** IsWatching @ 0x823B5828 | size: 0x68 */
bool IsWatching(Gamer* gamer) {
    return GetGamerValue(gamer, kGamerRole) == kRoleSpectatorOnly;
}

/** SetGamerRole @ 0x823B4A18 | size: 0x130 */
void SetGamerRole(Gamer* gamer, int32_t role) {
    if (GetGamerValue(gamer, kGamerRole) == role) {
        return;
    }
    SetGamerValue(gamer, kGamerRole, role);
    if (gamer == GetLocalGamer()) {
        if (g_pLiveManager != nullptr) {
            g_pLiveManager->SetMemberPolicies();
        }
    } else {
        PongNet::Get()->SetConnectionPolicies(FindGamerConnection(gamer), role != kRolePlayer);
    }
}

int32_t GetSessionNumber(Gamer* gamer, int session) {
    switch (session) {
    case 0:
        return GetGamerValue(gamer, kMatchIndex);
    case 1:
        return GetGamerValue(gamer, kSpectatorIndex);
    default:
        return -1;
    }
}

/** SetSessionNumber @ 0x823B4560 | size: 0x12C */
void SetSessionNumber(Gamer* gamer, int session, int32_t number) {
    if (GetSessionNumber(gamer, session) == number) {
        return;
    }
    if (session == 0) {
        SetGamerValue(gamer, kMatchIndex, number);
    } else if (session == 1) {
        SetGamerValue(gamer, kSpectatorIndex, number);
    }
}

/** SetGamerCharacter @ 0x823B4690 | size: 0x128 */
void SetGamerCharacter(Gamer* gamer, int32_t character, int32_t variation) {
    if (GetGamerValue(gamer, kGamerCharacter) != character) {
        SetGamerValue(gamer, kGamerCharacter, character);
    }
    if (GetGamerValue(gamer, kGamerVariation) != variation) {
        SetGamerValue(gamer, kGamerVariation, variation);
    }
}

/** SetGamerUnk41 @ 0x823B4C88 | size: 0xA0 */
void SetGamerUnk41(Gamer* gamer, int32_t value) {
    if (GetGamerValue(gamer, kGamerUnk41) != value) {
        SetGamerValue(gamer, kGamerUnk41, value);
    }
}

/** SetPlaying @ 0x823B4D80 | size: 0x98 */
void SetPlaying(Gamer* gamer, bool isPlaying) {
    if (IsPlaying(gamer) != isPlaying) {
        SetGamerValue(gamer, kIsPlaying, isPlaying ? 1 : 0);
    }
}

/** SetTournamentMatch @ 0x823B4E80 | size: 0xA0 */
void SetTournamentMatch(Gamer* gamer, int32_t value) {
    if (GetGamerValue(gamer, kTournamentMatch) != value) {
        SetGamerValue(gamer, kTournamentMatch, value);
    }
}

/** GetTournamentMatch @ 0x823B4F20 | size: 0x54 */
int32_t GetTournamentMatch(Gamer* gamer) {
    return GetGamerValue(gamer, kTournamentMatch);
}

/** IsSpectator @ 0x823B57B8 | size: 0x70 */
bool IsSpectator(Gamer* gamer) {
    const int32_t role = GetGamerValue(gamer, kGamerRole);
    return role == kRoleSpectatorOnly || role == kRoleSpectator;
}

/** IsGamerConnected @ 0x823B49A0 | size: 0x78 */
bool IsGamerConnected(Gamer* gamer) {
    const int connection = FindGamerConnection(gamer);
    return connection != kNoConnection && GetConnections()->IsOpen(connection);
}

/** WriteGamerChanges @ 0x823B4F78 | size: 0x3BC. The block gets the changes as its tag. */
void WriteGamerChanges(Gamer* gamer, netDataBlock& block) {
    // In the order of their bits. All but the last are sent as single bytes.
    static constexpr netGamerValue kValues[] = {
        kSpectatorCount, kGamerRole,    kMatchIndex, kSpectatorIndex, kGamerCharacter,
        kGamerVariation, kGamerUnk41,   kIsPlaying, kTournamentMatch,
    };
    const uint32_t changes = gamer->m_changes;
    block.m_tag = static_cast<int16_t>(changes);
    block.m_byteCount = 0;
    for (const netGamerValue& value : kValues) {
        if ((changes & value.m_change) == 0) {
            continue;
        }
        const int32_t number = GetGamerValue(gamer, value);
        block.Append(static_cast<int8_t>(value.m_change == kIsPlayingChanged ? number != 0 : number));
    }
    if ((changes & kGamerStatisticsChanged) != 0) {
        block.AppendBytes(&gamer->m_totals, sizeof(gamer->m_totals));
    }
}

/** ReadGamerChanges @ 0x823B5338 | size: 0x410 */
void ReadGamerChanges(Gamer* gamer, const netDataBlock& block) {
    const auto changes = static_cast<uint32_t>(static_cast<int32_t>(block.m_tag));
    const bool wasShared = gamer->m_isShared;   // the own changes are not sent back
    gamer->m_isShared = false;

    const uint8_t* bytes = block.m_data;
    const auto takeSigned = [&bytes] { return static_cast<int32_t>(static_cast<int8_t>(*bytes++)); };
    if ((changes & kSpectatorCountChanged) != 0) {
        SetGamerValue(gamer, kSpectatorCount, *bytes++);
    }
    if ((changes & kGamerRoleChanged) != 0) {
        SetGamerRole(gamer, *bytes++);
    }
    for (const netGamerValue& value : {kMatchIndex, kSpectatorIndex}) {
        if ((changes & value.m_change) != 0) {
            const int32_t index = takeSigned();
            if (GetGamerValue(gamer, value) != index) {
                SetGamerValue(gamer, value, index);
            }
        }
    }
    if ((changes & kGamerCharacterChanged) != 0) {
        const int32_t character = takeSigned();
        SetGamerCharacter(gamer, character, GetGamerVariation(gamer));
    }
    if ((changes & kGamerVariationChanged) != 0) {
        const int32_t variation = takeSigned();
        SetGamerCharacter(gamer, GetGamerCharacter(gamer), variation);
    }
    if ((changes & kGamerUnk41Changed) != 0) {
        SetGamerUnk41(gamer, *bytes++);
    }
    if ((changes & kIsPlayingChanged) != 0) {
        SetPlaying(gamer, *bytes++ != 0);
    }
    if ((changes & kTournamentMatchChanged) != 0) {
        SetTournamentMatch(gamer, takeSigned());
    }
    if ((changes & kGamerStatisticsChanged) != 0) {
        std::memcpy(&gamer->m_totals, bytes, sizeof(gamer->m_totals));
        MarkChanged(gamer, kGamerStatisticsChanged);
    }
    gamer->m_isShared = wasShared;
}

/** GetSpectatorCount @ 0x823B4C30 | size: 0x54 */
int GetSpectatorCount(Gamer* gamer) {
    return GetGamerValue(gamer, kSpectatorCount);
}

/** ClearSpectatorCount @ 0x823B4BA0 | size: 0x90 */
void ClearSpectatorCount(Gamer* gamer) {
    rage::netBitBuffer& data = gamer->m_netData;
    const int32_t writeBit = data.m_writeBit;
    data.m_writeBit = kSpectatorCount.m_bit;
    if (data.WriteUnsigned(0, 1)) {   // the sign
        data.WriteUnsigned(0, kSpectatorCount.m_bitCount - 1);
    }
    data.m_writeBit = writeBit;
    MarkChanged(gamer, kSpectatorCountChanged);
}

/** RemoveOneSpectator @ 0x8239B358 | size: 0xC4 */
void RemoveOneSpectator() {
    Gamer* gamer = GetLocalGamer();
    SetGamerValue(gamer, kSpectatorCount, GetSpectatorCount(gamer) - 1);
}

// ── Gamers of the sessions ──────────────────────────────────────────────────

/** GetSessionGamer @ 0x823AD430 | size: 0x64 */
Gamer* GetSessionGamer(int session, int index) {
    return g_pLiveManager->GetSessionGamer(session, index);
}

/** FindSessionGamer @ 0x823ACCF8 | size: 0x84 */
Gamer* FindSessionGamer(int session, const netGamerId& id) {
    return ToGamer(GetSession(session)->FindMember(id));
}

/** GetSessionHost @ 0x823AD020 | size: 0x21C */
Gamer* GetSessionHost(int session) {
    const rage::snSession* const object = GetSession(session);
    if (!object->Exists()) {
        return nullptr;
    }
    if (object->IsHost()) {
        return GetLocalGamer();
    }
    // The original asks for the flag again here and would take another address.
    for (Gamer* const gamer : SessionGamers(object)) {
        if (gamer->GetAddress().IsSameConsole(object->GetHostAddress())) {
            return gamer;
        }
    }
    return nullptr;
}

/** IsLocalGamerWatching @ 0x823B2BA8 | size: 0x60 */
bool IsLocalGamerWatching() {
    Gamer* gamer = GetLocalGamer();
    return gamer != nullptr && IsWatching(gamer);
}

/** IsLocalGamerInSpectatorSession @ 0x823B2C08 | size: 0x88 */
bool IsLocalGamerInSpectatorSession() {
    return GetSession(1)->HasMember(GetLocalGamer()->GetId());
}

/** Whether a list of players has one with this number. */
static bool IsListed(const netCachedPlayer* players, int playerCount, int index) {
    for (int i = 0; i < playerCount; ++i) {
        if (players[i].m_unk28 == index) {
            return true;
        }
    }
    return false;
}

/** The player with a number in the list of PlayerCacheMessage. */
static netCachedPlayer* FindCachedPlayer(int index) {
    netPlayerCache& cache = g_pLiveManager->m_gamerCache;
    for (int i = 0; i < cache.m_playerCount; ++i) {
        if (cache.m_players[i].m_unk28 == index) {
            return &cache.m_players[i];
        }
    }
    return nullptr;
}

/** GetPlayerCharacter @ 0x823B26C0 | size: 0xA8. The original reads through a null pointer for an unknown number. */
int32_t GetPlayerCharacter(int index) {
    if (Gamer* gamer = GetSessionGamer(0, index)) {
        return GetGamerCharacter(gamer);
    }
    const netCachedPlayer* const player = FindCachedPlayer(index);
    return player != nullptr ? player->m_character : -1;
}

/** GetPlayerVariation @ 0x823B2768 | size: 0xA8. As above. */
int32_t GetPlayerVariation(int index) {
    if (Gamer* gamer = GetSessionGamer(0, index)) {
        return GetGamerVariation(gamer);
    }
    const netCachedPlayer* const player = FindCachedPlayer(index);
    return player != nullptr ? player->m_variation : -1;
}

/** IsKnownPlayer @ 0x823B2810 | size: 0x158 */
bool IsKnownPlayer(int session, int index) {
    if (static_cast<uint32_t>(index) >= static_cast<uint32_t>(kMaxSessionGamers)) {
        return false;
    }
    const netPlayerCache& cache = g_pLiveManager->m_gamerCache;
    return GetSessionGamer(session, index) != nullptr ||
           IsListed(cache.m_players, cache.m_playerCount, index) ||
           IsListed(g_pLiveManager->m_spectators, g_pLiveManager->m_spectatorCount, index);
}

/** IsRankedMatch @ 0x823ACF10 | size: 0x54 */
bool IsRankedMatch() {
    const rage::snSession* const session = GetSession(0);
    return session != nullptr && session->GetOnlineSession().IsRanked();
}

/** FindSessionGamer @ 0x823AD498 | size: 0x8C */
Gamer* FindSessionGamer(int session, int connection) {
    for (int i = 0; i < kMaxSessionGamers; ++i) {
        Gamer* gamer = GetSessionGamer(session, i);
        if (gamer != nullptr && FindGamerConnection(gamer) == connection) {
            return gamer;
        }
    }
    return nullptr;
}

Gamer* FindGamerWithConnection(int connection) {
    Gamer* gamer = FindSessionGamer(1, connection);
    return gamer != nullptr ? gamer : FindSessionGamer(0, connection);
}

Gamer* GetOpponentGamer() {
    return GetSessionGamer(0, g_pLiveManager->m_opponentPlayer);
}

/** GetOpponentId @ 0x823ACF68 | size: 0xB8 */
const netGamerId* GetOpponentId() {
    const int index = g_pLiveManager->m_opponentPlayer;
    if (Gamer* gamer = GetSessionGamer(0, index)) {
        return &gamer->GetId();
    }
    const netCachedPlayer* const player = FindCachedPlayer(index);
    return player != nullptr ? &player->m_gamer : nullptr;
}

bool IsMatchSessionMember(Gamer* gamer) {
    // The original reads near address 0 without a session.
    const rage::snSession* const session = GetSession(0);
    return session != nullptr && session->GetOnlineSession().IsMember(gamer->GetId());
}

} // namespace pongnet
