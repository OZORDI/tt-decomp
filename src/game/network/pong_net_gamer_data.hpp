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

/** Bits of the values that have changed since the data was sent. */
enum netGamerChange : uint32_t {
    kSpectatorCountChanged = 0x001,
    kGamerRoleChanged = 0x002,
    kMatchIndexChanged = 0x004,
    kSpectatorIndexChanged = 0x008,
    kGamerCharacterChanged = 0x010,
    kGamerVariationChanged = 0x020,
    kGamerStepChanged = 0x040,
    kIsPlayingChanged = 0x080,
    kTournamentMatchChanged = 0x100,
    kGamerStatisticsChanged = 0x2000,
};

/** What a gamer wants in a match over system link. The shipped game never sets the second. */
enum netGamerJoinRole : int32_t { kJoinAsPlayer = 0, kJoinAsSpectator = 1 };

constexpr uint32_t PackGamerValue(uint32_t bit, uint32_t bitCount) { return bit << 16 | bitCount; }

/** The values in the data: position in the upper 16 bits, size in the lower ones. */
enum netGamerValue : uint32_t {
    kMatchIndex = PackGamerValue(0, 7),        // number in the first session, -1 without one
    kSpectatorIndex = PackGamerValue(7, 7),    // number in the second session
    kGamerCharacter = PackGamerValue(14, 7),   // goes to +0x4C and +0x64 of the match settings
    kGamerVariation = PackGamerValue(21, 7),   // outfit of the character
    kJoinRole = PackGamerValue(28, 3),         // see netGamerJoinRole; no change is noted for it
    kSpectatorCount = PackGamerValue(31, 7),
    kGamerRole = PackGamerValue(38, 3),        // see netGamerRole
    kGamerStep = PackGamerValue(41, 5),        // grows on the way from the lobby to the match
    kIsPlaying = PackGamerValue(46, 2),
    kTournamentMatch = PackGamerValue(48, 6),  // number of the present match, -1 without one
};

/** The names follow from SetMatchPolicies and from the texts of the coordinators. */
enum netGamerRole : int32_t {
    kRolePlayer = 0,
    kRoleSpectator = 1,       // of a match in a session that he belongs to
    kRoleSpectatorOnly = 2,   // connected to one player only, see IsLocalGamerWatching
};

#if !TT_PLATFORM_XBOX360
/** For numbers of other consoles, which nobody checks later: the number, or `otherwise` if there is no such thing. */
int32_t KnownCharacter(int32_t character, int32_t otherwise);
int32_t KnownVariation(int32_t variation, int32_t otherwise);
#endif

int32_t GetGamerValue(Gamer* gamer, netGamerValue value);   // @ 0x823B4508
/** Also notes the change, see netGamerChange. Inlined in the original. */
void SetGamerValue(Gamer* gamer, netGamerValue value, int32_t newValue, uint32_t change = 0);

int32_t GetGamerCharacter(Gamer* gamer);         // @ 0x823B47B8
int32_t GetGamerVariation(Gamer* gamer);     // @ 0x823B4810
int32_t GetJoinRole(Gamer* gamer);           // @ 0x823B4868, a netGamerJoinRole
int32_t GetGamerRole(Gamer* gamer);          // @ 0x823B4B48
int32_t GetGamerStep(Gamer* gamer);          // @ 0x823B4D28
bool    IsPlaying(Gamer* gamer);           // @ 0x823B4E18
/** The number of a gamer in the first or the second session, -1 without one. Inlined in the original. */
int32_t GetSessionNumber(Gamer* gamer, int session);
void SetSessionNumber(Gamer* gamer, int session, int32_t number);   // @ 0x823B4560
int  GetSpectatorCount(Gamer* gamer);        // @ 0x823B4C30
/** Also chooses the connection settings that fit the role. @ 0x823B4A18 */
void SetGamerRole(Gamer* gamer, int32_t role);
void SetGamerCharacter(Gamer* gamer, int32_t character, int32_t variation);   // @ 0x823B4690
void SetGamerStep(Gamer* gamer, int32_t value);    // @ 0x823B4C88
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
