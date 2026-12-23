/**
 * pong_net_gamer_data.hpp — the data that a gamer shows to the others
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A bit buffer at +0xA5C of every gamer of the session manager. The one of the
 * local gamer is sent to the other members when it has changed.
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_message_data.hpp"

class Gamer;

namespace pongnet {

/** Bits of the values that have changed since the data was sent. */
enum netGamerChange : uint32_t {
    kSpectatorCountChanged = 0x001,
    kGamerRoleChanged = 0x002,
    kMatchIndexChanged = 0x004,
    kSpectatorIndexChanged = 0x008,
    kGamerCharacterChanged = 0x010,
    kGamerVariationChanged = 0x020,
    kGamerUnk41Changed = 0x040,
    kIsPlayingChanged = 0x080,
    kTournamentMatchChanged = 0x100,
    kGamerStatisticsChanged = 0x2000,
};

/** What a gamer wants in a match over system link. The shipped game never sets the second. */
enum netGamerJoinRole : int32_t { kJoinAsPlayer = 0, kJoinAsSpectator = 1 };

/** Position and size of a value in the data, and its bit in the changes. */
struct netGamerValue {
    int m_bit;
    int m_bitCount;
    uint32_t m_change = 0;
};

constexpr netGamerValue kMatchIndex{0, 7, kMatchIndexChanged};           // number in the first session, -1 without one
constexpr netGamerValue kSpectatorIndex{7, 7, kSpectatorIndexChanged};   // number in the second session
constexpr netGamerValue kGamerCharacter{14, 7, kGamerCharacterChanged};          // goes to +0x4C and +0x64 of the match settings
constexpr netGamerValue kGamerVariation{21, 7, kGamerVariationChanged};      // outfit of the character
constexpr netGamerValue kJoinRole{28, 3};   // see netGamerJoinRole; no change is noted for it
constexpr netGamerValue kSpectatorCount{31, 7, kSpectatorCountChanged};
constexpr netGamerValue kGamerRole{38, 3, kGamerRoleChanged};            // see netGamerRole
constexpr netGamerValue kGamerUnk41{41, 5, kGamerUnk41Changed};          // grows on the way from the lobby to the match
constexpr netGamerValue kIsPlaying{46, 2, kIsPlayingChanged};
constexpr netGamerValue kTournamentMatch{48, 6, kTournamentMatchChanged};   // number of the present match, -1 without one

/** The names follow from SetMatchPolicies and from the texts of the coordinators. */
enum netGamerRole : int32_t {
    kRolePlayer = 0,
    kRoleSpectator = 1,       // of a match in a session that he belongs to
    kRoleSpectatorOnly = 2,   // connected to one player only, see IsLocalGamerWatching
};


int32_t GetGamerValue(Gamer* gamer, const netGamerValue& value);   // @ 0x823B4508
/** Also marks the data as changed. Inlined in the original. */
void SetGamerValue(Gamer* gamer, const netGamerValue& value, int32_t newValue);

int32_t GetGamerCharacter(Gamer* gamer);         // @ 0x823B47B8
int32_t GetGamerVariation(Gamer* gamer);     // @ 0x823B4810
int32_t GetJoinRole(Gamer* gamer);           // @ 0x823B4868, a netGamerJoinRole
int32_t GetGamerRole(Gamer* gamer);          // @ 0x823B4B48
int32_t GetGamerUnk41(Gamer* gamer);         // @ 0x823B4D28
bool    IsPlaying(Gamer* gamer);           // @ 0x823B4E18
/** The number of a gamer in the first or the second session, -1 without one. Inlined in the original. */
int32_t GetSessionNumber(Gamer* gamer, int session);
void SetSessionNumber(Gamer* gamer, int session, int32_t number);   // @ 0x823B4560
int  GetSpectatorCount(Gamer* gamer);        // @ 0x823B4C30
/** Also chooses the connection settings that fit the role. @ 0x823B4A18 */
void SetGamerRole(Gamer* gamer, int32_t role);
void SetGamerCharacter(Gamer* gamer, int32_t character, int32_t variation);   // @ 0x823B4690
void SetGamerUnk41(Gamer* gamer, int32_t value);   // @ 0x823B4C88
void SetPlaying(Gamer* gamer, bool isPlaying);   // @ 0x823B4D80
void SetTournamentMatch(Gamer* gamer, int32_t match);   // @ 0x823B4E80
int32_t GetTournamentMatch(Gamer* gamer);    // @ 0x823B4F20
/** Role 0 or 1. @ 0x823B5748 */
bool IsSessionGamer(Gamer* gamer);
/** Role kRoleSpectatorOnly. @ 0x823B5828 */
bool IsWatching(Gamer* gamer);
/** Role 1 or 2. @ 0x823B57B8 */
bool IsSpectator(Gamer* gamer);
/** Whether there is an open connection to the gamer. @ 0x823B49A0 */
bool IsGamerConnected(Gamer* gamer);
/** Puts the values that have changed into a block for GamerUpdateMessage. @ 0x823B4F78 */
void WriteGamerChanges(Gamer* gamer, netDataBlock& block);
/** Takes over such a block for a gamer on another console. @ 0x823B5338 */
void ReadGamerChanges(Gamer* gamer, const netDataBlock& block);

void ClearSpectatorCount(Gamer* gamer);      // @ 0x823B4BA0
/** Counts one spectator less for the local gamer. @ 0x8239B358 */
void RemoveOneSpectator();

// ── Gamers of the sessions ──────────────────────────────────────────────────

/** Whether a gamer has a place in the first session. Inlined in the original. */
bool IsMatchSessionMember(Gamer* gamer);

} // namespace pongnet
