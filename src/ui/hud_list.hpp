/**
 * hud_list.hpp — table of texts that can be scrolled
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "hud.hpp"

/** One line of the table, 0xCC bytes. */
struct hudListLine {
    enum { kColumns = 3 };

    struct Column {
        Column() : m_type(0) { m_text[0] = '\0'; }     // @ 0x82304E48

        char m_text[0x40];          // +0x00
        int32_t m_type;             // +0x40  for the movie; how it draws the text
    };
    Column m_columns[kColumns];     // +0x00
};

/**
 * What a hudList shows. The class is abstract in the original and its name is
 * not known.  [vtable @ 0x82041614]
 */
class hudListSource {
public:
    virtual int GetLineCount() = 0;                                                     // [0]
    /** Writes `count` lines from `firstLine` on. */
    virtual void GetLines(int gamer, int firstLine, hudListLine* lines, int count) = 0; // [1]
    /** Seconds until a button that is held down scrolls again. */
    virtual float GetFirstRepeatDelay() = 0;                                            // [2]
    virtual float GetShortestRepeatDelay() = 0;                                         // [3]
    /** Seconds that the delay gets shorter in each second. */
    virtual float GetRepeatAcceleration() = 0;                                          // [4]
};

/** [vtables @ 0x8205DFFC, 0x8205E024] 0x10BC bytes. The front end has one for the statistics. */
class hudList : public hudFlashBase {
public:
    enum { kMaxLines = 20 };

    hudList();                      //     @ 0x82304E58
    ~hudList() override;            // [0] @ 0x82304F90 (body 0x82304FE0)
    void Update() override;         // [2] @ 0x82305258
    void OnEnter() override;        // [5] @ 0x82305050

    /** Fills the lines of the movie. Nothing happens once the movie is closing. @ 0x82305390 */
    void SetLines(const char* title, hudListSource* source, int firstLine, int gamer);

    hudListLine m_lines[kMaxLines];     // +0x0060
    char m_previousText[0x20];          // +0x1050
    char m_nextText[0x20];              // +0x1070
    char m_backText[0x20];              // +0x1090
    int32_t m_visibleLines;             // +0x10B0  as the movie says
    bool m_bCloseRequested;             // +0x10B4  the owner sets it
    bool m_bClosing;                    // +0x10B5
    bool m_bClosed;                     // +0x10B6  the movie has finished
    bool m_bLoadTexts;                  // +0x10B7  the texts of the buttons are not set yet
    bool m_bCanScrollUp;                // +0x10B8
    bool m_bCanScrollDown;              // +0x10B9
};
