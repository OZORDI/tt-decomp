/**
 * hud_credits.cpp — credits roll screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Plays the "credits" movie. pongCreditsContext in pong_states.cpp drives it.
 *
 * Not lifted: 0x823202D0 (Update, fills the movie's cells) and 0x8231F728
 * (loads the credits XML into the two trees).
 */

#include "hud_internal.hpp"

#include "../game/match/pong_ui_data.hpp"
#include "../game/pong_controls.hpp"

extern ControllerRecords* g_pPlayerRecords;         // @ 0x8271A31C

// Sound manager. Only the field passed back to it below is known here.
struct SoundManagerView {
    uint8_t m_unk00[0x38];
    void* m_pUnk38;                                 // +0x38
};
extern void* g_pSceneRenderObj;                     // @ 0x82606410  the sound manager, despite the name
extern void audManager_PlayByName(void* manager, const char* name, void* bank, int unk,
                                  float unkF1, float unkF2);    // @ 0x821B5ED8

namespace {

// Button codes of ControllerRecord::IsButtonDown, named after what they do
// here. Which physical inputs they are is not established.
enum {
    BUTTON_RAISE_SPEED = 0x12,
    BUTTON_LOWER_SPEED = 0x13,
};

// Indices into ControllerRecord::m_pButtons.
enum {
    BUTTON_ANY_LEAVE = 2,   // leaves only when the back prompt is hidden
    BUTTON_BACK = 4,
};

float Clamp(float value, float low, float high) {
    const float raised = (value - low >= 0.0f) ? value : low;
    return (raised - high >= 0.0f) ? high : raised;
}

}  // namespace

/** hudCredits::hudCredits @ 0x8231F4C0 | size: 0x16C */
hudCredits::hudCredits()
    : m_tree60(),
      m_tree70(),
      m_ppEntries(nullptr),
      m_entryCount(0),
      m_entryCapacity(0),
      m_unk88(0),
      m_pUnk8C(nullptr),
      m_unk90(0),
      m_unk92(0),
      m_pSettings(nullptr),
      m_unk99(0),
      m_bFirstEnter(1),
      m_bShowBackPrompt(0),
      m_unk9C(0),
      m_offset(0.0f),
      m_speed(0.0f),
      m_unkAC(0.0f),
      m_unkB0() {
    m_pMovieInfo = new FlashMovieInfo("credits", 2000, 0x1400);
}

/** hudCredits::~hudCredits @ 0x8231F680 (scalar deleting wrapper at 0x8231F630) */
hudCredits::~hudCredits() {
    delete m_pMovieInfo;
    if (m_unk92 != 0) {
        ::operator delete(m_pUnk8C);
    }
    if (m_entryCapacity != 0) {
        delete[] m_ppEntries;
    }
    xmlTree_Destroy(&m_tree70);
    xmlTree_Destroy(&m_tree60);
}

/** hudCredits::OnEnter @ 0x82320138 | size: 0x194 */
void hudCredits::OnEnter() {
    AdvanceOneFrame();

    {
        FlashLock lock(this);
        m_bLeaveRequested = 0;
        m_unk99 = 0;
        m_unk9C = 0;
        m_offset = m_pSettings->m_initialOffset;
        m_speed = m_pSettings->m_initialSpeed;

        FlashContext* movie = GetFlashContext();
        if (m_bFirstEnter) {
            m_bFirstEnter = 0;
            FlashContext_SetInt(movie, "aspect", GetMovieAspect());
            FlashContext_ReadInt(movie, "NUM_CELLS", &m_cellCount);
            CopyLocalizedText("stxt_back", m_backText, sizeof(m_backText));
            FlashContext_SetString(GetFlashContext(), "t_back", m_backText);
        }
        FlashContext_SetInt(movie, "reset", 1);
        FlashContext_SetInt(movie, "back_prompt_alpha", m_bShowBackPrompt ? 100 : 0);
    }

    AdvanceOneFrame();
}

/** hudCredits::Draw @ 0x82320880 | size: 0x10 */
void hudCredits::Draw() {
    m_unk08 = 1.0f;
    hudFlashBase::Draw();
}

/** hudCredits::HandleInput @ 0x82320890 | size: 0x18C */
void hudCredits::HandleInput() {
    if (m_bLeaveRequested) {
        return;
    }

    const ControllerRecord& controller = g_pPlayerRecords->m_records[g_pPlayerRecords->m_activeIndex];
    ButtonState* buttons = controller.m_pButtons;
    if (CheckButtonPressed(&buttons[BUTTON_BACK])) {
        audManager_PlayByName(g_pSceneRenderObj, "HUD:BACK",
                              static_cast<SoundManagerView*>(g_pSceneRenderObj)->m_pUnk38, 0, 1.0f, 0.0f);
        m_bLeaveRequested = 1;
    } else if (CheckButtonPressed(&buttons[BUTTON_ANY_LEAVE]) && !m_bShowBackPrompt) {
        m_bLeaveRequested = 1;
    }

    const float maxSpeed = m_pSettings->m_maxSpeed;
    if (controller.IsButtonDown(BUTTON_LOWER_SPEED)) {
        m_speed = Clamp(m_speed - m_pSettings->m_acceleration, -maxSpeed, maxSpeed);
    } else if (controller.IsButtonDown(BUTTON_RAISE_SPEED)) {
        m_speed = Clamp(m_speed + m_pSettings->m_acceleration, -maxSpeed, maxSpeed);
    }

    // Past the offset limit only negative speeds are allowed.
    if (m_offset > m_pSettings->m_offsetClamp) {
        m_speed = Clamp(m_speed, -maxSpeed, 0.0f);
    }
}
