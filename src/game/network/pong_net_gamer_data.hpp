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

/** The id of a gamer, at +0x60. */
netGamerId& GamerId(void* gamer);
/** Name of a gamer, at +0x4C. */
const char* GamerName(void* gamer);

int32_t GetGamerValue(void* gamer, const netGamerValue& value);   // inlined in the original
/** Also marks the data as changed. Inlined in the original. */
void SetGamerValue(void* gamer, const netGamerValue& value, int32_t newValue);

int32_t GetGamerCharacter(void* gamer);         // @ 0x823B47B8
int32_t GetGamerVariation(void* gamer);     // @ 0x823B4810
int32_t GetGamerRole(void* gamer);          // @ 0x823B4B48
int32_t GetGamerUnk41(void* gamer);         // @ 0x823B4D28
bool    IsPlaying(void* gamer);           // @ 0x823B4E18
/** The number of a gamer in the first or the second session, -1 without one. Inlined in the original. */
int32_t GetSessionNumber(void* gamer, int session);
void SetSessionNumber(void* gamer, int session, int32_t number);   // @ 0x823B4560
int  GetSpectatorCount(void* gamer);        // @ 0x823B4C30
/** Also chooses the connection settings that fit the role. @ 0x823B4A18 */
void SetGamerRole(void* gamer, int32_t role);
void SetGamerCharacter(void* gamer, int32_t character, int32_t variation);   // @ 0x823B4690
void SetGamerUnk41(void* gamer, int32_t value);   // @ 0x823B4C88
void SetPlaying(void* gamer, bool isPlaying);   // @ 0x823B4D80
void SetTournamentMatch(void* gamer, int32_t match);   // @ 0x823B4E80
int32_t GetTournamentMatch(void* gamer);    // @ 0x823B4F20
/** Role 0 or 1. @ 0x823B5748 */
bool IsSessionGamer(void* gamer);
/** Role kRoleSpectatorOnly. @ 0x823B5828 */
bool IsWatching(void* gamer);
/** Role 1 or 2. @ 0x823B57B8 */
bool IsSpectator(void* gamer);
/** Whether there is an open connection to the gamer. @ 0x823B49A0 */
bool IsGamerConnected(void* gamer);
/** Puts the values that have changed into a block for GamerUpdateMessage. @ 0x823B4F78 */
void WriteGamerChanges(void* gamer, netDataBlock& block);
/** Takes over such a block for a gamer on another console. @ 0x823B5338 */
void ReadGamerChanges(void* gamer, const netDataBlock& block);

void ClearSpectatorCount(void* gamer);      // @ 0x823B4BA0
/** Counts one spectator less for the local gamer. @ 0x8239B358 */
void RemoveOneSpectator();

// ── Gamers of the sessions ──────────────────────────────────────────────────

/** Gamer number `index` of a session, null without one. @ 0x823AD430 */
void* GetSessionGamer(int session, int index);
/** What the player with a number in the first session has chosen, also if he has left. @ 0x823B26C0, 0x823B2768 */
int32_t GetPlayerCharacter(int index);
int32_t GetPlayerVariation(int index);
/** Also true for a player who has left but is still in a list of players. @ 0x823B2810 */
bool IsKnownPlayer(int session, int index);
/** Gamer of a session that this machine has the connection to. @ 0x823AD498 */
void* FindSessionGamer(int session, int connection);
/** The same in all sessions, the second one first. Inlined in the original. */
void* FindGamerWithConnection(int connection);
/** The other player of the match, null without one. Inlined in the original. */
void* GetOpponentGamer();
/** Id of the other player, also if he has left. Null without one. @ 0x823ACF68 */
netGamerId* GetOpponentId();
/** Gamer with this id in a session, null without one. @ 0x823ACCF8 */
void* FindSessionGamer(int session, const netGamerId& id);
/** The gamer that a session belongs to, null without one. @ 0x823AD020 */
void* GetSessionHost(int session);
/** The local gamer has the role kRoleSpectatorOnly. @ 0x823B2BA8 */
bool IsLocalGamerWatching();
/** The local gamer is a member of the second session. @ 0x823B2C08 */
bool IsLocalGamerInSpectatorSession();
/** The first session was made for ranked matches, whose results are written. @ 0x823ACF10 */
bool IsRankedMatch();
/** Whether a gamer has a place in the first session. Inlined in the original. */
bool IsMatchSessionMember(void* gamer);

} // namespace pongnet
