/**
 * hud_pause.hpp — menu of a paused match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/pong_controls.hpp"
#include "hud.hpp"

/** Plays the "pongPause_001" movie.  [vtables @ 0x8206063C, 0x82060664], 0x11B4 bytes */
class hudPause : public hudFlashBase {
public:
    /** Pages of the menu. The names are from the script of pongPause_001, there with "iPAUSE_". */
    enum Page : int32_t {
        PAGE_NONE = -1,             // before the first page; the movie has none with this number
        PAGE_MAIN = 0,
        PAGE_OPTIONS = 1,
        PAGE_OPTIONS_AUDIO = 2,
        PAGE_CONTROLLER = 3,
        PAGE_OPTIONS_GAME = 7,
        PAGE_MAIN_TRAINING = 8,
    };
    /** Elements of the movie's "gameSelection" array. */
    enum GameOption {
        OPTION_VIBRATION,
        OPTION_BRIGHTNESS,
        OPTION_HELP_TIPS,
        OPTION_RESERVED,            // no line of the menu shows it, and the program never sets it; purpose unknown
        OPTION_SINGLE_PLAYER_CAMERA,
        OPTION_MULTI_PLAYER_CAMERA,
        OPTION_INLINE_CAMERA,
        OPTION_AUTO_FOCUS,
        GAME_OPTION_COUNT,
    };
    /** Elements of the movie's "audioSelection" array. The first five are the volumes of gdOptionsValues. */
    enum { AUDIO_OPTION_SPEAKERS = 5, AUDIO_OPTION_COUNT = 6 };

    hudPause();                     //     @ 0x82312B60
    ~hudPause() override;           // [0] @ 0x82312C68 (body 0x82312CB8)
    void Update() override;         // [2] @ 0x823132F0
    void OnEnter() override;        // [5] @ 0x82312D28
    void Draw() override;           // [6] @ 0x82314018

    /** Gives the options to the rest of the game, after the menu was left. @ 0x82314038 */
    void Leave();
    /** Compares what the menu was opened with, except the options of the gamer. @ 0x823136F0 */
    bool HaveOptionsChanged() const;
    /** The controller that opened the menu. */
    int GetController() const { return g_pInputDataMgr->m_playerControllers[m_player]; }

    bool m_bFirstEntry;             // +0x60
    bool m_bDone;                   // +0x61  the gamer has made a choice that closes the menu
    bool m_reservedFlag;            // +0x62  purpose unknown
    bool m_bVisible;                // +0x63  nothing is drawn while clear
    int32_t m_player;               // +0x64  who paused the match
    int32_t m_helpTip;              // +0x68  index of the help tip that is reviewed
    bool m_bCoverWithTransition;    // +0x6C  a transition was running when the menu came up
    int32_t m_gameSelection[GAME_OPTION_COUNT];     // +0x70  when the options pages were opened
    int32_t m_audioSelection[AUDIO_OPTION_COUNT];   // +0x90  the same
    int32_t m_controllerConfig;     // +0xA8  the same

    /** @ 0x82314F78 */
    static bool CanResume();

private:
    void LoadTexts();               // @ 0x82314170
    template <uint32_t kSize>
    void SetText(const char* variable, const char* stringId, char (&buffer)[kSize]);
    /** Exchanges the options with the movie while an options page is shown. @ 0x823137D8 */
    void UpdateOptions();
    void UpdateSelection(rage::swfCONTEXT* movie);      // expanded inline
    /** Closes the menu. The current picture stays until the screen after it is ready. Expanded inline. */
    void CloseWithTransition();
    void ShowHelpTip();             // @ 0x82313DD0
    /** Called when the dialog of a help tip closes. @ 0x82313F88 */
    void OnHelpTipClosed();

    // The movie keeps pointers to all of these.
    enum { kTextSize = 0x20, kLongTextSize = 0x200 };
    char m_pauseText[kTextSize];            // +0x0AC
    char m_optionsText[kTextSize];          // +0x0CC
    char m_gameOptionsText[kTextSize];      // +0x0EC
    char m_audioOptionsText[kTextSize];     // +0x10C
    char m_controllerMapText[kTextSize];    // +0x12C
    char m_backText[kTextSize];             // +0x14C
    char m_acceptText[kTextSize];           // +0x16C
    char m_leftSpinText[kTextSize];         // +0x18C
    char m_rightSpinText[kTextSize];        // +0x1AC
    char m_moveCharacterText[kTextSize];    // +0x1CC
    char m_backSpinText[kTextSize];         // +0x1EC
    char m_topSpinText[kTextSize];          // +0x20C
    char m_focusMovesText[kTextSize];       // +0x22C
    char m_yesText[kTextSize];              // +0x24C
    char m_noText[kTextSize];               // +0x26C
    char m_resumeGameText[kTextSize];       // +0x28C
    char m_resumeDrillText[kTextSize];      // +0x2AC
    char m_quitText[kTextSize];             // +0x2CC
    char m_controllerText[kTextSize];       // +0x2EC
    char m_musicVolumeText[kTextSize];      // +0x30C
    char m_sfxVolumeText[kTextSize];        // +0x32C
    char m_speechVolumeText[kTextSize];     // +0x34C
    char m_announcerVolumeText[kTextSize];  // +0x36C
    char m_characterRelativeText[kTextSize];    // +0x38C
    char m_staticText[kTextSize];           // +0x3AC
    char m_quitGameText[kTextSize];         // +0x3CC
    char m_homeTheaterText[kTextSize];      // +0x3EC
    char m_tvText[kTextSize];               // +0x40C
    char m_reviewHelpTipsText[kTextSize];   // +0x42C
    char m_restoreDefaultsText[kTextSize];  // +0x44C
    char m_orText[kTextSize];               // +0x46C
    char m_softShotText[kTextSize];         // +0x48C
    char m_rightTriggerText[kTextSize];     // +0x4AC
    char m_leftTriggerText[kTextSize];      // +0x4CC
    char m_vibrationText[kTextSize];        // +0x4EC
    char m_brightnessText[kTextSize];       // +0x50C
    char m_helpText[kTextSize];             // +0x52C
    char m_cinematicCameraText[kTextSize];  // +0x54C
    char m_crowdVolumeText[kTextSize];      // +0x56C
    char m_speakersText[kTextSize];         // +0x58C
    char m_onText[kTextSize];               // +0x5AC
    char m_offText[kTextSize];              // +0x5CC
    char m_nearText[kTextSize];             // +0x5EC
    char m_farText[kTextSize];              // +0x60C
    char m_cameraViewText[kTextSize];       // +0x62C
    char m_trainingMenuText[kTextSize];     // +0x64C
    char m_restartDrillText[kTextSize];     // +0x66C
    char m_configurationText[kTextSize];    // +0x68C
    char m_quickTapText[kTextSize];         // +0x6AC
    char m_quickFlickText[kTextSize];       // +0x6CC
    char m_currentPlayerViewText[kTextSize];    // +0x6EC
    char m_player1ViewText[kTextSize];      // +0x70C
    char m_player2ViewText[kTextSize];      // +0x72C
    char m_restartMatchText[kTextSize];     // +0x74C
    char m_restartMessageText[kLongTextSize];   // +0x76C
    char m_autoActivateText[0x40];          // +0x96C
    char m_quitMessageText[kLongTextSize];  // +0x9AC
    char m_configNoteTexts[3][kLongTextSize];   // +0xBAC

public:
    int32_t m_page;                 // +0x11AC  the movie's "currState"
    int32_t m_previousPage;         // +0x11B0  in the frame before
};
