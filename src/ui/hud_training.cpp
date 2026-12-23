/**
 * hud_training.cpp — the screen over the game in the training mode
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "hud_training.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/drill/pong_drill.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/match/pong_states_internal.hpp"
#include "game/player/pong_player.hpp"
#include "game/pong_controls.hpp"
#include "hud_internal.hpp"
#include "rage/time_manager.hpp"

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game
extern ControllerRecords* g_pInputDataMgr;      // @ 0x8271A31C
extern void* g_pPlayerMgr;                      // @ 0x82606430
extern uint8_t g_bServeMeterLeft;               // @ 0x8261A4D7  moves the serve meter from x 800 to 700
extern void* g_pongMatchTiming;                 // @ 0x8271A2E8
extern int32_t g_pausingPlayer;                 // @ 0x825C478C
extern int g_trainingHudVersion;                // @ 0x8260653C

namespace {

const int kPauseButton = 0;                     // in ControllerRecord::m_pButtons
const float kSortKey = 3.0f;                    // @ 0x825C2EA0, a writable global in the original

/** Start of the match clock. */
struct MatchClockView {
    float m_speed;                  // +0x00
    int32_t m_unk04;                // +0x04
    uint8_t m_flags;                // +0x08

    static const uint8_t kUnkFlag = 0x40;
};

struct TextEntry {
    const char* m_id;               // in the string table
    const char* m_variable;         // in the movie
};
const TextEntry kTexts[hudTrainingHUD::kTextCount] = {
    {"stxt_t_successful_shots", "t_successful_shots"},
    {"stxt_t_remaining_shots", "t_remaining_shots"},
    {"stxt_t_target_hits", "t_target_hits"},
    {"stxt_t_topspin", "t_topspin"},
    {"stxt_t_backspin", "t_backspin"},
    {"stxt_t_leftspin", "t_leftspin"},
    {"stxt_t_rightspin", "t_rightspin"},
    {"stxt_t_focus_topspin", "t_focus_topspin"},
    {"stxt_t_focus_backspin", "t_focus_backspin"},
    {"stxt_t_focus_leftspin", "t_focus_leftspin"},
    {"stxt_t_focus_rightspin", "t_focus_rightspin"},
    {"stxt_t_time_remaining", "t_time_remaining"},
    {"stxt_t_meters_filled", "t_meters_filled"},
};

/** Variables with the values of "training_state", in the order of pongDrillType. */
const char* const kDrillVariables[hudTrainingHUD::kDrillCount] = {
    "movement", "serve_meter", "serving", "returns", "placement", "soft_shots",
    "charging", "spin", "focus_shots", "counterspin", "smash_shots",
};

pongPlayer* GetActivePlayer() {
    const PlayerManagerView* const manager = static_cast<const PlayerManagerView*>(g_pPlayerMgr);
    return reinterpret_cast<pongPlayer*>(manager->m_pPlayers[manager->m_slotPlayers[0]]);
}

/** Leaves the value alone if the movie does not have the variable. */
void ReadVariable(rage::swfCONTEXT* movie, const char* name, int32_t& value) {
    if (const rage::swfVALUE* const variable = movie->FindVariable(name)) {
        value = variable->ToInt();
    }
}

}  // namespace

/** hudTrainingHUD::hudTrainingHUD @ 0x822F9EA8 | size: 0x264 */
hudTrainingHUD::hudTrainingHUD() {
    g_pTrainingHud = this;
    m_pMovieInfo = new FlashMovieInfo("TrainingHUD", 500, 0x1400);
    m_pMovieInfo->m_eventCount = 100;
    for (int32_t& state : m_drillStates) {
        state = -1;
    }
    m_clockText[0] = '\0';
    m_characterName[0] = '\0';
    for (char (&text)[kTextSize] : m_texts) {
        strncpy(text, "<need string table entry>", kTextSize);
    }
    RegisterMessageSink(this, 2);
}

/** hudTrainingHUD::~hudTrainingHUD @ 0x822FA110 | size: 0xA0 */
hudTrainingHUD::~hudTrainingHUD() {
    UnregisterMessageSink(this);
    delete m_pMovieInfo;
    g_pTrainingHud = nullptr;
}

/** hudTrainingHUD::OnEnter @ 0x822FA1B0 | size: 0x18C */
void hudTrainingHUD::OnEnter() {
    FlashLock lock(this);
    GetFlashContext()->SetInt("aspect", GetMovieAspect());
    SetDrill(-1);
    m_clockText[0] = '\0';
    SetTimeLow(false);
    ShowArrow(0);
    m_serveMeterTimer = 0.0f;
    ShowServeMeter(false, 0.0f);

    int character = 0;
    if (g_pPlayerMgr == nullptr) {
        rage_debugLog("PLAYERMANAGER does not exist yet, there is no loaded character!");
    } else {
        character = GetSlotCharacter(0);
    }
    if (character >= 0) {
        char stringId[0x20];
        snprintf(stringId, sizeof(stringId), "name_%s",
                 g_pCharDataMgr->m_ppCharacters[character]->m_pCreature->m_modelNames[0][0]);
        CopyLocalizedText(stringId, m_characterName, sizeof(m_characterName));
    }
    SetCurrentSpin(0);
}

/** hudTrainingHUD::Update @ 0x822FA340 | size: 0x1D4 */
void hudTrainingHUD::Update() {
    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->Advance(kFrameSeconds, true, false);

    if (g_pShell->_unk00C == GAME_STATE_GAME) {
        const ControllerRecord& controller = g_pInputDataMgr->m_records[g_pInputDataMgr->m_activeIndex];
        if (CheckButtonPressed(&controller.m_pButtons[kPauseButton])) {
            MatchClockView* const clock = static_cast<MatchClockView*>(g_pongMatchTiming);
            clock->m_speed = 1.0f;
            clock->m_unk04 = 0;
            clock->m_flags &= static_cast<uint8_t>(~MatchClockView::kUnkFlag);
            fsmMachine_SetNextState(g_pShell, GAME_STATE_PAUSE);
            g_pausingPlayer = 0;
        }
    }

    if (m_drillType == DRILL_SERVE_AIM || m_drillType == DRILL_SERVE_METER) {
        if (m_serveMeterTimer > 0.0f) {
            m_serveMeterTimer -= g_timeManager.m_frameTime;
            if (m_serveMeterTimer <= 0.0f) {
                m_serveMeterTimer = 0.0f;
                movie->SetInt("toggleServeMeter", 0);
            }
        }
        movie->SetInt("playerServeTimer", static_cast<int>(GetActivePlayer()->m_unk19C8));
        movie->SetInt("SpinWheelSpeed", static_cast<int>(GetActivePlayer()->m_unk19D0));
    }
}

/** hudTrainingHUD::OnMessage @ 0x822FA518 | size: 0xE0 */
void hudTrainingHUD::OnMessage(const pongMessage* message) {
    switch (message->m_id) {
    case msgGame::kStartServeMeter:
        if (pongServeMeter* const meter = static_cast<pongServeMeter*>(GetActivePlayer()->m_unk1840)) {
            meter->m_unk20 = 0;     // cleared as one word
            meter->m_unk21 = 0;
            meter->m_unk22 = 0;
        }
        ShowServeMeter(true, 0.0f);
        break;
    case msgGame::kStopServeMeter:
        ShowServeMeter(false, 0.0f);
        break;
    case msgGame::kServeToss:
        ShowServeMeter(false, 1.0f);
        break;
    default:
        break;
    }
}

/** hudTrainingHUD::LoadMovie @ 0x822FA5F8 | size: 0x11C */
void hudTrainingHUD::LoadMovie() {
    Load(g_trainingHudVersion + 50);
    Advance(kFrameSeconds);
    {
        FlashLock lock(this);
        rage::swfCONTEXT* const movie = GetFlashContext();
        ReadDrillStates(movie);
        ReadArrowDirections(movie);
        movie->SetInt("debug_text", 0);
        movie->SetString("t_time", m_clockText);
        movie->SetString("player_name", m_characterName);
        LoadTexts(movie);
    }
    m_sortKey = kSortKey;
}

/** hudTrainingHUD::ReadDrillStates @ 0x822FACC8 | size: 0x1B4 */
void hudTrainingHUD::ReadDrillStates(rage::swfCONTEXT* movie) {
    for (int i = 0; i < kDrillCount; ++i) {
        ReadVariable(movie, kDrillVariables[i], m_drillStates[i]);
    }
    ReadVariable(movie, "none", m_noDrillState);
}

/** hudTrainingHUD::ReadArrowDirections @ 0x822FAE80 | size: 0xD4 */
void hudTrainingHUD::ReadArrowDirections(rage::swfCONTEXT* movie) {
    ReadVariable(movie, "blank_arrow", m_noArrow);
    ReadVariable(movie, "up_arrow", m_upArrow);
    ReadVariable(movie, "down_arrow", m_downArrow);
    ReadVariable(movie, "left_arrow", m_leftArrow);
    ReadVariable(movie, "right_arrow", m_rightArrow);
}

/** hudTrainingHUD::LoadTexts @ 0x822FAF58 | size: 0x2F4 */
void hudTrainingHUD::LoadTexts(rage::swfCONTEXT* movie) {
    for (int i = 0; i < kTextCount; ++i) {
        SetLocalizedText(movie, kTexts[i].m_variable, kTexts[i].m_id, m_texts[i]);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Values that the drills show
// ─────────────────────────────────────────────────────────────────────────────

void hudTrainingHUD::SetValue(const char* name, int value) {
    FlashLock lock(this);
    GetFlashContext()->SetInt(name, value);
}

/** hudTrainingHUD::SetDrill @ 0x822FA718 | size: 0xA0 */
void hudTrainingHUD::SetDrill(int drillType) {
    FlashLock lock(this);
    GetFlashContext()->SetInt("training_state", drillType == -1 ? m_noDrillState : m_drillStates[drillType]);
    m_drillType = drillType;
}

/** hudTrainingHUD::SetTriesLeft @ 0x822FA7B8 | size: 0x60 */
void hudTrainingHUD::SetTriesLeft(int tries) {
    SetValue("possible", tries);
}

/** hudTrainingHUD::SetSuccesses @ 0x822FA818 | size: 0x60 */
void hudTrainingHUD::SetSuccesses(int successes) {
    SetValue("completed", successes);
}

/** hudTrainingHUD::SetTimeLow @ 0x822FA878 | size: 0x74 */
void hudTrainingHUD::SetTimeLow(bool isLow) {
    SetValue("time_low", isLow ? 1 : 0);
}

/** hudTrainingHUD::ShowArrow @ 0x822FA8F0 | size: 0x60 */
void hudTrainingHUD::ShowArrow(int /*unused*/) {
    SetValue("arrow_direction", m_noArrow);
}

/** hudTrainingHUD::ShowServeMeter @ 0x822FA950 | size: 0x22C */
void hudTrainingHUD::ShowServeMeter(bool show, float hideDelay) {
    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();

    if (show) {
        const float x = g_bServeMeterLeft ? 700.0f : 800.0f;
        movie->SetInt("ServeMeterX", static_cast<int>(x + 0.5f));
        movie->SetInt("ServeMeterY", 500);
        movie->SetInt("toggleServeMeter", 1);
        movie->SetInt("spinalpha", 1);

        const pongPlayer* const player = GetActivePlayer();
        movie->SetInt("ServeMeterscale", 90);
        movie->SetInt("playersSpin", static_cast<int>(player->m_unk19C8));
        movie->SetInt("SpinWheelSpeed", static_cast<int>(player->m_unk19D0));
    } else if (hideDelay > 0.0f) {
        m_serveMeterTimer = hideDelay;
    } else {
        m_serveMeterTimer = 0.0f;
        movie->SetInt("toggleServeMeter", 0);
    }
}

/** hudTrainingHUD::SetFullCharges @ 0x822FAC08 | size: 0x60 */
void hudTrainingHUD::SetFullCharges(int count) {
    SetValue("charging_score", count);
}

/** hudTrainingHUD::SetCurrentSpin @ 0x822FAC68 | size: 0x60 */
void hudTrainingHUD::SetCurrentSpin(int spin) {
    SetValue("currentSpin", spin);
}

void hudTrainingHUD::SetClock(float seconds) {
    const float wholeSeconds = std::ceil(seconds);
    const int time = static_cast<int>(wholeSeconds < 0.0f ? wholeSeconds - 0.5f : wholeSeconds + 0.5f);
    const int minutes = time / 60;
    const int rest = time % 60;

    char text[0x20];
    snprintf(text, sizeof(text), rest < 10 ? "%d:0%d" : "%d:%d", minutes, rest);
    strncpy(m_clockText, text, sizeof(m_clockText));
}
