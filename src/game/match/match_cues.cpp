/**
 * match_cues.cpp — audio cues that announce the players and the match length
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdint>
#include <cstdio>

extern void* g_pGameData;           // @ 0x825EAB28  match settings and player slots
extern void* g_pAudioManager;       // @ 0x82606410  sound manager
extern "C" uint32_t g_randomState[2];   // @ 0x825CA2C8  value, carry

void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00 (was pg_9C00_g)  character of a player
void* pg_3AE0_g(void* cuePlayer, const char* cueName);          // @ 0x821B3AE0  looks the cue up and plays it

namespace {

struct CharacterView {
    uint8_t m_unk00[0x34];
    struct CueNames {
        uint8_t m_unk00[0x10];
        const char* m_pNames[2];    // +0x10  two forms of the character's name
    }* m_pCueNames;                 // +0x34
};

struct MatchSettingsView {
    uint8_t m_unk00[0x0C];
    uint8_t m_bTimed;               // +0x0C
    uint8_t m_unk0D[3];
    float m_timeLimit;              // +0x10  seconds
};

struct MatchLengthView {
    uint8_t m_unk00[0x12C];
    int32_t m_pointsSetting;        // +0x12C  0: 5, 1: 7, 2: 11, other: 21 points
    int32_t m_gamesSetting;         // +0x130  0: single game, 1: best of 3, other: best of 5
};

const int kCueNameSize = 128;

// Multiply-with-carry generator, 0 <= result < 1.
float NextRandomFraction() {
    const uint64_t next = static_cast<uint64_t>(g_randomState[0]) * 0x5CDCFAA7u + g_randomState[1];
    g_randomState[0] = static_cast<uint32_t>(next);
    g_randomState[1] = static_cast<uint32_t>(next >> 32);
    return static_cast<float>(g_randomState[0] & 0x7FFFFF) * 1.1920929e-07f;
}

int GetPointsPerGame(int pointsSetting) {
    switch (pointsSetting) {
    case 0:  return 5;
    case 1:  return 7;
    case 2:  return 11;
    default: return 21;
    }
}

}  // namespace

/**
 * PlayMatchIntroductionCues @ 0x821B2DA8 | size: 0x200 (was pg_2DA8_g)
 *
 * Plays "BANK:NAME_VS_NAME" and then the cue for the length of the match.
 * Both names use the same form, picked at random; when both players are the
 * same character it is always the second one.
 */
void PlayMatchIntroductionCues(void* cuePlayer) {
    const CharacterView* const player1 = static_cast<CharacterView*>(plrPlayerMgr_GetCharData(g_pGameData, 0));
    const CharacterView* const player2 = static_cast<CharacterView*>(plrPlayerMgr_GetCharData(g_pGameData, 1));

    const int nameForm = player1 == player2 || NextRandomFraction() >= 0.5f ? 1 : 0;

    // Name of the speech bank, inside the sound manager.
    const char* const bankName = static_cast<const char*>(g_pAudioManager) + 0x2C0;
    char cueName[kCueNameSize];
    snprintf(cueName, sizeof(cueName), "%s:%s_VS_%s", bankName, player1->m_pCueNames->m_pNames[nameForm],
             player2->m_pCueNames->m_pNames[nameForm]);
    pg_3AE0_g(cuePlayer, cueName);

    const MatchLengthView* const length = static_cast<MatchLengthView*>(g_pGameData);
    const MatchSettingsView* const settings = static_cast<MatchSettingsView*>(g_pGameData);
    const int points = GetPointsPerGame(length->m_pointsSetting);

    if (settings->m_bTimed) {
        const int minutes = static_cast<int>(settings->m_timeLimit * (1.0f / 60.0f));
        snprintf(cueName, sizeof(cueName), "%s:%dPOINTS_%dMINUTES", bankName, points, minutes);
    } else if (length->m_gamesSetting == 0) {
        snprintf(cueName, sizeof(cueName), "%s:SINGLEGAME_%dPOINTS", bankName, points);
    } else {
        const int games = length->m_gamesSetting == 1 ? 3 : 5;
        snprintf(cueName, sizeof(cueName), "%s:BESTOF%d_%dPOINTS", bankName, games, points);
    }
    pg_3AE0_g(cuePlayer, cueName);
}
