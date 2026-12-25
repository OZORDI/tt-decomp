/**
 * dialog_manager.hpp — the dialogs that wait to be shown
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "dialog_result.hpp"
#include "game/match/pong_context.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/net_callback.hpp"

/** What a dialog is about and how it is closed. Only the types with a known property are named. */
enum dialogType : int32_t {
    DIALOG_TYPE_ANY = -1,
    DIALOG_TYPE_POINT_TIP = 2,      // taken back when the point is over
    DIALOG_TYPE_JOIN = 7,           // stays when a game is joined from the HUD
    DIALOG_TYPE_HELP_TIP = 12,      // help tips of the pause menu
};
constexpr int32_t DIALOG_CONTROLLER_ANY = -1;

/** Orders a dialog. 0x40 bytes in the original. */
struct dialogRequest {
    dialogRequest() = default;
    /** Copies the members but not the padding between them, as in the original. */
    dialogRequest(const dialogRequest& other)
        : m_timeLeft(other.m_timeLeft), m_priority(other.m_priority), m_type(other.m_type),
          m_dialogId(other.m_dialogId), m_promptText(other.m_promptText), m_buttonCount(other.m_buttonCount),
          m_callback(other.m_callback), m_pCallbackEvent(other.m_pCallbackEvent), m_controller(other.m_controller),
          m_extraLines(other.m_extraLines), m_pausesGame(other.m_pausesGame), m_icon(other.m_icon),
          m_inputMode(other.m_inputMode) {}
    dialogRequest& operator=(const dialogRequest&) = default;

    float m_timeLeft = -1.0f;       // +0x00  below 0 = no limit; events set it to 0 to close the dialog
    int32_t m_priority = 0;         // +0x04  the highest one is shown first
    int32_t m_type = 0;             // +0x08  dialogType, also the number of the title
    int32_t m_dialogId = 0;         // +0x0C  number of the text, an id of a dialogData entry
    int32_t m_promptText = 0;       // +0x10  number of the names of the buttons, see hudDialog::SetPromptTexts
    int32_t m_buttonCount = 1;      // +0x14  1: yes, 2: and no, 3: and cancel
    netCallback m_callback;         // +0x18
    void* m_pCallbackEvent = nullptr;   // +0x28  passed to m_callback
    int32_t m_controller = DIALOG_CONTROLLER_ANY;   // +0x2C
    int32_t m_extraLines = 0;       // +0x30  more lines than the text of the id has
    bool m_pausesGame = false;      // +0x34  counts in gameLoop::m_nPendingUpdates while the dialog is shown
    int32_t m_icon = 0;             // +0x38
    int32_t m_inputMode = 0;        // +0x3C  which buttons it listens to, see hudDialog::UpdateButtons
};

/** A request with its texts. 0x480 bytes in the original. */
struct dialogPage : dialogRequest {
    char m_text[0x400];             // +0x040
    char m_title[0x20];             // +0x440
    char m_description[0x20];       // +0x460  empty

    dialogPage() {}
    /** Without `text` the localized text of the dialog id is used. @ 0x822EC5C0 */
    dialogPage(const dialogRequest& request, const char* text);
};

/** rage::atSingleton<dialogManager>, object at *0x8271A33C  [vtable @ 0x8205B0D0, sink @ 0x8205B0DC] */
class dialogManager : public rage::datBase, public msgMsgSink {
public:
    static constexpr int kMaxPages = 32;
    static constexpr int kMaxTypes = 12;
    static constexpr int kMaxDialogId = 210;

    dialogManager();                                            // @ 0x822EC7F8
    ~dialogManager() override {}                                // [0] @ 0x822EC900; second base @ 0x822ED740

    /**
     * Adds a dialog, unless one with the same type and id waits already. With `compare` the
     * type is shown from now on, and m_bIsMoreImportant tells whether it goes before all others.
     */
    void Add(const dialogRequest& request, bool compare, const char* text);     // @ 0x822ECBE0
    /** Switches the game to the dialog state. */
    void EnterDialogState();                                    // @ 0x822ECB90
    /** Lets dialogs of this type be shown. */
    void EnableType(int type);                                  // @ 0x822ECCE8
    void DisableType(int type);                                 // @ 0x822ECFE0
    /**
     * Copies the most important dialog of a type and a controller. DIALOG_TYPE_ANY stands for the
     * enabled types. The dialog stays in the list.
     */
    bool Find(dialogPage& page, int type, int controller);      // @ 0x822ECD68
    /** Drops a dialog, and disables the type when it was the last one. */
    void Remove(int type, int dialogId);                        // @ 0x822ECED0
    bool Contains(int type, int dialogId) const;                // @ 0x822ED070

    void CloseForJoin();                                        // @ 0x822ED328
    void CloseOnlineDialogs(int controller);                    // @ 0x822ED458
    void Close(int type, int dialogId);                         // @ 0x822ED638

    void Process(const pongMessage* message) override;        // sink [1] @ 0x822ED0C8

    /** Waiting dialogs, in the order they were added. */
    struct PageList {
        dialogPage m_pages[kMaxPages];  // +0x0000
        int32_t m_count = 0;            // +0x9000

        void RemoveAt(int index);                               // @ 0x822ED748
    };

    // the sink base is at +0x04
    bool m_bIsMoreImportant = false;    // +0x0008
    int32_t m_answer = 0;               // +0x000C  how the last dialog was left: 1 = next, 3 = previous
    int32_t m_controller;               // +0x0010
    int32_t m_reservedAfterController = 0;  // +0x0014  only cleared, purpose unknown
    int32_t m_lineCounts[kMaxDialogId]; // +0x0018  by dialog id, see LoadDialogData
    PageList m_list;                    // +0x0360
    int32_t m_types[kMaxTypes + 1];     // +0x9364  the enabled types
    int32_t m_typeCount = 0;            // +0x9398

private:
    bool IsTypeEnabled(int type) const;     // inlined
};

extern dialogManager* g_pDialogManager;     // @ 0x8271A33C

/** Reads how many lines each dialog has. @ 0x822EC960 */
void LoadDialogData(dialogManager* dialogs);
