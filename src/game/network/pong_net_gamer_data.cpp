/**
 * pong_net_gamer_data.cpp — the data that a gamer shows to the others
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_gamer_data.hpp"

#include <cstring>
#include <iterator>

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_session_gamers.hpp"
#include "platform/platform.h"

namespace {

constexpr int32_t BitOf(netGamerValue value) { return static_cast<int32_t>(value >> 16); }
constexpr int BitCountOf(netGamerValue value) { return static_cast<int>(value & 0xFFFF); }

/** Marks the data as changed if the gamer takes part in a session. */
void MarkChanged(Gamer* gamer, uint32_t change) {
    if (gamer->IsLocal() && gamer->m_isShared) {
        gamer->m_changes |= change;
    }
}

} // namespace

#if !TT_PLATFORM_XBOX360
int32_t KnownCharacter(int32_t character, int32_t otherwise) {
    return character >= 0 && character < g_pCharDataMgr->m_count ? character : otherwise;
}

int32_t KnownVariation(int32_t variation, int32_t otherwise) {
    return variation >= 0 && variation < gdCrData::kMaxVariations ? variation : otherwise;
}
#endif

/** GetGamerValue @ 0x823B4508 | size: 0x54, inlined in most of the functions below */
int32_t GetGamerValue(Gamer* gamer, netGamerValue value) {
    rage::datBitBuffer& data = gamer->m_netData;
    const int32_t readBit = data.m_readBit;
    data.m_readBit = BitOf(value);
    int32_t result = 0;
    data.ReadS32(&result, BitCountOf(value));
    data.m_readBit = readBit;
#if !TT_PLATFORM_XBOX360
    if (value == kGamerCharacter) {
        return KnownCharacter(result, -1);      // as before the gamer has one
    }
    if (value == kGamerVariation) {
        return KnownVariation(result, -1);
    }
#endif
    return result;
}

void SetGamerValue(Gamer* gamer, netGamerValue value, int32_t newValue, uint32_t change) {
    rage::datBitBuffer& data = gamer->m_netData;
    const int32_t writeBit = data.m_writeBit;
    data.m_writeBit = BitOf(value);
    data.WriteSigned(newValue, BitCountOf(value));
    data.m_writeBit = writeBit;
    MarkChanged(gamer, change);
}

/** GetGamerCharacter @ 0x823B47B8 | size: 0x54 */
int32_t GetGamerCharacter(Gamer* gamer) {
    return GetGamerValue(gamer, kGamerCharacter);
}

/** GetGamerVariation @ 0x823B4810 | size: 0x54 */
int32_t GetGamerVariation(Gamer* gamer) {
    return GetGamerValue(gamer, kGamerVariation);
}

/** GetJoinRole @ 0x823B4868 | size: 0x58 */
int32_t GetJoinRole(Gamer* gamer) {
    return GetGamerValue(gamer, kJoinRole);
}

/** GetGamerRole @ 0x823B4B48 | size: 0x54 */
int32_t GetGamerRole(Gamer* gamer) {
    return GetGamerValue(gamer, kGamerRole);
}

/** GetGamerStep @ 0x823B4D28 | size: 0x54 */
int32_t GetGamerStep(Gamer* gamer) {
    return GetGamerValue(gamer, kGamerStep);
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
    SetGamerValue(gamer, kGamerRole, role, kGamerRoleChanged);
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
        SetGamerValue(gamer, kMatchIndex, number, kMatchIndexChanged);
    } else if (session == 1) {
        SetGamerValue(gamer, kSpectatorIndex, number, kSpectatorIndexChanged);
    }
}

/** SetGamerCharacter @ 0x823B4690 | size: 0x128 */
void SetGamerCharacter(Gamer* gamer, int32_t character, int32_t variation) {
    if (GetGamerValue(gamer, kGamerCharacter) != character) {
        SetGamerValue(gamer, kGamerCharacter, character, kGamerCharacterChanged);
    }
    if (GetGamerValue(gamer, kGamerVariation) != variation) {
        SetGamerValue(gamer, kGamerVariation, variation, kGamerVariationChanged);
    }
}

/** SetGamerStep @ 0x823B4C88 | size: 0xA0 */
void SetGamerStep(Gamer* gamer, int32_t value) {
    if (GetGamerValue(gamer, kGamerStep) != value) {
        SetGamerValue(gamer, kGamerStep, value, kGamerStepChanged);
    }
}

/** SetPlaying @ 0x823B4D80 | size: 0x98 */
void SetPlaying(Gamer* gamer, bool isPlaying) {
    if (IsPlaying(gamer) != isPlaying) {
        SetGamerValue(gamer, kIsPlaying, isPlaying ? 1 : 0, kIsPlayingChanged);
    }
}

/** SetTournamentMatch @ 0x823B4E80 | size: 0xA0 */
void SetTournamentMatch(Gamer* gamer, int32_t value) {
    if (GetGamerValue(gamer, kTournamentMatch) != value) {
        SetGamerValue(gamer, kTournamentMatch, value, kTournamentMatchChanged);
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
        kSpectatorCount, kGamerRole,  kMatchIndex, kSpectatorIndex,  kGamerCharacter,
        kGamerVariation, kGamerStep, kIsPlaying,  kTournamentMatch,
    };
    const uint32_t changes = gamer->m_changes;
    block.m_tag = static_cast<int16_t>(changes);
    block.m_byteCount = 0;
    for (int bit = 0; bit < static_cast<int>(std::size(kValues)); ++bit) {
        if ((changes & (1u << bit)) == 0) {
            continue;
        }
        const int32_t number = GetGamerValue(gamer, kValues[bit]);
        block.Append(static_cast<int8_t>(kValues[bit] == kIsPlaying ? number != 0 : number));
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
        SetGamerValue(gamer, kSpectatorCount, *bytes++, kSpectatorCountChanged);
    }
    if ((changes & kGamerRoleChanged) != 0) {
        SetGamerRole(gamer, *bytes++);
    }
    if ((changes & kMatchIndexChanged) != 0) {
        SetSessionNumber(gamer, 0, takeSigned());
    }
    if ((changes & kSpectatorIndexChanged) != 0) {
        SetSessionNumber(gamer, 1, takeSigned());
    }
    if ((changes & kGamerCharacterChanged) != 0) {
        const int32_t character = takeSigned();
        SetGamerCharacter(gamer, character, GetGamerVariation(gamer));
    }
    if ((changes & kGamerVariationChanged) != 0) {
        const int32_t variation = takeSigned();
        SetGamerCharacter(gamer, GetGamerCharacter(gamer), variation);
    }
    if ((changes & kGamerStepChanged) != 0) {
        SetGamerStep(gamer, *bytes++);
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
    rage::datBitBuffer& data = gamer->m_netData;
    const int32_t writeBit = data.m_writeBit;
    data.m_writeBit = BitOf(kSpectatorCount);
    if (data.WriteUnsigned(0, 1)) {   // the sign
        data.WriteUnsigned(0, BitCountOf(kSpectatorCount) - 1);
    }
    data.m_writeBit = writeBit;
    MarkChanged(gamer, kSpectatorCountChanged);
}

/** RemoveOneSpectator @ 0x8239B358 | size: 0xC4 */
void RemoveOneSpectator() {
    Gamer* gamer = GetLocalGamer();
    SetGamerValue(gamer, kSpectatorCount, GetSpectatorCount(gamer) - 1, kSpectatorCountChanged);
}

// ── Gamers of the sessions ──────────────────────────────────────────────────

bool IsMatchSessionMember(Gamer* gamer) {
    // The original reads near address 0 without a session.
    const rage::snSession* const session = GetSession(0);
    return session != nullptr && session->GetOnlineSession().IsMember(gamer->GetId());
}
