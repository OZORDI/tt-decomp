/**
 * hud_training_popup.cpp — the menu of the training mode
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "hud_training_popup.hpp"

#include <cstring>

#include "game/drill/drill_internal.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/match/pong_states_internal.hpp"
#include "game/pong_controls.hpp"
#include "game/screen_capture.hpp"
#include "game/screen_transition.hpp"
#include "hud_internal.hpp"

extern ControllerRecords* g_pInputDataMgr;      // @ 0x8271A31C
extern void* lbl_8260639C;              // @ 0x8260639C  the logic of the match, here a gmLogicSwingPractice

namespace {

const int kTextSize = hudTrainingPopUp::TEXT_SIZE;
const int kLongTextSize = hudTrainingPopUp::LONG_TEXT_SIZE;
const char* const kNoText = "<need string table entry>";

const int kUnlockGroupDrills = 5;
const int kFirstDrillDialog = 0x95;     // number of the dialog that tells about the drill
enum LineStatus { STATUS_LOCKED = -2, STATUS_OPEN = -1 };

struct TextEntry {
    const char* m_id;                   // in the string table
    const char* m_variable;             // in the movie
    int m_size;                         // of the buffer
};
const TextEntry kTexts[] = {
    {"stxt_t_accept", "t_accept", kTextSize},
    {"stxt_t_back", "t_back", kTextSize},
    {"stxt_t_training", "t_training", kTextSize},
    {"stxt_t_movement", "t_movement", kTextSize},
    {"stxt_t_overview", "t_overview", kTextSize},
    {"stxt_t_serve_meter", "t_serve_meter", kTextSize},
    {"stxt_t_serving", "t_serving", kTextSize},
    {"stxt_t_returns", "t_returns", kTextSize},
    {"stxt_t_placement", "t_placement", kTextSize},
    {"stxt_t_soft_shots", "t_soft_shots", kTextSize},
    {"stxt_t_charging", "t_charging", kTextSize},
    {"stxt_t_spin", "t_spin", kTextSize},
    {"stxt_t_focus_meter", "t_focus_meter", kTextSize},
    {"stxt_t_focus_shots", "t_focus_shots", kTextSize},
    {"stxt_t_counterspin", "t_counterspin", kTextSize},
    {"stxt_t_exit", "t_exit", kTextSize},
    {"stxt_t_fail", "t_fail", kTextSize},
    {"stxt_t_complete", "t_complete", kTextSize},
    {"stxt_t_smashes", "t_smashes", kTextSize},
    {"stxt_t_yes", "t_yes", kTextSize},
    {"stxt_t_no", "t_no", kTextSize},
    {"stxt_t_move_character", "t_move_character", kTextSize},
    {"stxt_t_back_spin", "t_back_spin", kTextSize},
    {"stxt_t_left_spin", "t_left_spin", kTextSize},
    {"stxt_t_right_spin", "t_right_spin", kTextSize},
    {"stxt_t_top_spin", "t_top_spin", kTextSize},
    {"stxt_t_soft_shot", "t_soft_shot", kTextSize},
    {"stxt_t_soft_shot_2", "t_soft_shot_2", kTextSize},
    {"stxt_t_focus_shot", "t_focus_shot", kTextSize},
    {"stxt_t_movement_text", "t_movement_text", kLongTextSize},
    {"stxt_t_overview_text", "t_overview_text", kLongTextSize},
    {"stxt_t_serve_meter_1", "t_serve_meter_1", kLongTextSize},
    {"stxt_t_serve_meter_2", "t_serve_meter_2", kLongTextSize},
    {"stxt_t_serve_meter_3", "t_serve_meter_3", kLongTextSize},
    {"stxt_t_serve_meter_4", "t_serve_meter_4", kLongTextSize},
    {"stxt_t_serve_meter_5", "t_serve_meter_5", kLongTextSize},
    {"stxt_power", "t_power", kTextSize},
    {"stxt_t_serving_1", "t_serving_1", kLongTextSize},
    {"stxt_t_serving_2", "t_serving_2", kLongTextSize},
    {"stxt_t_serving_3", "t_serving_3", kLongTextSize},
    {"stxt_t_returns_1", "t_returns_1", kLongTextSize},
    {"stxt_t_returns_2", "t_returns_2", kLongTextSize},
    {"stxt_t_placement_1", "t_placement_1", kLongTextSize},
    {"stxt_t_placement_2", "t_placement_2", kLongTextSize},
    {"stxt_t_placement_3", "t_placement_3", kLongTextSize},
    {"stxt_t_charging_1", "t_charging_1", kLongTextSize},
    {"stxt_t_charging_2", "t_charging_2", kLongTextSize},
    {"stxt_t_charging_3", "t_charging_3", kLongTextSize},
    {"stxt_t_meters_filled", "t_meters_filled", kTextSize},
    {"stxt_t_spin_1", "t_spin_1", kLongTextSize},
    {"stxt_t_spin_2", "t_spin_2", kLongTextSize},
    {"stxt_t_spin_3", "t_spin_3", kLongTextSize},
    {"stxt_t_spin_4", "t_spin_4", kLongTextSize},
    {"stxt_t_spin_5", "t_spin_5", kLongTextSize},
    {"stxt_t_counterspin_1", "t_counterspin_1", kLongTextSize},
    {"stxt_t_counterspin_2", "t_counterspin_2", kLongTextSize},
    {"stxt_t_counterspin_3", "t_counterspin_3", kLongTextSize},
    {"stxt_t_soft_shots_1", "t_soft_shots_1", kLongTextSize},
    {"stxt_t_soft_shots_2", "t_soft_shots_2", kLongTextSize},
    {"stxt_t_soft_shots_3", "t_soft_shots_3", kLongTextSize},
    {"stxt_t_smashes_1", "t_smashes_1", kLongTextSize},
    {"stxt_t_smashes_2", "t_smashes_2", kLongTextSize},
    {"stxt_t_smashes_3", "t_smashes_3", kLongTextSize},
    {"stxt_t_smashes_4", "t_smashes_4", kLongTextSize},
    {"stxt_t_focus_shots_1", "t_focus_shots_1", kLongTextSize},
    {"stxt_t_focus_shots_2", "t_focus_shots_2", kLongTextSize},
    {"stxt_t_focus_shots_3", "t_focus_shots_3", kLongTextSize},
    {"stxt_t_focus_shots_4", "t_focus_shots_4", kLongTextSize},
    {"stxt_t_exit_text", "t_exit_text", kLongTextSize},
    {"stxt_t_fail_text", "t_fail_text", kLongTextSize},
};

/** Text and buffer of each line of the menu. */
struct Brief {
    const char* m_id;
    int m_buffer;                       // in hudTrainingPopUp::m_briefs
};
const Brief kBriefs[hudTrainingPopUp::BRIEF_COUNT] = {
    {"stxt_brief_overview", 0},
    {"stxt_brief_serve_meter", 1},
    {"stxt_brief_serving", 2},
    {"stxt_brief_return", 3},
    {"stxt_brief_charging", 5},
    {"stxt_brief_spin", 6},
    {"stxt_brief_placement", 4},
    {"stxt_brief_soft_shot", 8},
    {"stxt_brief_smash", 9},
    {"stxt_brief_focus_shot", 10},
    {"stxt_brief_counter_spin", 7},
    {"stxt_brief_exit", 11},
};

/** The lines of the menu between the first and the last one. */
struct DrillLine {
    const char* m_unlockName;
    pongDrillType m_drill;
};
const DrillLine kDrillLines[] = {
    {"drill_serve_meter", DRILL_SERVE_METER},
    {"drill_serving", DRILL_SERVE_AIM},
    {"drill_return", DRILL_RETURN},
    {"drill_charging", DRILL_CHARGING},
    {"drill_spin", DRILL_SPIN},
    {"drill_placement", DRILL_PLACEMENT},
    {"drill_soft_shot", DRILL_SOFT_SHOT},
    {"drill_smash", DRILL_SMASH},
    {"drill_focus_shot", DRILL_FOCUS_SHOT},
    {"drill_counter_spin", DRILL_COUNTER_SPIN},
};

/** By pongDrillType, without DRILL_MOVEMENT. */
const char* const kHelpTips[] = {
    "stxt_tip_serve_meter", "stxt_tip_serving",  "stxt_tip_return",       "stxt_tip_placement",
    "stxt_tip_soft_shot",   "stxt_tip_charging", "stxt_tip_spin",         "stxt_tip_focus_shot",
    "stxt_tip_counter_spin", "stxt_tip_smash",
};

/** By pongDrillType. */
const char* const kStatesBegin[TrainingLogic::DRILL_COUNT] = {
    "TM_BEGIN_MOVEMENT", "TM_BEGIN_SERVE_METER", "TM_BEGIN_SERVING",    "TM_BEGIN_RETURNS",
    "TM_BEGIN_PLACEMENT", "TM_BEGIN_SOFT_SHOTS", "TM_BEGIN_CHARGING",   "TM_BEGIN_SPIN",
    "TM_BEGIN_FOCUS_SHOTS", "TM_BEGIN_COUNTERSPIN", "TM_BEGIN_SMASHES",
};

void ReadState(rage::swfCONTEXT* movie, const char* variable, int32_t& state) {
    if (const rage::swfVALUE* const value = movie->FindVariable(variable)) {
        state = value->ToInt();
    }
}

template <uint32_t kSize>
void ClearText(char (&text)[kSize]) {
    strncpy(text, kNoText, kSize);
}

}  // namespace

/** TrainingLogic::GetDrillResult @ 0x82102D58 | size: 0x94 */
TrainingLogic::DrillResult TrainingLogic::GetDrillResult() const {
    if (m_drill != -1) {
        uint8_t hasPassed = false;
        if (m_pDrills[m_drill]->IsFinished(&hasPassed)) {
            return hasPassed ? RESULT_PASSED : RESULT_FAILED;
        }
    }
    return RESULT_NONE;
}

/** hudTrainingPopUp::hudTrainingPopUp @ 0x82317EB8 | size: 0x688 */
hudTrainingPopUp::hudTrainingPopUp()
    : m_isFinished(false), m_pLogic(nullptr), m_isListOutdated(false), m_isPictureUnlocked(false), m_stateExit(-1),
      m_stateRetry(-1), m_stateMain(-1), m_stateComplete(-1), m_stateFail(-1), m_stateTipComplete(-1),
      m_stateTipFail(-1) {
    for (int32_t& state : m_statesBegin) {
        state = -1;
    }
    m_pMovieInfo = new FlashMovieInfo("TrainingMode", 500, 0x1400);
    m_pMovieInfo->m_eventCount = 100;
    m_pMovieInfo->m_symbolCount = 1000;

    char* text = m_texts;
    for (const TextEntry& entry : kTexts) {
        strncpy(text, kNoText, entry.m_size);
        text += entry.m_size;
    }
    ClearText(m_completeText);
    ClearText(m_helpTipTitle);
    ClearText(m_helpTip);
    for (char (&brief)[LONG_TEXT_SIZE] : m_briefs) {
        ClearText(brief);
    }
}

/** hudTrainingPopUp::~hudTrainingPopUp @ 0x82318540 | size: 0x70 */
hudTrainingPopUp::~hudTrainingPopUp() {
    delete m_pMovieInfo;
}

void hudTrainingPopUp::LoadHelpTip(int drill) {
    if (drill >= DRILL_SERVE_METER && drill <= DRILL_SMASH) {
        CopyLocalizedText(kHelpTips[drill - DRILL_SERVE_METER], m_helpTip, sizeof(m_helpTip));
    } else {
        rage_debugLog("unknown drill %d!", drill);
    }
}

/** hudTrainingPopUp::OnEnter @ 0x823185B0 | size: 0x5D0 */
void hudTrainingPopUp::OnEnter() {
    m_isFinished = false;
    m_pLogic = static_cast<TrainingLogic*>(lbl_8260639C);
    Advance(kFrameSeconds);
    EnableControllers();

    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("aspect", GetMovieAspect());
    movie->SetInt("resetTraining", 1);
    movie->SetInt("ACTIVE_CONTROLLER", g_pInputDataMgr->m_activeIndex);

    switch (m_pLogic->GetDrillResult()) {
    case TrainingLogic::RESULT_NONE:
        movie->SetInt("STATE_CURRENT", m_stateMain);
        break;
    case TrainingLogic::RESULT_PASSED: {
        LoadHelpTip(m_pLogic->m_drill);
        movie->SetInt("STATE_CURRENT", strlen(m_helpTip) != 0 ? m_stateTipComplete : m_stateComplete);

        const int rating = m_pLogic->m_pDrills[m_pLogic->m_drill]->GetRating();
        movie->SetInt("ranking", rating + 1);
        // Slot 15 of the drills returns 5, the best rating.
        const bool isBest = rating == m_pLogic->m_pDrills[m_pLogic->m_drill]->GetUnk15();
        CopyLocalizedText(isBest ? "stxt_t_complete_text_max" : "stxt_t_complete_text", m_completeText,
                          sizeof(m_completeText));
        movie->SetInt("SHOW_UNLOCK", m_isPictureUnlocked);
        SendContextMessage(msgTraining::kDrillSuccessful, kMessageTargetsUi, 0, 0);
        break;
    }
    case TrainingLogic::RESULT_FAILED:
        LoadHelpTip(m_pLogic->m_drill);
        movie->SetInt("STATE_CURRENT", strlen(m_helpTip) != 0 ? m_stateTipFail : m_stateFail);
        SendContextMessage(msgTraining::kDrillFailed, kMessageTargetsUi, 0, 0);
        break;
    default:
        rage_debugLog("need to handle drill state %d!", m_pLogic->GetDrillResult());
        break;
    }
    Restart();
    m_isPictureUnlocked = false;
}

/** hudTrainingPopUp::Update @ 0x82318B80 | size: 0x2A8 */
void hudTrainingPopUp::Update() {
    if (m_isListOutdated) {
        Restart();
        m_isListOutdated = false;
    }
    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    Advance(kFrameSeconds);
    const rage::swfVALUE* const current = movie->FindVariable("STATE_CURRENT");
    const int32_t state = current != nullptr ? current->ToInt() : -1;

    bool isLeaving = false;
    if (state == m_stateExit) {
        int32_t isExitDone = 0;
        movie->ReadInt("EXIT_DONE", &isExitDone);
        if (isExitDone != 0) {
            m_pLogic->m_drill = -1;
            g_pGameData->m_quitReason = 1;
            g_pGameData->m_bQuitRequested = true;
            isLeaving = true;
        }
    } else {
        int drill = 0;
        while (drill < TrainingLogic::DRILL_COUNT && state != m_statesBegin[drill]) {
            ++drill;
        }
        if (drill < TrainingLogic::DRILL_COUNT) {
            m_pLogic->m_drill = drill;
        }
        if (drill < TrainingLogic::DRILL_COUNT || state == m_stateRetry) {
            m_isFinished = true;
            isLeaving = true;
        }
    }
    if (isLeaving) {
        g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
        g_pScreenCaptureMgr->m_captures[0].m_bCut = true;
    }
    if (g_pGameData->m_bQuitRequested) {
        m_isFinished = true;
    }
    UpdateControllerScreen();
}

void hudTrainingPopUp::SetLine(rage::swfBASE& line, const rage::swfVALUE& length, int status, int rank) {
    line.SetMember(rage::swfVALUE(length.ToInt() - 2), rage::swfVALUE(static_cast<int32_t>(status)));
    line.SetMember(rage::swfVALUE(length.ToInt() - 1), rage::swfVALUE(static_cast<int32_t>(rank)));
}

/** hudTrainingPopUp::Restart @ 0x82318E28 | size: 0xE30 */
void hudTrainingPopUp::Restart() {
    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    rage::swfVALUE lineCount;
    rage::swfVALUE length;
    rage::swfVALUE element;

    rage::swfBASE* const lines = movie->FindVariable("LIST_MAIN")->m_object;
    lines->GetMember(rage::swfVALUE("length"), lineCount);
    lines->GetMember(rage::swfVALUE(static_cast<int32_t>(0)), element);
    rage::swfBASE* line = element.ToObject();
    line->GetMember(rage::swfVALUE("length"), length);
    SetLine(*line, length, STATUS_OPEN, 0);
    lines->GetMember(rage::swfVALUE(lineCount.ToInt() - 1), element);
    line = element.ToObject();
    line->GetMember(rage::swfVALUE("length"), length);
    SetLine(*line, length, STATUS_OPEN, 0);

    // The first drill is always open.
    const uint32_t controller = g_pInputDataMgr->m_activeIndex;
    if (controller < 4) {
        g_pUnlockMgr->Unlock(controller, kUnlockGroupDrills, kDrillLines[0].m_unlockName, kFirstDrillDialog, false);
    } else {
        rage_debugLog("hudTrainingPopUp::Restart() - invalid user index %d for player 0", controller);
    }

    int32_t index = 1;
    for (const DrillLine& drill : kDrillLines) {
        lines->GetMember(rage::swfVALUE(index), element);
        ++index;
        line = element.ToObject();
        line->GetMember(rage::swfVALUE("length"), length);
        const bool isLocked = g_pUnlockMgr->IsLockedForAll(kUnlockGroupDrills, drill.m_unlockName);
        const drillRatingTable* const saved = static_cast<const drillRatingTable*>(g_pTrainingSaveData);
        SetLine(*line, length, isLocked ? STATUS_LOCKED : STATUS_OPEN,
                saved->m_ratings[g_pInputDataMgr->m_activeIndex][drill.m_drill] + 1);
    }
}

/** hudTrainingPopUp::ReadStates @ 0x82319C58 | size: 0x278 */
void hudTrainingPopUp::ReadStates() {
    rage::swfCONTEXT* const movie = GetFlashContext();
    ReadState(movie, "TM_BEGIN_EXIT", m_stateExit);
    for (int i = 0; i < TrainingLogic::DRILL_COUNT; ++i) {
        ReadState(movie, kStatesBegin[i], m_statesBegin[i]);
    }
    ReadState(movie, "TM_BEGIN_RETRY", m_stateRetry);
    ReadState(movie, "TM_MAIN", m_stateMain);
    ReadState(movie, "TM_COMPLETE", m_stateComplete);
    ReadState(movie, "TM_FAIL", m_stateFail);
    ReadState(movie, "TM_TIP_COMPLETE", m_stateTipComplete);
    ReadState(movie, "TM_TIP_FAIL", m_stateTipFail);
}

/** hudTrainingPopUp::LoadTexts @ 0x82319ED0 | size: 0x13E8 */
void hudTrainingPopUp::LoadTexts() {
    rage::swfCONTEXT* const movie = GetFlashContext();
    char* text = m_texts;
    for (const TextEntry& entry : kTexts) {
        CopyLocalizedText(entry.m_id, text, entry.m_size);
        movie->SetString(entry.m_variable, text);
        text += entry.m_size;
    }
    SetLocalizedText(movie, "t_complete_text", "stxt_t_complete_text", m_completeText);
    // The original allows 0x200 characters here, more than the buffer has.
    CopyLocalizedText("stxt_help_tips", m_helpTipTitle, LONG_TEXT_SIZE);
    movie->SetString("t_help_tip", m_helpTipTitle);
    movie->SetString("t_help_tip_text", m_helpTip);
    for (int i = 0; i < BRIEF_COUNT; ++i) {
        char* const brief = m_briefs[kBriefs[i].m_buffer];
        CopyLocalizedText(kBriefs[i].m_id, brief, LONG_TEXT_SIZE);
        movie->SetArrayElement("LIST_DESCRIPTION", i, rage::swfVALUE(brief));
    }
    SetLocalizedText(movie, "t_next_page", "stxt_next_page", m_nextPage);
    SetLocalizedText(movie, "t_previous_page", "stxt_previous_page", m_previousPage);
    SetLocalizedText(movie, "t_start_drill", "stxt_start_drill", m_startDrill);
    SetLocalizedText(movie, "t_default_controls", "stxt_loading_controls", m_defaultControls);
    SetLocalizedText(movie, "t_unlock", "stxt_training_unlock", m_unlock);
    SetLocalizedText(movie, "t_unlock_text", "stxt_training_unlock_text", m_unlockText);
}
