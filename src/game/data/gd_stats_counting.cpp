/**
 * gd_stats_counting.cpp — counts what happens in the matches
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Player A is player 0 and starts on half A of the table. Offline matches count for both humans at the
 * console, online matches only change the few online values and those of the match.
 */

#include "game/network/pong_live_manager.hpp"
#include "gd_stats_mgr.hpp"

#include "gd_char_data.hpp"
#include "gd_game_data.hpp"
#include "gd_options_data.hpp"
#include "player_slots.hpp"

#include "../ball/pong_ball.hpp"
#include "../match/match_score.hpp"
#include "../match/pong_message_ids.hpp"
#include "../network/pong_match_properties.hpp"
#include "../player/pong_player.hpp"
#include "../pong_controls.hpp"
#include "rage/math/refined_estimate.hpp"
#include "rage/misc/rage_cm_types.hpp"

extern MatchScore* g_pMatchData;                // @ 0x825EAB2C
extern void* g_pPlayerMgr;                      // @ 0x82606430

extern void PostGameMessage(int messageId, int targets, int count, void* arguments);    // @ 0x8225E6E0
extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, no-op in the shipped game
extern bool IsStretchedHit(int32_t hitZone);       // @ 0x821D6050  lunges and hits at a bad distance or time

namespace {

const int kMessageTargetsUi = 0x40;
const int kMessageTargetsStats = 0x80;

// xmlNodeStructHitZone
enum HitZone {
    HIT_ZONE_NONE = -1,         // the ball was missed
    HIT_ZONE_FH = 1,
    HIT_ZONE_FH_LUNGE = 2,
    HIT_ZONE_FH_LUNGE_FAR = 3,
    HIT_ZONE_FH_SLAM = 4,
    HIT_ZONE_FH_OTT = 6,
    HIT_ZONE_FH_JIT = 8,
    HIT_ZONE_BH = 9,
    HIT_ZONE_BH_LUNGE = 10,
    HIT_ZONE_BH_LUNGE_FAR = 11,
    HIT_ZONE_BH_SLAM = 12,
    HIT_ZONE_BH_OTT = 14,
    HIT_ZONE_BH_JIT = 16,
};

// xmlNodeStructSwingType
enum SwingType {
    SWING_SOFT = 3,
    SWING_SPECIAL = 6,
    SWING_ITZ_SLAM = 8,         // the first of those that use the focus meter
    SWING_ITZ_MAX = 11,
};

// Values of gdStatsOfflineGeneral for each spin.
const gdStatsOfflineGeneral::Value kHitsBySpin[] = {
    gdStatsOfflineGeneral::VALUE_HITS_TOPSPIN,
    gdStatsOfflineGeneral::VALUE_HITS_BACKSPIN,
    gdStatsOfflineGeneral::VALUE_HITS_SIDESPIN_2,
    gdStatsOfflineGeneral::VALUE_HITS_SIDESPIN_3,
};
const gdStatsOfflineGeneral::Value kPointsBySpin[] = {
    gdStatsOfflineGeneral::VALUE_POINTS_TOPSPIN,
    gdStatsOfflineGeneral::VALUE_POINTS_BACKSPIN,
    gdStatsOfflineGeneral::VALUE_POINTS_SIDESPIN_2,
    gdStatsOfflineGeneral::VALUE_POINTS_SIDESPIN_3,
};

int Abs(int value) {
    return value < 0 ? -value : value;
}

bool IsHuman(int player) {
    return g_pGameData->m_controlModes[player] == gdGameData::CONTROL_HUMAN;
}

/** The controller of a player, or NO_CONTROLLER if the computer or somebody else plays. */
int GetController(int player) {
    if (IsHuman(player)) {
        const int controller = g_pInputDataMgr->m_playerControllers[player];
        if (controller >= 0 && controller < gdStatsMgr::kControllerCount) {
            return controller;
        }
    }
    return gdStatsMgr::NO_CONTROLLER;
}

/** Same, and NO_CONTROLLER in every online match. */
int GetOfflineController(int player) {
    return g_pGameData->IsOnlineMatch() ? gdStatsMgr::NO_CONTROLLER : GetController(player);
}

/** The group for matches against this opponent. */
gdStatsMgr::Group GetMatchGroup(int opponent) {
    return IsHuman(opponent) ? gdStatsMgr::GROUP_OFFLINE_HUMAN : gdStatsMgr::GROUP_OFFLINE_CPU;
}

bool IsRankedMatch() {
    int32_t gameType;
    return g_pLiveManager->GetGameType(&gameType) && gameType == pongMatchProperties::GAME_TYPE_RANKED;
}

int GetPlayedCharacter(int player) {
    if (g_pPlayerMgr == nullptr) {
        rage_DebugLog("PLAYERMANAGER does not exist yet, there is no loaded character!");
        return 0;
    }
    return GetSlotCharacter(player);
}

const pongPlayer& GetPlayer(int player) {
    const PlayerManagerView* const manager = static_cast<const PlayerManagerView*>(g_pPlayerMgr);
    return *manager->m_pPlayers[manager->m_slotPlayers[player]];
}

/** True while one of the three gdGameData::m_onFire of the player is set. */
bool IsPlayerOnFire(int player) {
    for (const gdGameData::NotifiedFlag& flag : g_pGameData->m_onFire[player]) {
        if (flag.m_isSet) {
            return true;
        }
    }
    return false;
}

bool IsSlam(int hitZone) {
    return hitZone == HIT_ZONE_FH_SLAM || hitZone == HIT_ZONE_BH_SLAM;
}

bool IsSpecialSwing(int swing) {
    return swing == SWING_SPECIAL || swing == SWING_ITZ_MAX;
}

bool IsFocusSwing(int swing) {
    return swing >= SWING_ITZ_SLAM;
}

/** 0: in the middle of the table, 1 or 2: on one side of it as seen by the player. */
int GetSide(const rage::cmVec4& position) {
    if (position.x == 0.0f) {
        return 0;
    }
    const bool isSecondSide = (position.z > 0.0f && position.x > 0.0f) || (position.z < 0.0f && position.x < 0.0f);
    return isSecondSide ? 2 : 1;
}

/** Side spin 2 pulls the opponent to side 1, side spin 3 to side 2. */
bool IsForcedBySpin(int spin, int side) {
    return (spin == pongBallHitData::SPIN_POSITIVE_Y && side == 1) ||
           (spin == pongBallHitData::SPIN_NEGATIVE_Y && side == 2);
}

/** The strongest spin that is above the limit, or -1. */
int GetSpin(const vec3& spinAxis, float limit) {
    const float strengths[] = {
        spinAxis.x < 0.0f ? -spinAxis.x : 0.0f,     // SPIN_NEGATIVE_X
        spinAxis.x > 0.0f ? spinAxis.x : 0.0f,      // SPIN_POSITIVE_X
        spinAxis.y > 0.0f ? spinAxis.y : 0.0f,      // SPIN_POSITIVE_Y
        spinAxis.y < 0.0f ? -spinAxis.y : 0.0f,     // SPIN_NEGATIVE_Y
    };
    int spin = -1;
    float strongest = limit;
    for (int i = 0; i < 4; ++i) {
        if (strengths[i] > 0.0f && strengths[i] > strongest) {
            strongest = strengths[i];
            spin = i;
        }
    }
    return spin;
}

float GetDistance(const rage::cmVec4& position, const vec3& ball) {
    const float x = position.x - ball.x;
    const float y = position.y - ball.y;
    const float z = position.z - ball.z;
    return rage::RefinedLength(x * x + y * y + z * z);
}

/** From the line through the middles of both halves of the table. */
float GetDistanceFromCenterLine(const rage::cmVec4& position) {
    return GetDistance(position, vec3{0.0f, position.y, position.z});
}

gdStatsGame::Hit& AddEmptyHit(gdStatsGame& game) {
    gdStatsGame::Hit& hit = game.AddHit();
    hit.m_speed = 0.0f;
    hit.m_spin = 0;
    hit.m_type = HIT_ZONE_NONE;
    hit.m_swing = 0;
    hit.m_opponentSwing = -1;
    hit.m_bNet = false;
    hit.m_bounces = 0;
    hit.m_bForcedWide = false;
    hit.m_bForcedBySpin = false;
    hit.m_focus = 0.0f;
    hit.m_aimDistance = 0.0f;
    return hit;
}

float GetFocus(const pongPlayer& player) {
    return player.m_swingLogic.m_focusMeter.m_value * 0.001f - player.m_swingLogic.m_focusMeterGhost.m_value * 0.001f;
}

/** To the user interface; one bit says for which player. */
void PostUpdate(int messageId, int player) {
    PostGameMessage(messageId, kMessageTargetsUi | (player == 0 ? 1 : 2), 0, nullptr);
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Messages
// ─────────────────────────────────────────────────────────────────────────────

/** gdStatsMgr::ResetPlayers, expanded inline */
void gdStatsMgr::ResetPlayers() {
    for (PlayerStats& player : m_players) {
        player.m_pMatch->Reset();
        player.m_pGame->Reset();
    }
}

/** gdStatsMgr::Process @ 0x821E22E0 | size: 0xDB0 */
void gdStatsMgr::Process(const pongMessage* message) {
    switch (message->m_id) {
    case msgGame::kEnterPreMatch:
        if (!g_pGameData->m_bMatchRestarted) {
            m_bCircuitCounted = false;
        }
        ResetPlayers();
        break;

    case msgGame::kEnterPreGame:
        for (PlayerStats& player : m_players) {
            player.m_pGame->Reset();
        }
        break;

    case msgGame::kReadyServeA:
    case msgGame::kReadyServeB:
        m_lastBounce = TABLE_NONE;
        m_server = message->m_id == msgGame::kReadyServeA ? 0 : 1;
        for (PlayerStats& player : m_players) {
            player.m_pGame->m_hitCount = 0;
            player.m_pGame->m_values[gdStatsGame::VALUE_RALLY_LENGTH].Reset();
            player.m_pGame->m_values[gdStatsGame::VALUE_RALLY_START].Reset();
        }
        break;

    case msgGame::kServeLet: {
        const int controller = GetOfflineController(m_server);
        if (controller != NO_CONTROLLER) {
            GetValue(controller, GROUP_OFFLINE_GENERAL, gdStatsOfflineGeneral::VALUE_LETS)->Increment();
        }
        m_players[m_server].m_pMatch->GetValue(gdStatsMatch::VALUE_LETS)->Increment();
        break;
    }

    case msgGame::kServeFault: {
        int kind = 0;
        Message_ReadArguments(message, "i", &kind);
        const int controller = GetOfflineController(m_server);
        if (controller != NO_CONTROLLER) {
            GetValue(controller, GROUP_OFFLINE_GENERAL, gdStatsOfflineGeneral::VALUE_FAULTS)->Increment();
        }
        m_players[m_server].m_pMatch->GetValue(gdStatsMatch::VALUE_FAULTS)->Increment();
        m_players[m_server].m_pGame->AddServeResult(kind == 1 ? gdStatsGame::SERVE_FAULT_NET
                                                              : gdStatsGame::SERVE_FAULT_OTHER);
        break;
    }

    case msgGame::kServeSuccess:
        m_players[m_server].m_pGame->AddServeResult(gdStatsGame::SERVE_GOOD);
        break;

    case msgGame::kServeAce:
        m_players[m_server].m_pMatch->GetValue(gdStatsMatch::VALUE_ACES)->Increment();
        break;

    case msgGame::kReturnOutA:
    case msgGame::kReturnOutB: {
        const int controller = GetOfflineController(message->m_id == msgGame::kReturnOutA ? 0 : 1);
        if (controller != NO_CONTROLLER) {
            GetValue(controller, GROUP_OFFLINE_GENERAL, gdStatsOfflineGeneral::VALUE_RETURNS_OUT)->Increment();
        }
        break;
    }

    case msgGame::kReturnNetA:
        OnReturnNet(0, false);
        break;
    case msgGame::kReturnNetB:
        OnReturnNet(1, false);
        break;
    case msgGame::kReturnNetGrazeA:
        OnReturnNet(0, true);
        break;
    case msgGame::kReturnNetGrazeB:
        OnReturnNet(1, true);
        break;

    case msgGame::kDeuce:
        for (PlayerStats& player : m_players) {
            player.m_pMatch->GetValue(gdStatsMatch::VALUE_DEUCES)->Increment();
        }
        break;

    case msgGame::kPointScoredA:
        OnPointWon(0);
        break;
    case msgGame::kPointScoredB:
        OnPointWon(1);
        break;
    case msgGame::kGameWinnerA:
        OnGameWon(0);
        break;
    case msgGame::kGameWinnerB:
        OnGameWon(1);
        break;

    case msgGame::kMatchWinnerA:
    case msgGame::kMatchWinnerB: {
        int gameWinner = 0;     // of the last game, if there was one
        Message_ReadArguments(message, "i", &gameWinner);
        if (gameWinner == 0 || gameWinner == 1) {
            OnGameWon(gameWinner);
        }
        OnMatchWon(message->m_id == msgGame::kMatchWinnerA ? 0 : 1);
        break;
    }

    case msgGame::kTourneyWinner:
        OnTourneyWon(0);
        break;

    case msgBall::kBouncePaddleA:
        if (m_server == 0 && m_players[1].m_pGame->m_hitCount <= 0) {
            OnServe(0);
        } else {
            OnHit(0);
        }
        break;
    case msgBall::kBouncePaddleB:
        if (m_server == 1 && m_players[0].m_pGame->m_hitCount <= 0) {
            OnServe(1);
        } else {
            OnHit(1);
        }
        break;

    case msgBall::kMissPaddleA:
        if (m_lastBounce == TABLE_A) {
            OnMissedBall(0);
        }
        break;
    case msgBall::kMissPaddleB:
        if (m_lastBounce == TABLE_B) {
            OnMissedBall(1);
        }
        break;

    case msgBall::kBounceTableA:
        m_lastBounce = TABLE_A;
        if (m_lastHitter != 0) {
            OnShotLanded();
        }
        break;
    case msgBall::kBounceTableB:
        m_lastBounce = TABLE_B;
        if (m_lastHitter != 1) {
            OnShotLanded();
        }
        break;

    case msgUI::kCharactersSelected: {
        if (g_pGameData->IsOnlineMatch()) {
            break;
        }
        int characters[kPlayerCount];
        Message_ReadArguments(message, "ii", &characters[0], &characters[1]);
        for (int player = 0; player < kPlayerCount; ++player) {
            if (characters[player] < 0) {
                continue;
            }
            const int controller = GetController(player);
            if (controller != NO_CONTROLLER) {
                GetCharacters(controller)
                    ->m_pCharacters[characters[player]][gdStatsOfflineCharacter::VALUE_CHOSEN]
                    .Increment();
                UpdateFavorite(gdStatsOfflineGeneral::VALUE_MOST_CHOSEN, controller);
            }
        }
        break;
    }

    case msgUI::kUserSignedIn:
    case msgUI::kUserSignedOut: {
        int controller;
        Message_ReadArguments(message, "i", &controller);
        if (static_cast<uint32_t>(controller) < kControllerCount) {
            for (gdStatsGroup* group : m_groups[controller].m_groups) {
                group->Reset();
            }
            m_sessions[controller]->Reset();
            PostGameMessage(msgUI::kStatsChanged, kMessageTargetsStats, 1, &controller);
        }
        break;
    }

    case msgUI::kEnterMainMenu:
        for (const ControllerSession& session : m_sessions) {
            session->Reset();
        }
        break;
    }
}

/** gdStatsMgr::AddPlayTime @ 0x821E2168 | size: 0x178 */
void gdStatsMgr::AddPlayTime(float seconds) {
    for (int player = 0; player < kPlayerCount; ++player) {
        const int controller = GetController(player);
        if (controller == NO_CONTROLLER) {
            continue;
        }
        if (g_pGameData->IsOnlineMatch()) {
            GetValue(controller, GROUP_ONLINE_GENERAL, gdStatsOnlineGeneral::VALUE_PLAY_TIME)
                ->ApplyFloat(seconds, gdStatValue::OP_ADD);
            continue;
        }
        GetValue(controller, GROUP_OFFLINE_GENERAL, gdStatsOfflineGeneral::VALUE_PLAY_TIME)
            ->ApplyFloat(seconds, gdStatValue::OP_ADD);
        if (IsPlayerOnFire(player)) {
            GetValue(controller, GROUP_OFFLINE_GENERAL, gdStatsOfflineGeneral::VALUE_PLAY_TIME_ON_FIRE)
                ->ApplyFloat(seconds, gdStatValue::OP_ADD);
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Rally
// ─────────────────────────────────────────────────────────────────────────────

/** gdStatsMgr::OnServe @ 0x821E56F0 | size: 0x1C8 */
void gdStatsMgr::OnServe(int player) {
    m_lastHitter = player;
    for (PlayerStats& stats : m_players) {
        stats.m_pGame->GetValue(gdStatsGame::VALUE_RALLY_START)
            ->ApplyFloat(g_pGameData->m_matchTime, gdStatValue::OP_SET);
    }
    const int controller = GetOfflineController(m_lastHitter);
    if (controller != NO_CONTROLLER) {
        GetValue(controller, GROUP_OFFLINE_GENERAL, gdStatsOfflineGeneral::VALUE_HITS)->Increment();
    }
    for (PlayerStats& stats : m_players) {
        stats.m_pGame->GetValue(gdStatsGame::VALUE_RALLY_LENGTH)->Increment();
    }
}

/** gdStatsMgr::OnHit @ 0x821E58B8 | size: 0xA60 */
void gdStatsMgr::OnHit(int player) {
    m_lastHitter = player;
    const pongPlayer& hitter = GetPlayer(player);
    gdStatsGame::Hit& hit = AddEmptyHit(*m_players[player].m_pGame);

    const pongBallHitData shot = g_playerShots[player].m_hit;
    const int swing = shot.m_swingType;
    const int hitZone = shot.m_hitZone;
    const rage::cmVec4 position = g_pGameData->m_pPlayerMatrices[player]->m_aRows[3];
    const int side = GetSide(position);
    const int spin = GetSpin(shot.m_spinAxis, m_pThresholds->m_ballSpin);

    int controller = GetOfflineController(player);
    if (controller != NO_CONTROLLER) {
        gdStatsGroup* const general = m_groups[controller][GROUP_OFFLINE_GENERAL];
        general->GetValue(gdStatsOfflineGeneral::VALUE_HITS)->Increment();
        general->GetValue(gdStatsOfflineGeneral::VALUE_FASTEST_HIT)->ApplyFloat(shot.m_finalSpeed, gdStatValue::OP_MAX);
        if (spin >= 0) {
            general->GetValue(kHitsBySpin[spin])->Increment();
        }
        if (IsFocusSwing(swing)) {
            general->GetValue(gdStatsOfflineGeneral::VALUE_FOCUS_SHOTS)->Increment();
        }
        if (swing == SWING_SOFT) {
            general->GetValue(gdStatsOfflineGeneral::VALUE_SOFT_SHOTS)->Increment();
        }
        if (IsSpecialSwing(swing)) {
            general->GetValue(gdStatsOfflineGeneral::VALUE_SPECIAL_SHOTS)->Increment();
        }
    }

    gdStatsMatch* const match = m_players[player].m_pMatch;
    const bool isForehand = hitZone >= HIT_ZONE_FH && hitZone <= HIT_ZONE_FH_JIT;
    match->GetValue(isForehand ? gdStatsMatch::VALUE_FOREHANDS : gdStatsMatch::VALUE_BACKHANDS)->Increment();
    if (IsFocusSwing(swing)) {
        match->GetValue(gdStatsMatch::VALUE_FOCUS_SHOTS)->Increment();
    }
    if (IsSpecialSwing(swing)) {
        match->GetValue(gdStatsMatch::VALUE_SPECIAL_SHOTS)->Increment();
    }
    if (IsStretchedHit(hitZone)) {
        match->GetValue(gdStatsMatch::VALUE_STRETCHED_HITS)->Increment();
        controller = GetOfflineController(player);
        if (controller != NO_CONTROLLER) {
            GetValue(controller, GROUP_OFFLINE_GENERAL, gdStatsOfflineGeneral::VALUE_STRETCHED_HITS)->Increment();
        }
    }
    if (swing == SWING_SOFT) {
        match->GetValue(gdStatsMatch::VALUE_SOFT_SHOTS)->Increment();
    }

    hit.m_type = hitZone;
    hit.m_speed = shot.m_finalSpeed;
    hit.m_spin = spin;
    hit.m_aimDistance = shot.m_aimDistance;
    hit.m_swing = swing;

    const gdStatsGame& opponentGame = *m_players[1 - player].m_pGame;
    if (opponentGame.m_hitCount > 0) {
        const gdStatsGame::Hit& opponentHit = opponentGame.m_hits[0];
        hit.m_opponentSwing = opponentHit.m_swing;
        const bool isLunge = hitZone == HIT_ZONE_FH_LUNGE || hitZone == HIT_ZONE_FH_LUNGE_FAR ||
                             hitZone == HIT_ZONE_BH_LUNGE || hitZone == HIT_ZONE_BH_LUNGE_FAR;
        if (isLunge && GetDistanceFromCenterLine(position) >= m_pThresholds->m_forcedFromTableCenterDist) {
            hit.m_bForcedWide = true;
            if (IsForcedBySpin(opponentHit.m_spin, side)) {
                hit.m_bForcedBySpin = true;
            }
        }
    }

    hit.m_focus = GetFocus(hitter);
    if (hitter.m_isSoftShotReleased) {
        match->GetValue(gdStatsMatch::VALUE_BAD_SOFT_SHOTS)->Increment();
    }
    for (PlayerStats& stats : m_players) {
        stats.m_pGame->GetValue(gdStatsGame::VALUE_RALLY_LENGTH)->Increment();
    }
    PostUpdate(msgUI::kStatsHitUpdated, player);
}

/** gdStatsMgr::OnMissedBall @ 0x821E6570 | size: 0x2F8 */
void gdStatsMgr::OnMissedBall(int player) {
    const pongPlayer& misser = GetPlayer(player);
    gdStatsGame::Hit& hit = AddEmptyHit(*m_players[player].m_pGame);

    const pongBallHitData shot = g_playerShots[player].m_hit;
    const rage::cmVec4 position = g_pGameData->m_pPlayerMatrices[player]->m_aRows[3];
    const int side = GetSide(position);

    const gdStatsGame& opponentGame = *m_players[1 - player].m_pGame;
    if (opponentGame.m_hitCount >= 1) {
        const gdStatsGame::Hit& opponentHit = opponentGame.m_hits[0];
        hit.m_opponentSwing = opponentHit.m_swing;
        if (GetDistanceFromCenterLine(position) >= m_pThresholds->m_forcedFromTableCenterDist &&
            GetDistance(position, shot.m_ballPos) >= m_pThresholds->m_missedBallDist) {
            hit.m_bForcedWide = true;
            if (IsForcedBySpin(opponentHit.m_spin, side)) {
                hit.m_bForcedBySpin = true;
            }
        }
    }

    hit.m_focus = GetFocus(misser);
    if (misser.m_isSoftShotReleased) {
        m_players[player].m_pMatch->GetValue(gdStatsMatch::VALUE_BAD_SOFT_SHOTS)->Increment();
    }
    PostUpdate(msgUI::kStatsHitUpdated, player);
}

/** gdStatsMgr::OnShotLanded @ 0x821E6868 | size: 0x138 — the ball touched the other half. */
void gdStatsMgr::OnShotLanded() {
    PlayerStats& hitter = m_players[m_lastHitter];
    if (hitter.m_pGame->m_hitCount < 1) {
        return;
    }
    gdStatsGame::Hit& hit = hitter.m_pGame->m_hits[0];
    if (++hit.m_bounces != 1) {
        return;
    }
    // The original looks at the swing of the hit before, not at the one of the hitter.
    if (IsFocusSwing(hit.m_opponentSwing)) {
        hitter.m_pMatch->GetValue(gdStatsMatch::VALUE_FOCUS_SHOTS_IN)->Increment();
    } else if (hit.m_opponentSwing == SWING_SOFT) {
        hitter.m_pMatch->GetValue(gdStatsMatch::VALUE_SOFT_SHOTS_IN)->Increment();
    }
}

/** gdStatsMgr::OnReturnNet @ 0x821E3090 | size: 0x150 */
void gdStatsMgr::OnReturnNet(int player, bool isGraze) {
    const int controller = GetOfflineController(player);
    if (controller != NO_CONTROLLER) {
        GetValue(controller, GROUP_OFFLINE_GENERAL,
                 isGraze ? gdStatsOfflineGeneral::VALUE_RETURNS_NET_GRAZE : gdStatsOfflineGeneral::VALUE_RETURNS_NET)
            ->Increment();
    }
    gdStatsGame& game = *m_players[player].m_pGame;
    if (game.m_hitCount > 0) {
        game.m_hits[0].m_bNet = true;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Points, games and matches
// ─────────────────────────────────────────────────────────────────────────────

/** gdStatsMgr::OnPointWon @ 0x821E31E0 | size: 0x11C8 */
void gdStatsMgr::OnPointWon(int player) {
    const int loser = 1 - player;
    m_pointWinner = player;
    gdStatsMatch* const match = m_players[player].m_pMatch;
    gdStatsGame* const game = m_players[player].m_pGame;
    gdStatsGame* const loserGame = m_players[loser].m_pGame;

    // A miss before the point is no hit of the winner. The entry after a removed one is not looked at.
    for (int i = 0; i < game->m_hitCount; ++i) {
        if (game->m_hits[i].m_type < 0) {
            for (int k = i; k < game->m_hitCount; ++k) {
                game->m_hits[k] = game->m_hits[k + 1];
            }
            --game->m_hitCount;
        }
    }

    // Counts for the winner and the loser in the general group; NO_VALUE leaves one out.
    enum { NO_VALUE = -1 };
    const int controller = GetOfflineController(player);
    const int loserController = GetOfflineController(loser);
    const auto countGeneral = [&](int value, int loserValue) {
        if (controller != NO_CONTROLLER) {
            GetValue(controller, GROUP_OFFLINE_GENERAL, value)->Increment();
        }
        if (loserValue != NO_VALUE && loserController != NO_CONTROLLER) {
            GetValue(loserController, GROUP_OFFLINE_GENERAL, loserValue)->Increment();
        }
    };
    countGeneral(gdStatsOfflineGeneral::VALUE_POINTS_WON, gdStatsOfflineGeneral::VALUE_POINTS_LOST);

    const int lead = g_pMatchData->m_points[0] - g_pMatchData->m_points[1];
    if (lead != 0) {
        const PlayerStats& behind = m_players[lead > 0 ? 1 : 0];
        behind.m_pGame->GetValue(gdStatsGame::VALUE_POINT_DEFICIT)->ApplyInt(Abs(lead), gdStatValue::OP_MAX);
        behind.m_pMatch->GetValue(gdStatsMatch::VALUE_POINT_LEAD_LOST)->ApplyInt(Abs(lead), gdStatValue::OP_MAX);
    }

    const gdStatsGame::Hit* const hit = game->m_hitCount > 0 ? &game->m_hits[0] : nullptr;
    const gdStatsGame::Hit* const loserHit = loserGame->m_hitCount > 0 ? &loserGame->m_hits[0] : nullptr;
    if (hit != nullptr) {
        if (IsFocusSwing(hit->m_swing)) {
            match->GetValue(gdStatsMatch::VALUE_FOCUS_SHOT_POINTS)->Increment();
            countGeneral(gdStatsOfflineGeneral::VALUE_FOCUS_SHOT_POINTS, NO_VALUE);
        }
        if (hit->m_swing == SWING_SOFT) {
            match->GetValue(gdStatsMatch::VALUE_SOFT_SHOT_POINTS)->Increment();
            countGeneral(gdStatsOfflineGeneral::VALUE_SOFT_SHOT_POINTS,
                         gdStatsOfflineGeneral::VALUE_SOFT_SHOT_POINTS_LOST);
        }
        if (hit->m_type >= HIT_ZONE_FH && hit->m_type <= HIT_ZONE_FH_JIT) {
            match->GetValue(gdStatsMatch::VALUE_FOREHAND_POINTS)->Increment();
        } else if (hit->m_type >= HIT_ZONE_BH && hit->m_type <= HIT_ZONE_BH_JIT) {
            match->GetValue(gdStatsMatch::VALUE_BACKHAND_POINTS)->Increment();
        }
        if (IsSlam(hit->m_type)) {
            match->GetValue(gdStatsMatch::VALUE_SLAM_POINTS)->Increment();
            countGeneral(gdStatsOfflineGeneral::VALUE_SLAM_POINTS, gdStatsOfflineGeneral::VALUE_SLAM_POINTS_LOST);
        }
        if (IsStretchedHit(hit->m_type)) {
            match->GetValue(gdStatsMatch::VALUE_STRETCHED_HIT_POINTS)->Increment();
            countGeneral(gdStatsOfflineGeneral::VALUE_STRETCHED_HIT_POINTS, NO_VALUE);
        }
        if (IsPlayerOnFire(player)) {
            countGeneral(gdStatsOfflineGeneral::VALUE_POINTS_ON_FIRE, NO_VALUE);
        }
        if (hit->m_spin >= 0 && hit->m_spin <= 3) {
            match->GetValue(gdStatsMatch::VALUE_POINTS_BY_SPIN + hit->m_spin)->Increment();
            countGeneral(kPointsBySpin[hit->m_spin], NO_VALUE);
        }
        if (hit->m_bounces > 1 && loserHit != nullptr && loserHit->m_type != HIT_ZONE_FH_OTT &&
            loserHit->m_type != HIT_ZONE_BH_OTT) {
            loserGame->GetValue(gdStatsGame::VALUE_TOO_FAR)->Increment();
        }
    } else if (player == m_server) {
        match->GetValue(gdStatsMatch::VALUE_SERVE_WINNERS)->Increment();
    }
    if (loserHit != nullptr && (loserHit->m_type == HIT_ZONE_NONE || m_lastHitter != player) &&
        loserHit->m_bForcedWide) {
        loserGame->GetValue(gdStatsGame::VALUE_FORCED_WIDE)->Increment();
    }

    for (int i = 0; i < kPlayerCount; ++i) {
        // The original counts this for the winner, whichever player it was.
        if (GetPlayer(i).m_isSoftShotPressed) {
            match->GetValue(gdStatsMatch::VALUE_BAD_SOFT_SHOTS)->Increment();
        }

        const int rallyLength = m_players[i].m_pGame->GetValue(gdStatsGame::VALUE_RALLY_LENGTH)->m_int;
        if (i == player) {
            m_players[i].m_pMatch->GetValue(gdStatsMatch::VALUE_LONGEST_RALLY)
                ->ApplyInt(rallyLength, gdStatValue::OP_MAX);
        }
        const int ownController = GetOfflineController(i);
        if (ownController != NO_CONTROLLER) {
            const float start = m_players[i].m_pGame->GetValue(gdStatsGame::VALUE_RALLY_START)->m_float;
            const float rallyTime = g_pGameData->m_matchTime - start;
            gdStatsGroup* const group = m_groups[ownController][GetMatchGroup(1 - i)];
            group->GetValue(gdStatsOfflineHumanCPU::VALUE_LONGEST_RALLY)->ApplyInt(rallyLength, gdStatValue::OP_MAX);
            group->GetValue(gdStatsOfflineHumanCPU::VALUE_LONGEST_RALLY_TIME)
                ->ApplyFloat(rallyTime, gdStatValue::OP_MAX);
        }
    }
    PostUpdate(msgUI::kStatsPointUpdated, player);
}

/** Written out twice in OnGameWon, once for each player. */
void gdStatsMgr::CountSkunk(int winner) {
    const int loser = 1 - winner;
    m_players[winner].m_pMatch->GetValue(gdStatsMatch::VALUE_SKUNKS)->Increment();

    const int controller = GetController(winner);
    if (controller != NO_CONTROLLER) {
        if (!g_pGameData->IsOnlineMatch()) {
            GetValue(controller, GetMatchGroup(loser), gdStatsOfflineHumanCPU::VALUE_SKUNKS)->Increment();
        } else if (IsRankedMatch()) {
            GetValue(controller, GROUP_ONLINE_GENERAL, gdStatsOnlineGeneral::VALUE_SKUNKS)->Increment();
        }
    }
    const int loserController = GetOfflineController(loser);
    if (loserController != NO_CONTROLLER) {
        GetValue(loserController, GetMatchGroup(winner), gdStatsOfflineHumanCPU::VALUE_SKUNKED)->Increment();
    }
}

/** gdStatsMgr::OnGameWon @ 0x821E43A8 | size: 0xAC0 */
void gdStatsMgr::OnGameWon(int player) {
    const int loser = 1 - player;
    if (g_pMatchData->m_points[0] == 0) {
        CountSkunk(1);
    } else if (g_pMatchData->m_points[1] == 0) {
        CountSkunk(0);
    }

    const int deficit = m_players[player].m_pGame->GetValue(gdStatsGame::VALUE_POINT_DEFICIT)->m_int;
    m_players[player].m_pMatch->GetValue(gdStatsMatch::VALUE_POINT_DEFICIT_WON)->ApplyInt(deficit, gdStatValue::OP_MAX);

    const int controller = GetOfflineController(player);
    const int loserController = GetOfflineController(loser);
    if (deficit >= m_pThresholds->m_comebackWin) {
        if (controller != NO_CONTROLLER) {
            GetValue(controller, GetMatchGroup(loser), gdStatsOfflineHumanCPU::VALUE_COMEBACKS)->Increment();
        }
        if (loserController != NO_CONTROLLER) {
            GetValue(loserController, GetMatchGroup(player), gdStatsOfflineHumanCPU::VALUE_COMEBACKS_LOST)->Increment();
        }
    }

    if (controller != NO_CONTROLLER) {
        const int margin = Abs(g_pMatchData->m_points[0] - g_pMatchData->m_points[1]);
        gdStatsGroup* const group = m_groups[controller][GetMatchGroup(loser)];
        gdStatValue* const margins = group->GetValue(gdStatsOfflineHumanCPU::VALUE_WINNING_MARGINS);
        gdStatValue* const games = group->GetValue(gdStatsOfflineHumanCPU::VALUE_GAMES_WON);
        margins->ApplyInt(margin, gdStatValue::OP_ADD);
        games->Increment();
        float average = static_cast<float>(margins->m_int);
        if (games->m_int != 0) {
            average /= static_cast<float>(games->m_int);
        }
        group->GetValue(gdStatsOfflineHumanCPU::VALUE_AVERAGE_MARGIN)->ApplyFloat(average, gdStatValue::OP_SET);

        m_sessions[controller]->GetValue(gdStatsOfflineSession::VALUE_GAMES_WON)->Increment();
    }
    if (loserController != NO_CONTROLLER) {
        m_sessions[loserController]->GetValue(gdStatsOfflineSession::VALUE_GAMES_LOST)->Increment();
    }

    const int lead = g_pMatchData->m_games[0] - g_pMatchData->m_games[1];
    if (lead != 0) {
        m_players[lead > 0 ? 1 : 0].m_pMatch->GetValue(gdStatsMatch::VALUE_GAME_DEFICIT)
            ->ApplyInt(Abs(lead), gdStatValue::OP_MAX);
    }
    PostGameMessage(msgUI::kStatsGameUpdated, kMessageTargetsUi, 0, nullptr);
}

/** gdStatsMgr::OnMatchWon @ 0x821E4E68 | size: 0x5C0 */
void gdStatsMgr::OnMatchWon(int player) {
    for (int i = 0; i < kPlayerCount; ++i) {
        const int controller = GetController(i);
        if (controller == NO_CONTROLLER) {
            continue;
        }
        const bool hasWon = i == player;

        if (!g_pGameData->IsOnlineMatch()) {
            GetValue(controller, GetMatchGroup(1 - i),
                     hasWon ? gdStatsOfflineHumanCPU::VALUE_MATCHES_WON : gdStatsOfflineHumanCPU::VALUE_MATCHES_LOST)
                ->Increment();
            m_sessions[controller]
                ->GetValue(hasWon ? gdStatsOfflineSession::VALUE_MATCHES_WON : gdStatsOfflineSession::VALUE_MATCHES_LOST)
                ->Increment();
            const int character = GetPlayedCharacter(i);
            GetCharacters(controller)
                ->m_pCharacters[character][hasWon ? gdStatsOfflineCharacter::VALUE_MATCHES_WON
                                                  : gdStatsOfflineCharacter::VALUE_MATCHES_LOST]
                .Increment();
            UpdateFavorite(hasWon ? gdStatsOfflineGeneral::VALUE_MOST_MATCHES_WON
                                  : gdStatsOfflineGeneral::VALUE_MOST_MATCHES_LOST,
                           controller);
            continue;
        }

        bool countsForStreak = false;
        if (IsRankedMatch()) {
            const int kGameModeWithStreak = 1;
            pongMatchProperties properties;
            countsForStreak = g_pLiveManager->GetMatchProperties(&properties) &&
                              properties.m_gameMode.m_value == kGameModeWithStreak;
        }
        if (g_pMatchData->m_isForfeited && g_pMatchData->m_isConnectionLost) {
            continue;
        }
        gdStatsGroup* const online = m_groups[controller][GROUP_ONLINE_GENERAL];
        if (hasWon) {
            online->GetValue(gdStatsOnlineGeneral::VALUE_MATCHES_WON)->Increment();
            if (countsForStreak) {
                gdStatValue* const streak = online->GetValue(gdStatsOnlineGeneral::VALUE_WIN_STREAK);
                streak->Increment();
                online->GetValue(gdStatsOnlineGeneral::VALUE_BEST_WIN_STREAK)
                    ->ApplyInt(streak->m_int, gdStatValue::OP_MAX);
            }
        } else {
            online->GetValue(gdStatsOnlineGeneral::VALUE_MATCHES_LOST)->Increment();
            if (countsForStreak) {
                online->GetValue(gdStatsOnlineGeneral::VALUE_WIN_STREAK)->ApplyInt(0, gdStatValue::OP_SET);
            }
        }
    }
    PostGameMessage(msgUI::kStatsMatchUpdated, kMessageTargetsUi, 0, nullptr);
}

/** gdStatsMgr::OnTourneyWon @ 0x821E5428 | size: 0x2C8 */
void gdStatsMgr::OnTourneyWon(int) {
    const int controller = GetController(0);
    if (controller != NO_CONTROLLER) {
        if (!g_pGameData->IsOnlineMatch()) {
            if (g_pMatchData->m_games[0] > g_pMatchData->m_games[1] && !m_bCircuitCounted) {
                const float time = g_pGameData->m_tournamentTime;
                rage_DebugLog("Circuit completed in %f seconds", time);

                const int circuit = g_pOptionsData->m_values.m_difficulty;
                gdStatValue* const circuitValues =
                    &static_cast<gdStatsOfflineCircuit*>(m_groups[controller][GROUP_OFFLINE_CIRCUIT])
                         ->m_values[circuit * gdStatsOfflineCircuit::VALUES_PER_CIRCUIT];
                circuitValues[gdStatsOfflineCircuit::VALUE_WINS].Increment();
                gdStatValue& bestTime = circuitValues[gdStatsOfflineCircuit::VALUE_BEST_TIME];
                bestTime.ApplyFloat(time, bestTime.m_float == 0.0f ? gdStatValue::OP_SET : gdStatValue::OP_MIN);

                const gdStatsOfflineCharacter* const characters = GetCharacters(controller);
                characters->m_pCharacters[GetPlayedCharacter(0)][gdStatsOfflineCharacter::VALUE_BEST_CIRCUIT]
                    .ApplyInt(circuit, gdStatValue::OP_MAX);
                characters->m_pCharacters[GetPlayedCharacter(0)][gdStatsOfflineCharacter::VALUE_CIRCUITS_WON + circuit]
                    .Increment();
                m_bCircuitCounted = true;
            }
        } else if (IsRankedMatch()) {
            GetValue(controller, GROUP_ONLINE_GENERAL, gdStatsOnlineGeneral::VALUE_TOURNAMENTS_WON)->Increment();
        }
    }
    PostGameMessage(msgUI::kStatsCircuitUpdated, kMessageTargetsUi, 0, nullptr);
}

/** gdStatsMgr::UpdateFavorite @ 0x821E7458 | size: 0xF0 */
void gdStatsMgr::UpdateFavorite(int value, int controller) {
    int characterValue;
    switch (value) {
    case gdStatsOfflineGeneral::VALUE_MOST_CHOSEN:
        characterValue = gdStatsOfflineCharacter::VALUE_CHOSEN;
        break;
    case gdStatsOfflineGeneral::VALUE_MOST_MATCHES_WON:
        characterValue = gdStatsOfflineCharacter::VALUE_MATCHES_WON;
        break;
    case gdStatsOfflineGeneral::VALUE_MOST_MATCHES_LOST:
        characterValue = gdStatsOfflineCharacter::VALUE_MATCHES_LOST;
        break;
    default:
        rage_DebugLog("Unhandled Character Stat!");
        return;
    }

    const gdStatsOfflineCharacter* const characters = GetCharacters(controller);
    int favorite = -1;
    int most = 0;
    for (int i = 0; i < characters->m_characterCount; ++i) {
        const int count = characters->m_pCharacters[i][characterValue].m_int;
        if (count > most) {
            most = count;
            favorite = i;
        }
    }
    GetValue(controller, GROUP_OFFLINE_GENERAL, value)->ApplyInt(favorite, gdStatValue::OP_SET);
}
