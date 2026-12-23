/**
 * pong_net_gamer_data.cpp — the data that a gamer shows to the others
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_gamer_data.hpp"

#include <cstring>
#include <initializer_list>

#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_session_gamers.hpp"
#include "game/network/pong_network.hpp"
#include "rage/network/rl_session.hpp"


namespace pongnet {

namespace {

constexpr int kData = 0xA5C;
constexpr int kChanges = 0x1C8;   // of netGamerChange
constexpr int kIsShared = 0x1C7;  // bool, false while the data of another console is taken over
constexpr int kMaxSessionGamers = 32;

/** Totals of a gamer in the leaderboards, see pongLiveManager.cpp. */
constexpr int kTotals = 0xAC4;
constexpr int kTotalCount = 6;

/** Marks the data as changed if the gamer takes part in a session. */
void MarkChanged(void* gamer, uint32_t change) {
    constexpr int kIndex = 0x24;          // -1 for a gamer who is not signed in; a conclusion from the use
    if (Field<int32_t>(gamer, kIndex) >= 0 && Field<uint8_t>(gamer, kIsShared) != 0) {
        Field<uint32_t>(gamer, kChanges) |= change;
    }
}

} // namespace

netGamerId& GamerId(void* gamer) {
    return Field<netGamerId>(gamer, 0x60);
}

const char* GamerName(void* gamer) {
    return &Field<char>(gamer, 0x4C);
}

int32_t GetGamerValue(void* gamer, const netGamerValue& value) {
    auto& data = Field<rage::netBitBuffer>(gamer, kData);
    const int32_t readBit = data.m_readBit;
    data.m_readBit = value.m_bit;
    int32_t result = 0;
    data.ReadS32(&result, value.m_bitCount);
    data.m_readBit = readBit;
    return result;
}

void SetGamerValue(void* gamer, const netGamerValue& value, int32_t newValue) {
    auto& data = Field<rage::netBitBuffer>(gamer, kData);
    const int32_t writeBit = data.m_writeBit;
    data.m_writeBit = value.m_bit;
    data.WriteSigned(newValue, value.m_bitCount);
    data.m_writeBit = writeBit;
    MarkChanged(gamer, value.m_change);
}

/** GetGamerCharacter @ 0x823B47B8 | size: 0x54 */
int32_t GetGamerCharacter(void* gamer) {
    return GetGamerValue(gamer, kGamerCharacter);
}

/** GetGamerVariation @ 0x823B4810 | size: 0x54 */
int32_t GetGamerVariation(void* gamer) {
    return GetGamerValue(gamer, kGamerVariation);
}

/** GetGamerRole @ 0x823B4B48 | size: 0x54 */
int32_t GetGamerRole(void* gamer) {
    return GetGamerValue(gamer, kGamerRole);
}

/** GetGamerUnk41 @ 0x823B4D28 | size: 0x54 */
int32_t GetGamerUnk41(void* gamer) {
    return GetGamerValue(gamer, kGamerUnk41);
}

/** IsPlaying @ 0x823B4E18 | size: 0x64 */
bool IsPlaying(void* gamer) {
    return GetGamerValue(gamer, kIsPlaying) != 0;
}

/** IsSessionGamer @ 0x823B5748 | size: 0x70 */
bool IsSessionGamer(void* gamer) {
    const int32_t role = GetGamerValue(gamer, kGamerRole);
    return role == kRolePlayer || role == kRoleSpectator;
}

/** IsWatching @ 0x823B5828 | size: 0x68 */
bool IsWatching(void* gamer) {
    return GetGamerValue(gamer, kGamerRole) == kRoleSpectatorOnly;
}

/** SetGamerRole @ 0x823B4A18 | size: 0x130 */
void SetGamerRole(void* gamer, int32_t role) {
    if (GetGamerValue(gamer, kGamerRole) == role) {
        return;
    }
    SetGamerValue(gamer, kGamerRole, role);
    if (gamer == GetLocalGamer()) {
        if (GetSessionManager() != nullptr) {
            SetMemberPolicies(GetSessionManager());
        }
    } else {
        PongNet::Get()->SetConnectionPolicies(FindGamerConnection(gamer), role != kRolePlayer);
    }
}

int32_t GetSessionNumber(void* gamer, int session) {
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
void SetSessionNumber(void* gamer, int session, int32_t number) {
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
void SetGamerCharacter(void* gamer, int32_t character, int32_t variation) {
    if (GetGamerValue(gamer, kGamerCharacter) != character) {
        SetGamerValue(gamer, kGamerCharacter, character);
    }
    if (GetGamerValue(gamer, kGamerVariation) != variation) {
        SetGamerValue(gamer, kGamerVariation, variation);
    }
}

/** SetGamerUnk41 @ 0x823B4C88 | size: 0xA0 */
void SetGamerUnk41(void* gamer, int32_t value) {
    if (GetGamerValue(gamer, kGamerUnk41) != value) {
        SetGamerValue(gamer, kGamerUnk41, value);
    }
}

/** SetPlaying @ 0x823B4D80 | size: 0x98 */
void SetPlaying(void* gamer, bool isPlaying) {
    if (IsPlaying(gamer) != isPlaying) {
        SetGamerValue(gamer, kIsPlaying, isPlaying ? 1 : 0);
    }
}

/** SetTournamentMatch @ 0x823B4E80 | size: 0xA0 */
void SetTournamentMatch(void* gamer, int32_t value) {
    if (GetGamerValue(gamer, kTournamentMatch) != value) {
        SetGamerValue(gamer, kTournamentMatch, value);
    }
}

/** GetTournamentMatch @ 0x823B4F20 | size: 0x54 */
int32_t GetTournamentMatch(void* gamer) {
    return GetGamerValue(gamer, kTournamentMatch);
}

/** IsSpectator @ 0x823B57B8 | size: 0x70 */
bool IsSpectator(void* gamer) {
    const int32_t role = GetGamerValue(gamer, kGamerRole);
    return role == kRoleSpectatorOnly || role == kRoleSpectator;
}

/** IsGamerConnected @ 0x823B49A0 | size: 0x78 */
bool IsGamerConnected(void* gamer) {
    const int connection = FindGamerConnection(gamer);
    return connection != kNoConnection && GetConnections()->IsOpen(connection);
}

/** WriteGamerChanges @ 0x823B4F78 | size: 0x3BC. The block gets the changes as its tag. */
void WriteGamerChanges(void* gamer, netDataBlock& block) {
    // In the order of their bits. All but the last are sent as single bytes.
    static constexpr netGamerValue kValues[] = {
        kSpectatorCount, kGamerRole,    kMatchIndex, kSpectatorIndex, kGamerCharacter,
        kGamerVariation, kGamerUnk41,   kIsPlaying, kTournamentMatch,
    };
    const auto changes = Field<uint32_t>(gamer, kChanges);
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
        block.AppendBytes(&Field<uint8_t>(gamer, kTotals), kTotalCount * sizeof(int32_t));
    }
}

/** ReadGamerChanges @ 0x823B5338 | size: 0x410 */
void ReadGamerChanges(void* gamer, const netDataBlock& block) {
    const auto changes = static_cast<uint32_t>(static_cast<int32_t>(block.m_tag));
    auto& isShared = Field<uint8_t>(gamer, kIsShared);
    const uint8_t wasShared = isShared;
    isShared = 0;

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
        std::memcpy(&Field<uint8_t>(gamer, kTotals), bytes, kTotalCount * sizeof(int32_t));
        MarkChanged(gamer, kGamerStatisticsChanged);
    }
    isShared = wasShared;
}

/** GetSpectatorCount @ 0x823B4C30 | size: 0x54 */
int GetSpectatorCount(void* gamer) {
    return GetGamerValue(gamer, kSpectatorCount);
}

/** ClearSpectatorCount @ 0x823B4BA0 | size: 0x90 */
void ClearSpectatorCount(void* gamer) {
    auto& data = Field<rage::netBitBuffer>(gamer, kData);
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
    void* gamer = GetLocalGamer();
    SetGamerValue(gamer, kSpectatorCount, GetSpectatorCount(gamer) - 1);
}

// ── Gamers of the sessions ──────────────────────────────────────────────────

/** GetSessionGamer @ 0x823AD430 | size: 0x64 */
void* GetSessionGamer(int session, int index) {
    constexpr int kGamers = 0x1DBC0, kSessionStride = 0x94;
    if (static_cast<uint32_t>(index) >= kMaxSessionGamers) {
        return nullptr;
    }
    return Pointer(GetSessionManager(),
                   kGamers + session * kSessionStride + index * static_cast<int>(sizeof(uint32_t)));
}

/** FindSessionGamer @ 0x823ACCF8 | size: 0x84 */
void* FindSessionGamer(int session, const netGamerId& id) {
    return ToGamer(FindGamerInSession(GetSession(session), id));
}

/** GetSessionHost @ 0x823AD020 | size: 0x21C */
void* GetSessionHost(int session) {
    // In a session
    constexpr int kUnk7C8 = 0x7C8, kFlags = 0xEA0;
    constexpr uint8_t kIsHost = 0x80;
    constexpr int kHostAddress = 0xB0;
    // In the address of a machine
    constexpr int kEthernetAddress = 0x0A, kEthernetAddressSize = 6;
    constexpr int kGamerAddress = 0x28;

    void* object = GetSession(session);
    if (Field<uint32_t>(object, kUnk7C8) == 0) {
        return nullptr;
    }
    if ((Field<uint8_t>(object, kFlags) & kIsHost) != 0) {
        return GetLocalGamer();
    }
    // The original asks for the flag again here and would take another address.
    const uint8_t* host = &Field<uint8_t>(object, kHostAddress) + kEthernetAddress;
    for (SessionGamerNode* node = SessionGamerNode::First(object); node != nullptr; node = node->Next()) {
        const uint8_t* address = &Field<uint8_t>(FromGuest(node->m_pGamer), kGamerAddress) + kEthernetAddress;
        if (std::memcmp(address, host, kEthernetAddressSize) == 0) {
            return node->GetGamer();
        }
    }
    return nullptr;
}

/** IsLocalGamerWatching @ 0x823B2BA8 | size: 0x60 */
bool IsLocalGamerWatching() {
    void* gamer = GetLocalGamer();
    return gamer != nullptr && IsWatching(gamer);
}

/** IsLocalGamerInSpectatorSession @ 0x823B2C08 | size: 0x88 */
bool IsLocalGamerInSpectatorSession() {
    constexpr int kId = 0x60;
    return IsGamerInSession(GetSession(1), Field<netGamerId>(GetLocalGamer(), kId));
}

/** Whether a list of the session manager has a player with this number. */
static bool IsListed(int list, int playerCount, int index) {
    void* manager = GetSessionManager();
    const auto* players = &Field<netCachedPlayer>(manager, list);
    for (int i = 0; i < Field<int32_t>(manager, playerCount); ++i) {
        if (players[i].m_unk28 == index) {
            return true;
        }
    }
    return false;
}

/** The player with a number in the list of PlayerCacheMessage. */
static netCachedPlayer* FindCachedPlayer(int index) {
    constexpr int kCache = 0x1DCE0;
    auto& cache = Field<netPlayerCache>(GetSessionManager(), kCache);
    for (int i = 0; i < cache.m_playerCount; ++i) {
        if (cache.m_players[i].m_unk28 == index) {
            return &cache.m_players[i];
        }
    }
    return nullptr;
}

/** GetPlayerCharacter @ 0x823B26C0 | size: 0xA8. The original reads through a null pointer for an unknown number. */
int32_t GetPlayerCharacter(int index) {
    if (void* gamer = GetSessionGamer(0, index)) {
        return GetGamerCharacter(gamer);
    }
    const netCachedPlayer* const player = FindCachedPlayer(index);
    return player != nullptr ? player->m_character : -1;
}

/** GetPlayerVariation @ 0x823B2768 | size: 0xA8. As above. */
int32_t GetPlayerVariation(int index) {
    if (void* gamer = GetSessionGamer(0, index)) {
        return GetGamerVariation(gamer);
    }
    const netCachedPlayer* const player = FindCachedPlayer(index);
    return player != nullptr ? player->m_variation : -1;
}

/** IsKnownPlayer @ 0x823B2810 | size: 0x158 */
bool IsKnownPlayer(int session, int index) {
    // The list of PlayerCacheMessage and one for up to 100 players.
    constexpr int kPlayers = 0x1DCE0, kPlayerCount = 0x1DEA0;
    constexpr int kAllPlayers = 0x1DEA8, kAllPlayerCount = 0x1F488;

    if (static_cast<uint32_t>(index) >= static_cast<uint32_t>(kMaxSessionGamers)) {
        return false;
    }
    return GetSessionGamer(session, index) != nullptr || IsListed(kPlayers, kPlayerCount, index) ||
           IsListed(kAllPlayers, kAllPlayerCount, index);
}

/** IsRankedMatch @ 0x823ACF10 | size: 0x54 */
bool IsRankedMatch() {
    constexpr int kFlags = 0xEA0;
    constexpr uint8_t kIsRanked = 0x20;
    void* session = GetSession(0);
    return session != nullptr && (Field<uint8_t>(session, kFlags) & kIsRanked) != 0;
}

/** FindSessionGamer @ 0x823AD498 | size: 0x8C */
void* FindSessionGamer(int session, int connection) {
    for (int i = 0; i < kMaxSessionGamers; ++i) {
        void* gamer = GetSessionGamer(session, i);
        if (gamer != nullptr && FindGamerConnection(gamer) == connection) {
            return gamer;
        }
    }
    return nullptr;
}

void* FindGamerWithConnection(int connection) {
    void* gamer = FindSessionGamer(1, connection);
    return gamer != nullptr ? gamer : FindSessionGamer(0, connection);
}

void* GetOpponentGamer() {
    constexpr int kOpponentIndex = 0x1F4B4;
    return GetSessionGamer(0, Field<int32_t>(GetSessionManager(), kOpponentIndex));
}

/** GetOpponentId @ 0x823ACF68 | size: 0xB8 */
netGamerId* GetOpponentId() {
    constexpr int kOpponentIndex = 0x1F4B4;
    const int index = Field<int32_t>(GetSessionManager(), kOpponentIndex);
    if (void* gamer = GetSessionGamer(0, index)) {
        return &GamerId(gamer);
    }
    netCachedPlayer* const player = FindCachedPlayer(index);
    return player != nullptr ? &player->m_gamer : nullptr;
}

bool IsMatchSessionMember(void* gamer) {
    constexpr int kSession = 0xE8;   // the rlSession in a session of the game
    // The original reads near address 0 without a session.
    void* session = GetSession(0);
    return session != nullptr &&
           Field<rage::rlSession>(session, kSession).IsMember(static_cast<rage::rlGamer*>(gamer)->GetId());
}

} // namespace pongnet
