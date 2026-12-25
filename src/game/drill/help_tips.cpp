/**
 * help_tips.cpp — decides when the tips of a match are shown
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "help_tips.hpp"

#include <cstdio>

#include "game/data/gd_game_data.hpp"
#include "game/data/gd_options_data.hpp"
#include "game/data/gd_stats_mgr.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/dialog/dialog_manager.hpp"
#include "game/match/match_score.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/pong_controls.hpp"
#include "rage/at_singleton.hpp"
#include "rage/sys_param.hpp"
#include "rage/fiAssetManager.hpp"
#include "ui/localized_text.hpp"
#include "game/match/event_targets.hpp"

sysParam PARAM_nohelptips("nohelptips");                        // @ 0x825CA1A0
sysParam PARAM_multiplayerhelptips("multiplayerhelptips");      // @ 0x825CA1B4

helpTipsManager* g_pHelpTipsManager = nullptr;       // @ 0x8271A338

extern void* g_pMatchData;                          // @ 0x825EAB2C  the MatchScore

extern "C" void rage_DebugLog(const char* format, ...); // @ 0x8240E6D0, empty in the shipped game
extern void PostGameMessage(int messageId, int targets, int count, void* arguments);    // @ 0x8225E6E0
/** Number of the player that a message is about, -1 for neither. @ 0x8225E408 */
extern "C" int Message_GetPlayerID(void* message, uint32_t reportError);
/** Moves a value into a range in steps of the range's length. @ 0x820DC4E8 */
extern int WrapInclusive(int value, int low, int high);

namespace {

const char* const kTipsFile = "helptips.xml";
const uint32_t kMessageSelector = 0x12;
const int kPlayerCount = 2;
const int kBackspin = 1;            // gdStatsGame::Hit::m_spin

// Values of the statistics that the tips read.

bool IsTip(const xmlNode& node) {
    static const uint32_t kTypes[] = {
        TYPE_HIT_TIP, TYPE_SERVE_TIP, TYPE_FOCUS_METER_TIP, TYPE_FORCED_FROM_TABLE_CENTER_TIP,
        TYPE_NO_SOFT_SHOTS_TIP, TYPE_TOO_FAR_FROM_TABLE_TIP, TYPE_BAD_SOFT_SHOT_TIP,
        TYPE_BACKSPIN_TIP, TYPE_FIRST_SERVE_TIP, TYPE_REVIEW_ONLY_TIP,
    };
    for (const uint32_t type : kTypes) {
        if (node.IsType(type)) {
            return true;
        }
    }
    return false;
}

/** Every tip has the same two base classes, so the original uses one offset for all of them. */
tipData* GetTip(xmlNode* node) {
    return static_cast<reviewOnlyTipData*>(node);
}

const gdStatsMatch& GetMatchStats(int player) {
    return *g_pStatsMgr->m_players[player].m_pMatch;
}

const gdStatsGame& GetGameStats(int player) {
    return *g_pStatsMgr->m_players[player].m_pGame;
}

bool IsHuman(int player) {
    return g_pGameData->m_controlModes[player] == gdGameData::CONTROL_HUMAN;
}

/**
 * Whether enough of the newest events match. A tip with only InARow is never due: its AtLeast is
 * -1, so the original stops before the first event.
 */
template <typename Matches>
bool AreCountsReached(const tipCounts& counts, int eventCount, Matches matches) {
    if (eventCount < counts.m_atLeast && eventCount < counts.m_inARow) {
        return false;
    }
    int total = 0;
    int inARow = 0;
    for (int i = 0; i < eventCount; ++i) {
        if (total >= counts.m_atLeast || (i >= counts.m_outOf && counts.m_outOf >= 0) ||
            (inARow >= counts.m_inARow && counts.m_inARow >= 0)) {
            break;
        }
        if (matches(i)) {
            ++total;
            ++inARow;
        } else {
            inARow = 0;
        }
    }
    return (total >= counts.m_atLeast && counts.m_atLeast >= 0) ||
           (inARow >= counts.m_inARow && counts.m_inARow >= 0);
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Setup
// ─────────────────────────────────────────────────────────────────────────────

/** helpTipsManager::~helpTipsManager @ 0x82116420, deleting destructor @ 0x822C0240 */
helpTipsManager::~helpTipsManager() {}

/** helpTipsManager::Create @ 0x822BFCC8 | size: 0xC8 */
void helpTipsManager::Create() {
    g_pHelpTipsManager = new atSingleton<helpTipsManager>;
}

/** helpTipsManager::Init @ 0x82116490 | size: 0x5E8 */
void helpTipsManager::Init() {
    const hitTipData hitTip;
    m_tree.AddNodeType(hitTip);  // creator @ 0x82115BE8
    const serveTipData serveTip;
    m_tree.AddNodeType(serveTip);  // creator @ 0x82115CC8
    const focusMeterTipData focusMeterTip;
    m_tree.AddNodeType(focusMeterTip);  // creator @ 0x82115DA0
    const forcedFromTableCenterTipData forcedFromTableCenterTip;
    m_tree.AddNodeType(forcedFromTableCenterTip);  // creator @ 0x82115E78
    const noSoftShotsTipData noSoftShotsTip;
    m_tree.AddNodeType(noSoftShotsTip);  // creator @ 0x82115F48
    const tooFarFromTableTipData tooFarFromTableTip;
    m_tree.AddNodeType(tooFarFromTableTip);  // creator @ 0x82116020
    const badSoftShotTipData badSoftShotTip;
    m_tree.AddNodeType(badSoftShotTip);  // creator @ 0x821160F8
    const backspinTipData backspinTip;
    m_tree.AddNodeType(backspinTip);  // creator @ 0x821161D0
    const firstServeTipData firstServeTip;
    m_tree.AddNodeType(firstServeTip);  // creator @ 0x82116298
    const reviewOnlyTipData reviewOnlyTip;
    m_tree.AddNodeType(reviewOnlyTip);  // creator @ 0x82116368
    RegisterMessageSink(this, kMessageSelector);
}

/** helpTipsManager::Load @ 0x82116A78 | size: 0x438 */
void helpTipsManager::Load() {
    rage_DebugLog("Loading help tip data...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/helptips");
    m_tree.Load(kTipsFile, 0, 1);
    --g_assetManager.m_folderDepth;

    int count = 0;
    for (xmlNode* node = m_tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (IsTip(*node)) {
            ++count;
        } else {
            rage_DebugLog("unknown node type found in %s: %s", kTipsFile, node->GetName());
        }
    }
    m_tips.Allocate(count);
    for (xmlNode* node = m_tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (IsTip(*node)) {
            m_tips.Append(GetTip(node));
        }
    }
    rage_DebugLog("Help tip data load done...");
}

// ─────────────────────────────────────────────────────────────────────────────
// Dialogs
// ─────────────────────────────────────────────────────────────────────────────

/** helpTipsManager::CanShow @ 0x82117FA8 | size: 0x120 */
bool helpTipsManager::CanShow() {
    if (PARAM_nohelptips.IsSet() || !g_pOptionsData->m_values.m_bHelpTips || g_pGameData->IsTraining() ||
        g_pGameData->m_bXboxLive || g_pGameData->m_systemLinkRole != 0) {
        return false;
    }
    const int humanCount = IsHuman(0) + IsHuman(1);
    return humanCount < 2 || PARAM_multiplayerhelptips.IsSet();
}

/** helpTipsManager::IsAnyWaiting @ 0x821180C8 | size: 0x60 */
bool helpTipsManager::IsAnyWaiting() {
    int count = 0;
    for (int i = 0; i < g_pDialogManager->m_list.m_count; ++i) {
        if (g_pDialogManager->m_list.m_pages[i].m_type == DIALOG_TYPE_POINT_TIP) {
            ++count;
        }
    }
    return count > 0;
}

/** helpTipsManager::Show @ 0x82117068 | size: 0x1A0 */
bool helpTipsManager::Show(int player, int dialogId) {
    if (!IsHuman(player) || IsAnyWaiting() || g_cheatStates[CHEAT_AI_BATTLE].m_bEntered) {
        return false;
    }
    void (helpTipsManager::*const onClosed)() = &helpTipsManager::OnClosed;
    dialogRequest request;
    request.m_type = DIALOG_TYPE_POINT_TIP;
    request.m_dialogId = dialogId;
    request.m_promptText = 4;
    request.m_buttonCount = 2;
    request.m_callback.m_object = this;
    request.m_callback.m_function = reinterpret_cast<void* const&>(onClosed);
    request.m_callback.m_kind = netCallback::kPlain;
    request.m_controller = g_pInputDataMgr->m_playerControllers[player];
    request.m_pausesGame = true;
    g_pDialogManager->Add(request, false, nullptr);
    return true;
}

/** helpTipsManager::OnClosed @ 0x82117420 | size: 0x70 */
void helpTipsManager::OnClosed() {
    PostGameMessage(msgUI::kHelpTipDismissed, kEventToEveryone, 0, nullptr);
    if (g_pDialogManager->m_answer == RESULT_NO) {
        // The gamer wants no more of them.
        Retract(g_pDialogManager->m_controller);
        g_pOptionsData->m_values.m_bHelpTips = false;
    }
}

/** helpTipsManager::EnterDialogState @ 0x82117208 | size: 0x88 */
void helpTipsManager::EnterDialogState() {
    g_pDialogManager->EnableType(DIALOG_TYPE_POINT_TIP);
    g_pDialogManager->EnterDialogState();
}

/** helpTipsManager::Retract @ 0x82117290 | size: 0x190 */
void helpTipsManager::Retract(int controller) {
    dialogPage page;
    while (g_pDialogManager->Find(page, DIALOG_TYPE_POINT_TIP, controller)) {
        if ((controller != -1 && page.m_controller != controller) || page.m_type != DIALOG_TYPE_POINT_TIP) {
            continue;
        }
        for (int i = 0; i < m_tips.m_count; ++i) {
            if (m_tips[i]->GetDialogId() == page.m_dialogId && m_tips[i]->m_timesShown > 0) {
                --m_tips[i]->m_timesShown;
            }
        }
        char stringId[16];
        char text[0x400];
        char title[0x20];
        snprintf(stringId, sizeof(stringId), "dialog_%d", page.m_dialogId);
        CopyLocalizedText(stringId, text, sizeof(text));
        snprintf(stringId, sizeof(stringId), "dialog_title_%d", DIALOG_TYPE_POINT_TIP);
        CopyLocalizedText(stringId, title, sizeof(title));
        rage_DebugLog("%s[%d] %s, %s", "Player won the point, retracting help tip", page.m_dialogId, title, text);
        g_pDialogManager->Remove(DIALOG_TYPE_POINT_TIP, page.m_dialogId);
    }
}

/** helpTipsManager::FindReviewable @ 0x82118128 | size: 0xA0 */
int helpTipsManager::FindReviewable(int index, int step, bool wrap) const {
    index += step;
    if (wrap) {
        index = WrapInclusive(index, 0, m_tips.m_count - 1);
    }
    for (; index >= 0 && index < m_tips.m_count; index += step) {
        if (m_tips[index]->m_bReviewable) {
            return index;
        }
    }
    return -1;
}

// ─────────────────────────────────────────────────────────────────────────────
// Conditions
// ─────────────────────────────────────────────────────────────────────────────

/** helpTipsManager::Process @ 0x82116EB0 | size: 0x1B8 */
void helpTipsManager::Process(const pongMessage* message) {
    switch (message->m_id) {
        case msgUI::kStatsHitUpdated: {
            const int player = Message_GetPlayerID(const_cast<pongMessage*>(message), 1);
            if (!CanShow()) {
                return;
            }
            const int count = m_tips.m_count;
            for (int i = 0; i < count; ++i) {
                tipData* const tip = m_tips[i];
                switch (tip->m_tipKind) {
                    case TIP_HIT:
                        CheckHitTip(player, static_cast<hitTipData&>(*tip));
                        break;
                    case TIP_NO_SOFT_SHOTS:
                        CheckNoSoftShotsTip(player, static_cast<noSoftShotsTipData&>(*tip));
                        break;
                    case TIP_BAD_SOFT_SHOT:
                        CheckBadSoftShotTip(player, static_cast<badSoftShotTipData&>(*tip));
                        break;
                }
            }
            break;
        }
        case msgUI::kStatsPointUpdated:
            OnPointEnded(Message_GetPlayerID(const_cast<pongMessage*>(message), 1));
            break;
        case msgGame::kServeLet:
        case msgGame::kServeFault: {
            const int player = g_pStatsMgr->m_server;
            if (!CanShow()) {
                return;
            }
            const int count = m_tips.m_count;
            for (int i = 0; i < count; ++i) {
                if (m_tips[i]->m_tipKind == TIP_FIRST_SERVE) {
                    CheckFirstServeTip(player, static_cast<firstServeTipData&>(*m_tips[i]));
                }
            }
            break;
        }
    }
}

/** helpTipsManager::OnPointEnded @ 0x82117490 | size: 0x328. `player` has won the point. */
void helpTipsManager::OnPointEnded(int player) {
    if (!CanShow()) {
        return;
    }
    const int opponent = 1 - player;
    const int count = m_tips.m_count;
    for (int i = 0; i < count; ++i) {
        tipData* const tip = m_tips[i];
        switch (tip->m_tipKind) {
            case TIP_SERVE:
                CheckServeTip(opponent, static_cast<serveTipData&>(*tip));
                break;
            case TIP_FOCUS_METER:
                CheckFocusMeterTip(player, static_cast<focusMeterTipData&>(*tip));
                CheckFocusMeterTip(opponent, static_cast<focusMeterTipData&>(*tip));
                break;
            case TIP_BACKSPIN: {
                if (!tip->CanShowAgain()) {
                    break;
                }
                const gdStatsGame& stats = GetGameStats(player);
                const gdStatsGame& opponentStats = GetGameStats(opponent);
                if (stats.m_hitCount > 0 && opponentStats.m_hitCount > 0 && stats.m_hits[0].m_spin == kBackspin &&
                    opponentStats.m_hits[0].m_bNet && Show(opponent, 3)) {
                    ++tip->m_timesShown;
                }
                break;
            }
            case TIP_FORCED_FROM_TABLE_CENTER: {
                auto& forcedTip = static_cast<forcedFromTableCenterTipData&>(*tip);
                if (tip->CanShowAgain() &&
                    GetGameStats(opponent).GetValue(gdStatsGame::VALUE_FORCED_WIDE)->m_int >=
                        forcedTip.m_atLeastPointLost &&
                    Show(opponent, tip->GetDialogId())) {
                    ++tip->m_timesShown;
                }
                break;
            }
            case TIP_TOO_FAR_FROM_TABLE: {
                auto& farTip = static_cast<tooFarFromTableTipData&>(*tip);
                if (tip->CanShowAgain() &&
                    GetGameStats(opponent).GetValue(gdStatsGame::VALUE_TOO_FAR)->m_int >= farTip.m_timesPerGame &&
                    Show(opponent, tip->GetDialogId())) {
                    ++tip->m_timesShown;
                }
                break;
            }
            case TIP_BAD_SOFT_SHOT:
                CheckBadSoftShotTip(player, static_cast<badSoftShotTipData&>(*tip));
                CheckBadSoftShotTip(opponent, static_cast<badSoftShotTipData&>(*tip));
                break;
        }
    }
    if (IsHuman(player)) {
        Retract(g_pInputDataMgr->m_playerControllers[player]);
    }
}

/** helpTipsManager::CheckFirstServeTip @ 0x821177B8 | size: 0x158 */
void helpTipsManager::CheckFirstServeTip(int player, firstServeTipData& tip) {
    if (!tip.CanShowAgain() || !IsHuman(player)) {
        return;
    }
    const uint32_t controller = g_pInputDataMgr->m_playerControllers[player];
    if (controller > 3) {
        return;
    }
    gdStatsGroup* const stats = g_pStatsMgr->GetGroup(controller, gdStatsMgr::GROUP_OFFLINE_GENERAL);
    gdStatValue* const timesEver = stats->GetValue(gdStatsOfflineGeneral::VALUE_FIRST_SERVE_TIPS);
    if (timesEver->m_int > 0 || !Show(player, tip.GetDialogId()) || !IsAnyWaiting()) {
        return;
    }
    ++tip.m_timesShown;
    EnterDialogState();
    timesEver->Increment();
}

/** helpTipsManager::MatchesHitTip @ 0x82117A68 | size: 0x148 */
bool helpTipsManager::MatchesHitTip(const hitTipData& tip, const gdStatsGame::Hit& hit) const {
    switch (tip.m_type) {
        case hitTipData::LATE_SWING:
            return hit.m_type == -1 || hit.m_type == 8 || hit.m_type == 16;
        case hitTipData::NO_SPIN:
            return hit.m_type != -1 && hit.m_spin == -1;
        case hitTipData::BAD_POSITION:
            return hit.m_type == 2 || hit.m_type == 3 || hit.m_type == 10 || hit.m_type == 11;
        case hitTipData::SIDESPIN_BAD_POSITION:
            return hit.m_bForcedBySpin;
        case hitTipData::CHARGES_BUT_MISSES:
            return hit.m_type == -1 && hit.m_focus >= tip.m_param1;
        case hitTipData::NOT_MOVING_TABLE_TARGET:
            return hit.m_type != -1 && hit.m_aimDistance <= tip.m_param1;
        default:
            return false;
    }
}

/** helpTipsManager::CheckHitTip @ 0x82117910 | size: 0x158 */
void helpTipsManager::CheckHitTip(int player, hitTipData& tip) {
    if (!tip.CanShowAgain()) {
        return;
    }
    const gdStatsGame& stats = GetGameStats(player);
    const bool isDue = AreCountsReached(tip.m_counts, stats.m_hitCount,
                                        [&](int i) { return MatchesHitTip(tip, stats.m_hits[i]); });
    if (isDue && Show(player, tip.GetDialogId())) {
        ++tip.m_timesShown;
    }
}

/** helpTipsManager::CheckServeTip @ 0x82117BB0 | size: 0x178 */
void helpTipsManager::CheckServeTip(int player, serveTipData& tip) {
    if (!tip.CanShowAgain()) {
        return;
    }
    const gdStatsGame& stats = GetGameStats(player);
    const bool isDue = AreCountsReached(tip.m_counts, stats.m_serveCount, [&](int i) {
        return tip.m_type == serveTipData::DID_NOT_CLEAR_NET && stats.m_serveResults[i] == 1;
    });
    if (isDue && Show(player, tip.GetDialogId())) {
        ++tip.m_timesShown;
    }
}

/** helpTipsManager::CheckFocusMeterTip @ 0x82117D28 | size: 0xE8 */
void helpTipsManager::CheckFocusMeterTip(int player, focusMeterTipData& tip) {
    if (tip.CanShowAgain() &&
        GetMatchStats(player).GetValue(gdStatsMatch::VALUE_FOCUS_METER_FILLS)->m_int >= tip.m_focusMeterFills &&
        GetMatchStats(player).GetValue(gdStatsMatch::VALUE_FOCUS_SHOTS)->m_int <= tip.m_focusShotsUsed &&
        Show(player, tip.GetDialogId())) {
        ++tip.m_timesShown;
    }
}

/** helpTipsManager::CheckNoSoftShotsTip @ 0x82117E10 | size: 0xE0 */
void helpTipsManager::CheckNoSoftShotsTip(int player, noSoftShotsTipData& tip) {
    if (!tip.CanShowAgain()) {
        return;
    }
    const MatchScore* const score = static_cast<const MatchScore*>(g_pMatchData);
    const int game = score->m_games[0] + score->m_games[1] + 1;
    if (game >= tip.m_atLeastGame &&
        GetMatchStats(player).GetValue(gdStatsMatch::VALUE_SOFT_SHOTS)->m_int <= tip.m_softShotsUsed &&
        Show(player, tip.GetDialogId())) {
        ++tip.m_timesShown;
    }
}

/** helpTipsManager::CheckBadSoftShotTip @ 0x82117EF0 | size: 0xB8 */
void helpTipsManager::CheckBadSoftShotTip(int player, badSoftShotTipData& tip) {
    if (tip.CanShowAgain() &&
        GetMatchStats(player).GetValue(gdStatsMatch::VALUE_BAD_SOFT_SHOTS)->m_int >= tip.m_timesPerMatch &&
        Show(player, tip.GetDialogId())) {
        ++tip.m_timesShown;
    }
}
