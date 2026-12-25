/**
 * spectator_hud.hpp — which hints a spectator sees on the match screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * tune/net/Spectator.HudItemPages describes pages. A page says for each of the
 * six elements whether it is shown and with what text. The match screen fills
 * g_spectatorHudElements with the functions that show and hide the elements.
 */
#pragma once

#include <cstdint>

#include "rage/data/dat_base.hpp"

namespace rage {
class fiAsciiTokenizer;
}
struct fiStreamBuf;

/** Something on the screen that can be shown or hidden. */
struct SpectatorHudElement {
    int32_t m_id;                                       // +0x00
    const char* m_name;                                 // +0x04
    bool m_isButton;                                    // +0x08  not read; named by its values: false for the logo only
    void* m_pShowObject;                                // +0x0C
    void (*m_pShow)(void* object, const char* text);    // +0x10
    void* m_pHideObject;                                // +0x14
    void (*m_pHide)(void* object);                      // +0x18

    void Show(const char* text) const {
        if (m_pShow != nullptr) {
            m_pShow(m_pShowObject, text);
        }
    }
    void Hide() const {
        if (m_pHide != nullptr) {
            m_pHide(m_pHideObject);
        }
    }
};
enum { kSpectatorHudElementCount = 6 };
extern SpectatorHudElement g_spectatorHudElements[kSpectatorHudElementCount];   // @ 0x825D0820

/** State of one element, "HudItem" in the file. [vtable @ 0x8205FCB8], 0x0C bytes */
class SpectatorHudItem : public rage::datBase {
public:
    SpectatorHudItem() { SpectatorHudItem::Reset(); }

    virtual void Reset();                               // [1] @ 0x82311448
    /** Shows or hides the element. */
    virtual void Apply() const;                         // [2] @ 0x82311460
    /** Reads what follows a name. False if the name is unknown, which is logged unless `isQuiet`. */
    virtual bool Parse(const char* token, int tokenSize, rage::fiAsciiTokenizer* tokenizer, int isQuiet);   // [3] @ 0x823114F8
    virtual void Save(rage::fiAsciiTokenizer* tokenizer) const;     // [4] @ 0x82311610
    virtual int GetType() const { return 0; }           // [5] @ 0x8210CAF8, shared code

    /** Reads the block in braces. @ 0x823116A8 */
    void Load(rage::fiAsciiTokenizer* tokenizer);

    /** Position in g_spectatorHudElements, -1 if there is none with this name. @ 0x823113E0 */
    static int FindElement(const char* name);

    int32_t m_element;                                  // +0x04
    bool m_bIsVisible;                                  // +0x08
    uint8_t m_padding[3];                               // +0x09  padding
};

/** An element with a text, "HudItemWithText" in the file. [vtable @ 0x8205FCD8], 0x8C bytes */
class SpectatorHudItemWithText : public SpectatorHudItem {
public:
    enum { kTextSize = 0x40 };

    SpectatorHudItemWithText() { m_stringId[0] = '\0'; }

    void Reset() override;                              // [1] @ 0x823117E8
    void Apply() const override;                        // [2] @ 0x82311800
    bool Parse(const char* token, int tokenSize, rage::fiAsciiTokenizer* tokenizer, int isQuiet) override;  // [3] @ 0x82311898
    void Save(rage::fiAsciiTokenizer* tokenizer) const override;    // [4] @ 0x82311938
    int GetType() const override { return 1; }          // [5] @ 0x8210CBD0, shared code

    char m_stringId[kTextSize];                         // +0x0C
    char m_text[kTextSize];                             // +0x4C  in the current language
};

/** [vtable @ 0x8205FCF8], 0x20 bytes */
class SpectatorHudItemPage : public rage::datBase {
public:
    SpectatorHudItemPage() = default;
    ~SpectatorHudItemPage() override;                   // [0] @ 0x82311988 (body 0x823119D8)

    /** Reads the items in braces. @ 0x82311A48 */
    void Load(rage::fiAsciiTokenizer* tokenizer);
    /** Elements without an item are hidden. @ 0x82311D28 */
    void Apply() const;

    SpectatorHudItem* m_pItems[kSpectatorHudElementCount] = {};     // +0x04  owned, by element
    int32_t m_id = -1;                                  // +0x1C  a SpectatorHudPage
};

enum SpectatorHudPage {
    SPECTATOR_PAGE_DEFAULT_EXHIBITION,
    SPECTATOR_PAGE_DEFAULT_TOURNAMENT,
    SPECTATOR_PAGE_SCORE_CARDS_SHOWN,
    SPECTATOR_PAGE_SCORE_CARDS_SHOWN_CAN_SPECTATE,
    SPECTATOR_PAGE_PAUSED,
    SPECTATOR_PAGE_REPLAY_EMOTE,
    SPECTATOR_PAGE_XBOX_360_HUD_SHOWN,
    SPECTATOR_PAGE_SYNCING,
    SPECTATOR_PAGE_POST_GAME,
    SPECTATOR_PAGE_POST_EXHIBITION,
    SPECTATOR_PAGE_POST_TOURNAMENT,
    SPECTATOR_PAGE_POST_TOURNAMENT_CAN_SPECTATE,
    PLAYER_PAGE_POST_TOURNAMENT,
    PLAYER_PAGE_POST_TOURNAMENT_CAN_SPECTATE,
    SPECTATOR_PAGE_COUNT
};

/** The pages, and a stack of the ones to show. [vtable @ 0x8205FCAC], 0x68 bytes */
class SpectatorHudItemPageMgr : public rage::datBase {
public:
    enum { kStackSize = 10 };

    SpectatorHudItemPageMgr() : m_depth(0) {}
    ~SpectatorHudItemPageMgr() override;                // [0] @ 0x82311DB0 (body 0x82311E00)

    void Load();                                        //     @ 0x82311E70
    /** Shows a page, unless it is the current one. @ 0x823121D8 */
    void Push(int page);
    /** Shows the current page, or nothing if there is none. @ 0x82312250 */
    void Apply();

    const SpectatorHudItemPage* m_pStack[kStackSize];   // +0x04
    int32_t m_depth;                                    // +0x2C
    SpectatorHudItemPage* m_pPages[SPECTATOR_PAGE_COUNT] = {};      // +0x30  owned

private:
    /** Opens the file for reading, or makes it if there is none. @ 0x82312120 */
    static fiStreamBuf* OpenFile();
};
