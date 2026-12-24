/**
 * gd_game_data.cpp — settings of the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_game_data.hpp"

#include "game/match/match_score.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/pong_controls.hpp"
#include "game/random_order.hpp"
#include "game/table_dims.hpp"
#include "gd_char_data.hpp"
#include "gd_cr_data.hpp"
#include "gd_unlock_data.hpp"
#include "gd_unlock_mgr.hpp"
#include "rage/sys_param.hpp"

sysParam g_noFrontEnd("nofe");                           // @ 0x825CB104
sysParam g_playersOption("players");                     // @ 0x825CB154
sysParam g_winningScore("winningscore");                 // @ 0x825CB208
sysParam g_gamesPerMatch("gamespermatch");               // @ 0x825CB21C
sysParam g_controlConfigOption("controlcfg");            // @ 0x825CB2A8
sysParam g_controlMapOption("controlmap");               // @ 0x825CB2BC
sysParam g_userInputOption("userinput");                 // @ 0x825CB2D0
sysParam g_characterOption("charid");                    // @ 0x825CB2E4
sysParam g_loadAllLevels("loadalllevels");               // @ 0x825CB2F8
sysParam g_loadAllCharacters("loadallcharacters");       // @ 0x825CB30C
sysParam g_loadAllCharactersHighRes("loadallcharshires");    // @ 0x825CB320
sysParam g_loadAllCharactersLowRes("loadallcharslowres");    // @ 0x825CB334
sysParam g_loadAllAmbiences("loadallambs");              // @ 0x825CB348
sysParam g_loadAllLevelAmbiences("loadalllvlambs");      // @ 0x825CB35C
sysParam g_loadAllCharacterAmbiences("loadallcharambs"); // @ 0x825CB370
sysParam g_loadAllPaddles("loadallpaddles");             // @ 0x825CB384
sysParam g_loadAllPortraits("loadallportraits");         // @ 0x825CB398
sysParam g_loggingEnabled("loggingEnabled");             // @ 0x825CB3AC

sysParam g_networkedShotTester("networkedShotTester");   // @ 0x825CB3C0

bool g_unk8260648E = false;                              // @ 0x8260648E  cleared here and never read

extern "C" const int32_t g_defaultSlotCharacters[2];     // @ 0x825C76EC
extern "C" const float g_onFireTimes[3];                 // @ 0x825C76DC  for the flags of m_onFire
extern pongTableDims* g_pGlobalClock;                    // @ 0x8271A304
extern void* g_pActiveCamera;                            // @ 0x8271A32C
extern int32_t ActiveCamera_IsFirstShotSet(void* matchConfig);  // @ 0x821E7CC0 (was pongPlayer_7CC0_g)
extern MatchScore* g_pMatchData;                         // @ 0x825EAB2C
extern "C" const float g_identityMatrix[16];             // @ 0x825CB800

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

/** gdGameData::IsOnlineMatch @ 0x821C9D68 | size: 0x60 */
bool gdGameData::IsOnlineMatch() const {
    return (m_bXboxLive || m_systemLinkRole != 0) && m_bNetworkMatch;
}

/** gdGameData::GetGamePaceBias @ 0x821C8E88 | size: 0x74 (was pongPlayer_8E88_g) */
float gdGameData::GetGamePaceBias() const {
    return IsInOnlineSession() || g_networkedShotTester.IsSet() ? m_gamePaceNetworkBias : m_gamePaceNormalBias;
}

/** gdGameData::SetControllerLayout @ 0x821C9C60 | size: 0x70 (was pongPlayer_9C60_g) */
void gdGameData::SetControllerLayout(int player, uint32_t layout) {
    const uint8_t setting = static_cast<uint8_t>(ActiveCamera_IsFirstShotSet(g_pActiveCamera));
    const int32_t controller = g_pInputDataMgr->m_playerControllers[player];
    if (controller < 0 || controller >= 4) {
        return;
    }
    ControllerRecord& record = g_pInputDataMgr->m_records[controller];
    record.m_layout = layout;
    record.ApplyLayout(m_bFarSide[player], setting);
}

/** gdGameData::SetOnFire @ 0x821C9870 | size: 0xA4 (was pongMatchSlots_SetTrackedColumn) */
void gdGameData::SetOnFire(int player, int index) {
    m_onFireTimeLeft[player] = g_onFireTimes[index];
    NotifiedFlag& flag = m_onFire[player][index];
    if (!flag.m_isSet) {
        PostGameMessage(msgPlyr::kJustGotOnFire, static_cast<uint8_t>(1 << player) | 0x40, 1, &index);
        m_bGotOnFire[player] = true;
    }
    flag.Set(true);
}

/** gdGameData::ResetOnFire @ 0x821C9918 | size: 0xF8 (was pongMatchSlots_ResetTrackedColumns) */
void gdGameData::ResetOnFire(int player) {
    for (int i = 0; i < 3; ++i) {
        if (m_onFire[player][i].m_isSet) {
            PostGameMessage(msgPlyr::kJustLostOnFire, static_cast<uint8_t>(1 << player) | 0x40, 1, &i);
            break;
        }
    }
    m_onFireTimeLeft[player] = 0.0f;
    for (NotifiedFlag& flag : m_onFire[player]) {
        flag.Clear();
    }
    m_onFireStartTime[player] = 0.0f;
}

/** gdGameData::GetPlayerArea @ 0x821C9CD0 | size: 0x94 (was pongPlayer_9CD0_g) */
void gdGameData::GetPlayerArea(int player, float* lower, float* upper) const {
    lower[1] = 0.0f;
    upper[1] = 0.0f;
    lower[0] = m_areaWidth * -0.5f;
    upper[0] = m_areaWidth * 0.5f;
    const float tableEnd = g_pGlobalClock->m_extentZ * 0.5f;
    if (m_bFarSide[player]) {
        lower[2] = m_areaDistance + tableEnd;
        upper[2] = m_areaLength + lower[2];
    } else {
        upper[2] = -tableEnd - m_areaDistance;
        lower[2] = upper[2] - m_areaLength;
    }
}

namespace {

void SetOption(uint32_t& options, uint32_t option, bool isSet) {
    options = isSet ? options | option : options & ~option;
}

/** The next number of a list of `count`, from the other end after the last. */
int32_t StepInList(int32_t index, int32_t step, int32_t count) {
    index += step;
    if (count == 1) {
        return 0;
    }
    if (count < 1) {
        return index;
    }
    return index % count + (index < 0 ? count : 0);
}

}  // namespace

/** gdGameData::CalculateVariation @ 0x821C95A8 | size: 0x2C8 */
int32_t gdGameData::CalculateVariation(int player, int32_t character, int32_t lod, int32_t choice) {
    PlayerSetup& setup = m_players[player];
    if (setup.m_character != character || setup.m_lod != lod) {
        setup = {character, -1, lod};
    }
    PlayerSetup& wish = m_wishes[player];
    wish = setup;

    const gdCrData* const creature = g_pCharDataMgr->m_ppCharacters[character]->m_pCreature;
    const int32_t count = creature->m_variationCount;
    if (choice >= 0 && choice < count) {
        setup.m_variation = choice;
        wish.m_variation = choice;
        return choice;
    }
    if (choice == VARIATION_KEEP && setup.m_variation >= 0 && setup.m_variation < count) {
        return setup.m_variation;
    }

    int32_t variation = -1;
    if (choice == VARIATION_RANDOM) {
        variation = NextRandom() % count;
    } else if (choice != VARIATION_KEEP && choice != VARIATION_FIRST) {
        variation = setup.m_variation;
    }
    const bool isBackwards = choice != VARIATION_KEEP && choice != VARIATION_FIRST && choice != VARIATION_RANDOM &&
                             choice != VARIATION_NEXT;
    bool isTaken = true;
    int attempt = 0;
    for (; isTaken && (attempt == 0 || attempt < count); ++attempt) {
        variation = StepInList(variation, isBackwards ? -1 : 1, count);
        if (attempt == 0) {
            wish.m_variation = variation;
        }
        isTaken = g_pUnlockMgr->IsLockedForAll(UNLOCK_GROUP_OUTFITS, creature->m_modelNames[0][variation]);
        for (int other = 0; other < kMaxPlayers && !isTaken; ++other) {
            isTaken = other != player && m_players[other].m_character == character &&
                      m_players[other].m_variation == variation;
        }
    }
    if (attempt >= count) {     // also if the last one is free
        rage_DebugLog("gdGameData::CalculateVariation() - unable to find unique variation for player %d", player);
    }
    setup.m_variation = variation;
    return variation;
}

/** gdGameData::Reset @ 0x821C8F00 | size: 0x6A8 (was atSingleton_vfn_5) */
void gdGameData::Reset() {
    m_loadOptions = 0;
    SetOption(m_loadOptions, LOAD_ALL_LEVELS, g_loadAllLevels.IsSet());
    SetOption(m_loadOptions, LOAD_ALL_CHARACTERS, g_loadAllCharacters.IsSet());
    SetOption(m_loadOptions, LOAD_ALL_CHARACTERS_HIGH_RES, g_loadAllCharactersHighRes.IsSet());
    SetOption(m_loadOptions, LOAD_ALL_CHARACTERS_LOW_RES, g_loadAllCharactersLowRes.IsSet());
    SetOption(m_loadOptions, LOAD_ALL_AMBIENCES, g_loadAllAmbiences.IsSet());
    SetOption(m_loadOptions, LOAD_ALL_LEVEL_AMBIENCES, g_loadAllLevelAmbiences.IsSet());
    SetOption(m_loadOptions, LOAD_ALL_CHARACTER_AMBIENCES, g_loadAllCharacterAmbiences.IsSet());
    SetOption(m_loadOptions, LOAD_ALL_PADDLES, g_loadAllPaddles.IsSet());
    SetOption(m_loadOptions, LOAD_ALL_PORTRAITS, g_loadAllPortraits.IsSet());
    SetOption(m_loadOptions, LOGGING_ENABLED, g_loggingEnabled.IsSet());

    m_gameType = 0;
    m_bRematchChosen = 0;
    m_bShowRematchMenu = 0;
    m_bPauseAllowed = 1;
    m_bQuitRequested = m_bRestartMatch = m_bRestartDrill = m_bMatchRestarted = m_bShowTrainingMenu = false;
    int playerCount = kMaxPlayers;
    g_playersOption.Get(playerCount);
    m_playerCount = static_cast<uint8_t>(playerCount);
    m_quitReason = 1;
    m_unk34 = -1;

    // The option is read, but every player gets the first layout.
    int layouts[kMaxPlayers] = {0, 0};
    g_controlConfigOption.Get(layouts);
    for (const int32_t controller : g_pInputDataMgr->m_playerControllers) {
        if (controller > -1 && controller < 4) {
            g_pInputDataMgr->m_records[controller].m_layout = 0;
        }
    }
    int controllers[kMaxPlayers] = {-1, -1};
    g_controlMapOption.Get(controllers);
    for (int player = 0; player < kMaxPlayers; ++player) {
        g_pInputDataMgr->m_playerControllers[player] = controllers[player] < 0 ? player : controllers[player];
    }
    int isUser[kMaxPlayers] = {0, 0};
    g_userInputOption.Get(isUser);
    for (int player = 0; player < kMaxPlayers; ++player) {
        m_controlModes[player] = isUser[player] != 0 ? CONTROL_HUMAN : CONTROL_CPU;
    }
    m_bFarSide[0] = m_bFarSideAtStart[0] = true;
    m_bFarSide[1] = m_bFarSideAtStart[1] = false;
    m_pPlayerMatrices[0] = m_pPlayerMatrices[1] = reinterpret_cast<const rage::cmMatrix34*>(g_identityMatrix);

    int characters[kMaxPlayers] = {-1, -1};
    m_bCharactersForced = g_characterOption.Get(characters) != 0 && g_noFrontEnd.IsSet();
    for (int player = 0; player < kMaxPlayers; ++player) {
        SetCharacter(player, characters[player] < 0 ? g_defaultSlotCharacters[player] : characters[player], 0);
        m_players[player].m_lod = m_wishes[player].m_lod = 0;
    }

    m_pointsSetting = 2;
    int pointsToWin;
    m_pointsToWin = g_winningScore.Get(pointsToWin) ? pointsToWin : 11;
    m_gamesSetting = 1;
    int gamesToWin;
    m_gamesToWin = g_gamesPerMatch.Get(gamesToWin) ? gamesToWin : 2;
    m_serveSetting = 0;
    m_pointsPerServe = 2;
    m_winningMargin = 2;
    g_pMatchData->m_points[0] = g_pMatchData->m_points[1] = 0;
    if (!g_pMatchData->m_bNoMessages) {
        PostGameMessagef(msgGame::kSetScores, 0x80, "ii", 0, 0);
    }

    m_bNetworkMatch = false;
    m_bXboxLive = false;
    m_systemLinkRole = 0;
    m_bHost = true;
    m_networkVersion = 1000;
    m_areaWidth = 5.4f;
    m_areaLength = 3.4f;
    m_areaDistance = 0.6f;
    m_middleWidth = 0.5f;
    for (int player = 0; player < kMaxPlayers; ++player) {
        m_gamePace[player] = 0.0f;
        m_gamePaceDelta[player] = 0.05f;
        m_onFireTimeLeft[player] = 0.0f;
        m_onFireStartTime[player] = 0.0f;
        m_bGotOnFire[player] = false;
        for (NotifiedFlag& flag : m_onFire[player]) {
            flag.Clear();
        }
    }
    m_minGamePaceDelta = 0.0f;
    m_gamePaceFactor = 2.0f;
    m_unk128 = 0;
    m_gamePaceNormalBias = 0.0f;
    m_bTimedPoints = false;
    m_timeLimit = 0.0f;
    m_bCanResume = false;
    m_gamePaceStart = 5;
    m_maxGamePaceDelta = 0.1f;
    m_rallyThreshold = 5;
    m_trainingType = 0;
    m_bAIBattle = false;
    m_gamePaceNetworkBias = -0.6f;
    m_bUseKeptFrame = false;
    g_unk8260648E = false;
}
