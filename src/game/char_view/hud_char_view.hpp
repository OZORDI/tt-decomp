/**
 * hud_char_view.hpp — movie of the character viewer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "ui/hud.hpp"

/**
 * hudCharView  [vtables @ 0x8206275C and 0x82062784], 0x508 bytes
 *
 * Has a name of its own because ui/hud.hpp declares the original one without
 * members.
 */
class hudCharViewScreen : public hudFlashBase {
public:
    hudCharViewScreen();                    //     @ 0x82320A20
    ~hudCharViewScreen() override;          // [0] @ 0x82320B20 (body 0x82320B70)
    void Update() override;                 // [2] @ 0x82320D68
    void OnEnter() override;                // [5] @ 0x82320BE0

    /** Shows or hides a part of the screen; `command` is a variable of the movie. @ 0x82321118 */
    void SetPartShown(const char* command, bool isShown);
    /** Hides the arrows beside the name, for when there is nothing to choose. @ 0x823215A8 */
    void SetArrowsHidden(bool isHidden);
    /** Starts a change of view, with the numbers of pongCharViewContext::View. @ 0x82320DF8 */
    void GoToView(int view);
    /** Fills in the name and the facts about a character. @ 0x82320EC8 */
    void ShowCharacter(int character);
    /** Whether the movie has faded the character out. Expanded inline. */
    bool IsFadedOut();
    /** Tells the movie which controller is in use. Expanded inline. */
    void SetActiveController(int controller);

    uint8_t m_isFirstEntry = 1;             // +0x60
    uint8_t m_isHelpShown = 0;              // +0x61
    int32_t m_movieState = -1;              // +0x64  the movie's CURRENT_STATE: 0 far view, 1 near view

    // The movie keeps pointers to these texts.
    char m_name[0x20];                      // +0x68
    char m_labels[12][0x20];                // +0x88
    char m_loadingText[0x100];              // +0x208
    char m_factLabels[4][0x20];             // +0x308
    char m_strengths[0x100];                // +0x388
    char m_born[0x20];                      // +0x488
    char m_age[0x20];                       // +0x4A8
    char m_height[0x20];                    // +0x4C8
    char m_weight[0x20];                    // +0x4E8

private:
    void LoadLabels();                      // @ 0x82321190
};
