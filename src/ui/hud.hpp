/**
 * hud.hpp — HUD and Flash-based UI class declarations
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * 27 classes covering the full in-game HUD system built on top of the
 * Scaleform/Flash integration layer (hudFlashBase).
 *
 * Hierarchy (all HUD classes ultimately inherit from hudFlashBase):
 *
 *   hudFlashBase             — base class for all Flash-driven HUD screens.
 *     hudBoot                — boot-sequence logo / network initialisation HUD
 *     hudCharView            — character selection view
 *     hudController          — controller overlay / prompt display
 *     hudCredits             — credits roll screen
 *     hudDialog              — generic modal dialog box
 *     hudFrontEnd            — main front-end / menu shell
 *     hudHUD                 — in-game HUD (score, stamina, etc.)
 *     hudLeaderboard         — online leaderboard screen
 *     hudLegals              — legal / age-rating screen
 *     hudList                — generic scrolling list screen
 *     hudLoadingScreen       — loading/transition screen
 *       ::interactiveStats   — nested: stats panel on loading screen
 *       ::interactiveTips    — nested: tips panel on loading screen
 *       ::interactiveUnlocks — nested: unlockables panel on loading screen
 *     hudLogosScreen         — publisher logo screen
 *     hudPause               — pause menu
 *     hudShell               — outer shell / system popup layer
 *     hudTrainingHUD         — in-game training HUD
 *     hudTrainingLoadScreen  — training-mode loading screen
 *     hudTrainingPopUp       — training tip pop-up panel
 *     hudUnlocks             — unlockable content screen
 *
 *   SpectatorHudItem         — single spectator-mode HUD element
 *   SpectatorHudItemPage     — page of spectator HUD elements
 *   SpectatorHudItemPageMgr  — manager for spectator HUD pages
 *   SpectatorHudItemWithText — spectator HUD element that carries a text label
 *
 *   uiList                   — generic UI list control (independent base)
 *
 * Virtual slots of every screen (checked against the vtables in the image):
 *   0 destructor, 1 AdvanceOneFrame, 2 Update, 3 Advance, 4 RestartMovie,
 *   5 OnEnter, 6 Draw, 7 PrepareQueuedDraw. Slot 8 and up exist only on the
 *   loading screens.
 *
 * Sources: rtti_vtable_map | vtable_layout_map | offset_cluster_map
 *          | structured_pass5_final recomp (recomp.14–16.cpp)
 *          | orig/pseudocode/ | pong_states.cpp cross-reference
 */
#pragma once

#include "../game/data/xml_tree.hpp"
#include "../game/dialog/dialog_manager.hpp"
#include <stdint.h>

#include "localized_text.hpp"
#include "rage/swf.hpp"
#include "rage/swf_definitions.hpp"

/** Reference-counted object: virtual destructor, count at +0x06. */
struct datRefCounted;

struct creditsData;       // game/match/pong_ui_data.hpp
struct creditsSettings;   // game/match/pong_ui_data.hpp


// ─────────────────────────────────────────────────────────────────────────────
// hudRenderable — interface for anything the draw buckets can hold
//   RTTI name pongRenderable; vtable 0x82032404 (slot 0 pure, slot 1 empty).
// ─────────────────────────────────────────────────────────────────────────────
class hudRenderable {
public:
    virtual void Draw(int pass) = 0;    // [0] called with 0 at every known site
    virtual void PrepareDraw() {}       // [1] called when added to a draw bucket
};

// ─────────────────────────────────────────────────────────────────────────────
// FlashMovieInfo — how a screen wants its movie loaded (0x20 bytes)
// Allocated by each screen's constructor and freed by its destructor.
// ─────────────────────────────────────────────────────────────────────────────
struct FlashMovieInfo {
    char* m_pName = nullptr;        // +0x00  movie file name without extension
    uint16_t m_nameLength = 0;      // +0x04
    uint16_t m_nameCapacity = 0;    // +0x06
    int32_t m_instanceCount;        // +0x08  pool sizes, see rage::swfCONTEXT
    int32_t m_eventCount;           // +0x0C
    int32_t m_symbolCount;          // +0x10
    int32_t m_objectCount;          // +0x14
    int32_t m_stringBytes;          // +0x18
    uint8_t m_unk1C;                // +0x1C  copied to a global (0x8260660D) while the file loads

    FlashMovieInfo(const char* name, int32_t poolCount, int32_t stringBytes);
    ~FlashMovieInfo();

    void SetName(const char* name);                     // @ 0x8224D370
    void AppendName(const char* text, int length);      // @ 0x8223A8D0
    const char* GetName() const { return m_nameLength != 0 ? m_pName : ""; }
};

// ─────────────────────────────────────────────────────────────────────────────
// hudFlashBase — base class for every Flash-driven HUD screen
//   Primary vtable:   0x8205AF7C (bases rage::datBase and pongRenderable)
//   Secondary vtable: 0x8205AFA4 (pongRenderable part, at +0x04)
//
// Owns a loaded movie file and a running instance of it (the flash context).
// Implementation: hud_flash_base.cpp.
// ─────────────────────────────────────────────────────────────────────────────
class hudFlashBase {
public:
    hudFlashBase();                         //     @ 0x822EAC88
    virtual ~hudFlashBase();                // [0] @ 0x822EAD38 (body 0x822EAD88)
    virtual void AdvanceOneFrame();         // [1] @ 0x822EAFC8  advance by one movie frame
    virtual void Update();                  // [2] @ 0x8231EFD0  advance by 1/60 second
    virtual void Advance(float seconds);    // [3] @ 0x822EB058
    virtual void RestartMovie();            // [4] @ 0x822EB0E8
    virtual void OnEnter() {}               // [5] empty in the base; screens reset their variables here
    virtual void Draw();                    // [6] @ 0x822EB148  queue or draw this screen
    virtual void PrepareQueuedDraw() {}     // [7] empty in the base; called just before queueing

    // Loads the movie named by m_pMovieInfo and creates its context.
    // resourceVersion goes to the resource loader; every caller passes the
    // screen's number from versions.xml plus 50. Callers also pass a second
    // number (0xCA credits, 0xCC dialog, 0xD7 legals) that is never read.
    void Load(int resourceVersion);         // @ 0x822EADF8

    // While the render thread runs, movies are shared with it and may only be
    // touched under one semaphore. LockFlash returns true when it took the
    // semaphore; only then may the caller release it.
    bool LockFlash();                       // @ 0x822EB2A8
    void UnlockFlash();                     // @ 0x822EB320
    rage::swfCONTEXT* GetFlashContext();    // @ 0x822EB1E8

    // Writes the state of 14 buttons of each controller to the "controllers"
    // array of the movie. @ 0x822EBF88
    void UpdateControllers();

    // Lets the movie read the "controllers" array instead of the real buttons. @ 0x822EBF20
    void EnableControllers();

    // Shows, changes or hides the picture of the controller as the movie wants. @ 0x822EBD20
    void UpdateControllerScreen();

    // Element of an array that a movie variable holds. @ 0x822EBC10, 0x822EBC98
    void GetElement(const rage::swfVALUE& array, int index, rage::swfVALUE& value);
    void SetElement(const rage::swfVALUE& array, int index, const rage::swfVALUE& value);

    // The pongRenderable part at +0x04. Its Draw is the real movie drawing
    // routine at 0x822EB380 (2,192 bytes, not lifted).
    class Renderable : public hudRenderable {
    public:
        void Draw(int pass) override;       // @ 0x822EB380
    };

    Renderable m_renderable;                // +0x04
    float m_unk08;                          // +0x08  0.0; screens set 1.0, 4.0 or 8.0
    uint32_t m_unk0C;                       // +0x0C  0
    int32_t m_unk10;                        // +0x10  -1
    uint8_t m_unk14[2];                     // +0x14
    uint32_t m_unk18[2];                    // +0x18
    uint32_t m_unk20[2];                    // +0x20
    uint32_t m_unk28[2];                    // +0x28
    uint32_t m_unk30[2];                    // +0x30
    datRefCounted* m_pUnk38;                // +0x38  reference released by the destructor
    datRefCounted* m_pUnk3C;                // +0x3C  reference released by the destructor
    FlashMovieInfo* m_pMovieInfo;           // +0x40  owned by the derived screen
    uint8_t m_unk44;                        // +0x44
    float m_unk48;                          // +0x48  1.0
    float m_unk4C;                          // +0x4C  1.4
    float m_unk50;                          // +0x50  0.0; hudDialog sets 200.0
    uint8_t m_bUpdateControllers;           // +0x54
    uint8_t m_bReportButtons;               // +0x55  1; without it UpdateControllers sends "up" for all
    uint8_t m_unk56[2];                     // +0x56
    rage::swfFILE* m_pMovieFile;            // +0x58
    rage::swfCONTEXT* m_pFlashContext;      // +0x5C
};


// ─────────────────────────────────────────────────────────────────────────────
// hudBoot — boot-sequence HUD  [2 vtables: 0x8205E444 / 0x8205E46C]
//
// Shows the legal text while the game boots. The screen object also carries two
// events that boot code outside this class uses.
// ─────────────────────────────────────────────────────────────────────────────
class hudBoot : public hudFlashBase {
public:
    ~hudBoot() override;            // [0] @ 0x82306988 (body 0x823069D8)
    void OnEnter() override;        // [5] @ 0x82306A50

    uint8_t m_unk60;                // +0x60  cleared by OnEnter
    void* m_hEvent1;                // +0x64  manual-reset event, created unset
    void* m_hEvent2;                // +0x68  same
    void* m_pUnk6C;                 // +0x6C  cleared by the destructor, not freed
    char m_legalText[1024];         // +0x70  localized "stxt_legals"
};

// ─────────────────────────────────────────────────────────────────────────────
// hudCharView — character selection view  [2 vtables]
// ─────────────────────────────────────────────────────────────────────────────
class hudCharView : public hudFlashBase {
public:
    virtual ~hudCharView();        // [0] @ 0x82320B20
    virtual void Update();        // [2] @ 0x82320D68  size 0x90 — per-frame tick: fsel/scalar advance loop driving hudFlashBase_AC28
    virtual void OnEnter();        // [5] @ 0x82320BE0
};


// ─────────────────────────────────────────────────────────────────────────────
// hudController — picture of a controller with the use of every button
//   [vtables 0x82062334 / 0x8206235C], 0x460 bytes. See hud_controller.cpp.
// ─────────────────────────────────────────────────────────────────────────────
class hudController : public hudFlashBase {
public:
    enum { kLabelCount = 16, kLabelSize = 0x40 };

    hudController();                //     @ 0x8231ED70
    ~hudController() override;      // [0] @ 0x8231EE68 (body 0x8231EEB8)
    void OnEnter() override;        // [5] @ 0x8231EF28

    /** Shows a page of button uses at a place of the screen. @ 0x8231EFF0 */
    void Show(int page, int x, int y, int scale);
    /** Hides the picture. Expanded inline in the original. */
    void Hide();
    /** @ 0x8231F0F0 */
    void SetPage(int page);
    /** Whether anything of it can be seen, also while it fades out. Expanded inline in the original. */
    bool IsShown();

    char m_labels[kLabelCount][kLabelSize];     // +0x60  localized "ctrl_%d_label_%d"
};


// ─────────────────────────────────────────────────────────────────────────────
// hudCredits — credits roll screen  [2 vtables]
// ─────────────────────────────────────────────────────────────────────────────
class hudCredits : public hudFlashBase {
public:
    hudCredits();                   //     @ 0x8231F4C0
    ~hudCredits() override;         // [0] @ 0x8231F630 (body 0x8231F680)
    void Update() override;         // [2] @ 0x823202D0  scroll and fill the cells (1,452 bytes, not lifted)
    void OnEnter() override;        // [5] @ 0x82320138
    void Draw() override;           // [6] @ 0x82320880

    void HandleInput();             //     @ 0x82320890  back buttons and scroll speed
    void LoadCreditsData();         //     @ 0x8231F728  reads the credits XML (604 bytes, not lifted)

    XmlTree m_tree60;               // +0x60
    XmlTree m_tree70;               // +0x70
    creditsData** m_ppEntries;      // +0x80
    uint16_t m_entryCount;          // +0x84
    uint16_t m_entryCapacity;       // +0x86
    uint32_t m_unk88;               // +0x88
    void* m_pUnk8C;                 // +0x8C  freed when m_unk92 is non-zero
    uint16_t m_unk90;               // +0x90
    uint16_t m_unk92;               // +0x92
    creditsSettings* m_pSettings;   // +0x94
    uint8_t m_bLeaveRequested;      // +0x98  a button asked to leave the credits
    uint8_t m_unk99;                // +0x99
    uint8_t m_bFirstEnter;          // +0x9A  set up the fixed variables once
    uint8_t m_bShowBackPrompt;      // +0x9B
    uint8_t m_unk9C;                // +0x9C
    int32_t m_cellCount;            // +0xA0  the movie's NUM_CELLS
    float m_offset;                 // +0xA4  starts at creditsSettings::m_initialOffset
    float m_speed;                  // +0xA8  starts at creditsSettings::m_initialSpeed
    float m_unkAC;                  // +0xAC
    uint32_t m_unkB0[3];            // +0xB0
    char m_backText[32];            // +0xBC  localized "stxt_back"
};


// ─────────────────────────────────────────────────────────────────────────────
// hudDialog — generic modal dialog box  [2 vtables]
// ─────────────────────────────────────────────────────────────────────────────
class hudDialog : public hudFlashBase {
public:
    hudDialog();                    //     @ 0x82321620
    ~hudDialog() override;          // [0] @ 0x82321798 (body 0x823217E8)
    void Update() override;         // [2] @ 0x82322090  input and buttons (572 bytes, not lifted)
    void OnEnter() override;        // [5] @ 0x82321858

    // Returns true once the movie reports "iDone" and no further dialog is
    // waiting. When another one is waiting it is entered instead.
    bool PollFinished();            //     @ 0x82322470

    uint8_t m_unk60;                // +0x60
    uint8_t m_bActive;              // +0x61  cleared by OnEnter; PollFinished asks the movie only when set
    dialogPage m_page;              // +0x64  what to show, filled in from the dialog manager

private:
    void SendRequestToMovie();      //     @ 0x82321A20  not lifted
};


// ─────────────────────────────────────────────────────────────────────────────
// hudFrontEnd — main front-end / menu shell  [2 vtables]
// ─────────────────────────────────────────────────────────────────────────────
class hudFrontEnd : public hudFlashBase {
public:
    ~hudFrontEnd() override;        // [0] @ 0x823233C8
    void Update() override;         // [2] @ 0x823240A0  menu state machine (1,604 bytes, not lifted)

    uint8_t m_unk60[0x124 - 0x60];  // +0x60  not identified
    void* m_pArray124;              // +0x124 freed when its capacity is non-zero
    uint16_t m_array124Count;       // +0x128
    uint16_t m_array124Capacity;    // +0x12A
    void* m_pArray12C;              // +0x12C freed when its capacity is non-zero
    uint16_t m_array12CCount;       // +0x130
    uint16_t m_array12CCapacity;    // +0x132
};


// ─────────────────────────────────────────────────────────────────────────────
// hudHUD — in-game HUD (score, stamina, spin meters, etc.)  [3 vtables]
// ─────────────────────────────────────────────────────────────────────────────
class hudHUD : public hudFlashBase {
public:
    virtual ~hudHUD();             // [0] @ 0x822EDE90
    virtual void OnEnter();        // [5] @ 0x822EF778
    virtual void Draw();           // [6] @ 0x822F0030
};


// ─────────────────────────────────────────────────────────────────────────────
// hudLeaderboard — online leaderboard screen  [2 vtables]
// ─────────────────────────────────────────────────────────────────────────────
class hudLeaderboard : public hudFlashBase {
public:
    virtual ~hudLeaderboard();     // [0] @ 0x8232A808
    virtual void Update();        // [2] @ 0x8232BC50  size 0x128 — leaderboard scroll/query update (296 bytes)
    virtual void OnEnter();        // [5] @ 0x8232BA78
};


// ─────────────────────────────────────────────────────────────────────────────
// hudLegals — legal / age-rating screen  [2 vtables]
// ─────────────────────────────────────────────────────────────────────────────
class hudLegals : public hudFlashBase {
public:
    hudLegals();                    //     @ 0x82309358
    ~hudLegals() override;          // [0] @ 0x82309448 (body 0x82309498)
    void OnEnter() override;        // [5] @ 0x82309580

    void LoadMovie();               //     @ 0x82309510

    char m_presentsText[0x40];      // +0x60  localized "stxt_rockstar_presents"
    char m_productionText[0x40];    // +0xA0  localized "stxt_san_diego_production"
    uint8_t m_unkE0;                // +0xE0  cleared by OnEnter
    void* m_hEvent1;                // +0xE4  manual-reset event, created unset
    void* m_hEvent2;                // +0xE8  same
    rage::swfCONTEXT* m_pContextCopy;   // +0xEC  same pointer as m_pFlashContext
};


// ─────────────────────────────────────────────────────────────────────────────
// hudList — generic scrolling list screen  [2 vtables]
// ─────────────────────────────────────────────────────────────────────────────
class hudList : public hudFlashBase {
public:
    virtual ~hudList();            // [0] @ 0x82304F90
    virtual void Update();        // [2] @ 0x82305258  size 0x138 — list navigation + selection update (312 bytes)
    virtual void OnEnter();        // [5] @ 0x82305050
};


// ─────────────────────────────────────────────────────────────────────────────
// hudLoadingScreen — loading/transition screen  [2 vtables]
//
// Owns three optional interactive panels (interactiveStats / interactiveTips /
// interactiveUnlocks) that can be shown while content streams in.
// ─────────────────────────────────────────────────────────────────────────────
class hudLoadingScreen : public hudFlashBase {
public:
    // The interactive panels are only known by their destructor slot here.
    struct Panel {
        virtual ~Panel();
        uint32_t m_unk04[4];       // +0x04
        uint8_t m_unk14;           // +0x14  set by slot 13
    };

    ~hudLoadingScreen() override;  // [0]  @ 0x8231E6E0 (body 0x8231B438)
    void Update() override;        // [2]  @ 0x8231C748  (624 bytes, not lifted)
    void OnEnter() override;       // [5]  @ 0x8231B6C8  not lifted
    void Draw() override;          // [6]  @ 0x8231C9B8  not lifted
    virtual void vfn_8() {}        // [8]  empty
    virtual void vfn_9();          // [9]  @ 0x8231B5B0  (280 bytes, not lifted)
    virtual void vfn_10();         // [10] @ 0x8231CA20  (52 bytes, not lifted)
    virtual void OnLoadComplete(); // [11] @ 0x8231CC58
    virtual bool IsFinished();     // [12] @ 0x8231CD20
    virtual void vfn_13();         // [13] @ 0x8231CD40
    virtual uint8_t vfn_14();      // [14] @ 0x8231B2B8

    int32_t m_activePanel;         // +0x60   index into m_pPanels
    Panel* m_pPanels[3];           // +0x64
    uint8_t m_unk70[4];            // +0x70
    void* m_hHandle1;              // +0x74   closed by OnLoadComplete
    void* m_hHandle2;              // +0x78   closed by OnLoadComplete
    uint8_t m_unk7C[0x5BD - 0x7C]; // +0x7C
    char m_loadingText[0x40];      // +0x5BD  localized "stxt_load_complete"
    uint8_t m_unk5FD[0x1000 - 0x5FD]; // +0x5FD
    void* m_pUnk1000;              // +0x1000 heap block, freed when its capacity is non-zero
    uint16_t m_unk1004;            // +0x1004
    uint16_t m_unk1006;            // +0x1006 capacity of m_pUnk1000
    uint8_t m_unk1008;             // +0x1008
    uint8_t m_unk1009;             // +0x1009 returned by slot 14
    uint8_t m_unk100A[0x1014 - 0x100A]; // +0x100A
    int32_t m_phase;               // +0x1014 finished at 3

    // ── Nested interactive panels shown during loading ──────────────────────

    // interactiveStats — statistics panel  [vtable @ 0x82062218]
    class interactiveStats {
    public:
        virtual void vfn_2();      // [2] @ 0x8231E530
        virtual void vfn_3();      // [3] @ 0x8231E570
        virtual void vfn_4();      // [4] @ 0x8231E5E8
        virtual void vfn_5();      // [5] @ 0x8231E618
        virtual void vfn_6();      // [6] @ 0x8231E6B0
        virtual void vfn_7();      // [7] @ 0x8231E6C8
    };

    // interactiveTips — tips carousel panel  [vtable @ 0x820621C8]
    class interactiveTips {
    public:
        virtual void ScalarDtor(); // [1] @ 0x8239CA28
        virtual void vfn_2();      // [2] @ 0x8231DF60
        virtual void vfn_3();      // [3] @ 0x8231DFF8
        virtual void vfn_4();      // [4] @ 0x8231E010
        virtual void vfn_5();      // [5] @ 0x8231E028
        virtual void vfn_7();      // [7] @ 0x8231E080
    };

    // interactiveUnlocks — unlocks reveal panel  [vtable @ 0x820621F0]
    class interactiveUnlocks {
    public:
        virtual void vfn_2();      // [2] @ 0x8231E2D0
        virtual void vfn_3();      // [3] @ 0x8231E378
        virtual void vfn_4();      // [4] @ 0x8231E440
        virtual void vfn_5();      // [5] @ 0x8231E470
        virtual void vfn_6();      // [6] @ 0x8231E480
        virtual void vfn_7();      // [7] @ 0x8231E498
    };
};


// ─────────────────────────────────────────────────────────────────────────────
// hudLogosScreen — publisher logo splash screen  [2 vtables]
// ─────────────────────────────────────────────────────────────────────────────
class hudLogosScreen : public hudFlashBase {
public:
    ~hudLogosScreen() override {}  // [0] @ 0x82317E50
};


// ─────────────────────────────────────────────────────────────────────────────
// hudPause — pause menu  [2 vtables]
// ─────────────────────────────────────────────────────────────────────────────
class hudPause : public hudFlashBase {
public:
    ~hudPause() override;           // [0] @ 0x82312C68 (body 0x82312CB8)
    void Update() override;         // [2] @ 0x823132F0  menu input (1,020 bytes, not lifted)
    void OnEnter() override;        // [5] @ 0x82312D28
    void Draw() override;           // [6] @ 0x82314018

    uint8_t m_unk60[3];             // +0x60
    uint8_t m_bVisible;             // +0x63  nothing is drawn while clear
};


// ─────────────────────────────────────────────────────────────────────────────
// hudShell — small messages on top of every screen, "saving" for example
//   [vtables 0x820609A8 / 0x820609D0], 0xE4 bytes. See hud_shell.cpp.
// ─────────────────────────────────────────────────────────────────────────────
class hudShell : public hudFlashBase {
public:
    enum { kStatusSize = 0x80 };

    hudShell();                     //     @ 0x82316778
    ~hudShell() override;           // [0] @ 0x82316880 (body 0x823168D0)
    void Update() override;         // [2] @ 0x82316A20
    void OnEnter() override;        // [5] @ 0x82316940

    /**
     * Plays an animation of the movie. The light of `player` is switched on and those of the others
     * off, unless it is negative. The text stays when `stringId` is null. @ 0x82316AC8
     */
    void SetStatus(int player, int animation, const char* stringId);

    bool m_bAnimating;              // +0x60  the movie's ANIM_CURRENT is not -1
    bool m_unk61;                   // +0x61  true; without it OnEnter does nothing
    char m_statusText[kStatusSize]; // +0x62
};


// ─────────────────────────────────────────────────────────────────────────────
// hudTrainingHUD — in-game training overlay  [3 vtables]
// ─────────────────────────────────────────────────────────────────────────────
class hudTrainingHUD : public hudFlashBase {
public:
    ~hudTrainingHUD() override;     // [0] @ 0x822FA110
    void Update() override;         // [2] @ 0x822FA340  not lifted
    void OnEnter() override;        // [5] @ 0x822FA1B0  not lifted

    // Message sink of the class (secondary base at +0x60). The original
    // receives a pointer to that base and subtracts 0x60 itself.
    void OnEvent(const uint16_t* message);          // @ 0x822FA518

    // Shows the serve meter with the active player's current spin, or takes it
    // away after hideDelay seconds (at once when hideDelay is not positive).
    void ShowServeMeter(float hideDelay, bool show); // @ 0x822FA950

    uint8_t m_unk60[0xCC - 0x60];   // +0x60  not identified
    float m_serveMeterTimer;        // +0xCC
};


// ─────────────────────────────────────────────────────────────────────────────
// hudTrainingLoadScreen — training-mode loading screen, derives from
//   hudLoadingScreen (RTTI)  [2 vtables]
// ─────────────────────────────────────────────────────────────────────────────
class hudTrainingLoadScreen : public hudLoadingScreen {
public:
    void Update() override;         // [2]  @ 0x8231E990  (76 bytes, not lifted)
    void OnEnter() override;        // [5]  @ 0x8231E730  not lifted
    void vfn_9() override;          // [9]  @ 0x8231ECA8  (196 bytes, not lifted)
    void vfn_10() override;         // [10] @ 0x8231EA20  (148 bytes, not lifted)
    void OnLoadComplete() override; // [11] @ 0x8231EBB0  (136 bytes, not lifted)
    bool IsFinished() override;     // [12] @ 0x8231EC38  (112 bytes, not lifted)
};


// ─────────────────────────────────────────────────────────────────────────────
// hudTrainingPopUp — training tip pop-up panel  [2 vtables]
// Confirmed method: Restart (from debug string)
// ─────────────────────────────────────────────────────────────────────────────
class hudTrainingPopUp : public hudFlashBase {
public:
    virtual ~hudTrainingPopUp();   // [0] @ 0x82318540
    virtual void Update();        // [2] @ 0x82318B80  size 0x2A8 — training-tip tick: walks 140-byte tip table, toggles flags on pages (680 bytes)
    virtual void OnEnter();        // [5] @ 0x823185B0

    void Restart();                // non-virtual; confirmed from debug string
};


// ─────────────────────────────────────────────────────────────────────────────
// hudUnlocks — what has been unlocked for each character
//   [vtables 0x82060924 / 0x8206094C], 0x578 bytes. See hud_unlocks.cpp.
// ─────────────────────────────────────────────────────────────────────────────
class hudUnlocks : public hudFlashBase {
public:
    enum { kTextSize = 0x40, kMethodTextSize = 0x200 };

    /** Text for the movie. Only the first 0x40 bytes are used. */
    struct NameText {
        char m_text[0x240];
    };

    hudUnlocks();                   //     @ 0x82315058
    ~hudUnlocks() override;         // [0] @ 0x82315180 (body 0x823151D0)
    void Update() override;         // [2] @ 0x82315440
    void OnEnter() override;        // [5] @ 0x82315250

    /** Makes room for the names of the characters. Expanded inline in the original. */
    void AllocateNames(int count);
    /** Sends the state of all items of all characters. @ 0x82315AE8 */
    void UpdateList();

    bool m_bCloseRequested;         // +0x60  the screen must go because the player joins another game
    bool m_bCloseSent;              // +0x61  the movie knows about it
    bool m_bDone;                   // +0x62  the movie has ended
    bool m_bFirstEnter;             // +0x63
    int32_t m_controller;           // +0x64
    int32_t m_character;            // +0x68  what the details were shown for last, STATE_CURRENT
    int32_t m_selection;            // +0x6C  the same, CURRENT_SELECTION
    char m_spinText[kTextSize];             // +0x70   localized texts
    char m_speedText[kTextSize];            // +0xB0
    char m_powerText[kTextSize];            // +0xF0
    char m_accuracyText[kTextSize];         // +0x130
    char m_unlockablesText[kTextSize];      // +0x170
    char m_backText[kTextSize];             // +0x1B0
    char m_nextPageText[kTextSize];         // +0x1F0
    char m_previousPageText[kTextSize];     // +0x230
    char m_unlockedText[kTextSize];         // +0x270
    char m_lockedText[kTextSize];           // +0x2B0
    char m_methodText[kMethodTextSize];     // +0x2F0  how the selected item is unlocked
    char m_nextItemText[kTextSize];         // +0x4F0
    char m_continueText[kTextSize];         // +0x530
    NameText* m_pNames;             // +0x570  one per character, not freed
    uint16_t m_nameCount;           // +0x574
    uint16_t m_nameCapacity;        // +0x576

private:
    /** Entries of a character's list. The entry 0 is the character. */
    enum Selection {
        SELECTION_CHARACTER = 0,
        SELECTION_FIRST_OUTFIT = 1,
        SELECTION_LAST_OUTFIT = 5,
        SELECTION_FIRST_LEVEL = 6,
        SELECTION_SECOND_LEVEL = 7,
    };
    enum ItemState { ITEM_LOCKED = 0, ITEM_UNLOCKED = 1, ITEM_NEW = 2 };

    /** Text for the selected item: that it is unlocked, or how to unlock it. @ 0x82315598 */
    void UpdateDetails(rage::swfCONTEXT* movie);
    void LoadTexts(rage::swfCONTEXT* movie);        // @ 0x82315F60
    /** Selects the character of the player, or lists the new items after a match. @ 0x82316220 */
    void SelectFirst();
    void SelectCharacter(int character);            // @ 0x82316600
    ItemState GetItemState(int group, const char* name) const;      // @ 0x82316688
};


// ─────────────────────────────────────────────────────────────────────────────
// SpectatorHudItem — single element in the spectator-mode overlay
//   Vtable: 0x8205FCB8
// ─────────────────────────────────────────────────────────────────────────────
class SpectatorHudItem {
public:
    virtual void ScalarDtor();     // [1] @ 0x82311448
    virtual void vfn_2();          // [2] @ 0x82311460  size 0x94  — Update (148 bytes)
    virtual void vfn_3();          // [3] @ 0x823114F8  size 0x114 — Draw / Render (276 bytes)
    virtual void vfn_4();          // [4] @ 0x82311610  size 0x94  — Resize / Layout (148 bytes)
};


// ─────────────────────────────────────────────────────────────────────────────
// SpectatorHudItemPage — a page (group) of SpectatorHudItem elements
//   Vtable: 0x8205FCF8
// ─────────────────────────────────────────────────────────────────────────────
class SpectatorHudItemPage {
    // No virtual overrides identified beyond the base destructor.
};


// ─────────────────────────────────────────────────────────────────────────────
// SpectatorHudItemPageMgr — manages all SpectatorHudItemPage instances
//   Vtable: 0x8205FCAC
// ─────────────────────────────────────────────────────────────────────────────
class SpectatorHudItemPageMgr {
public:
    virtual ~SpectatorHudItemPageMgr();  // [0] @ 0x82311DB0
};


// ─────────────────────────────────────────────────────────────────────────────
// SpectatorHudItemWithText — SpectatorHudItem variant that owns a text label
//   Vtable: 0x8205FCD8
// ─────────────────────────────────────────────────────────────────────────────
class SpectatorHudItemWithText : public SpectatorHudItem {
public:
    virtual void ScalarDtor();     // [1] @ 0x823117E8
    virtual void vfn_2();          // [2] @ 0x82311800  size 0x94 — SetVisible/flag toggle: writes (bool)flag to +24.[+85] (148 bytes)
    virtual void vfn_3();          // [3] @ 0x82311898  size 0x9C — Draw / text render (156 bytes)
    virtual void vfn_4();          // [4] @ 0x82311938  size 0x4C — page-refresh: rebuilds loading thread + tip walker (76 bytes)
};


// ─────────────────────────────────────────────────────────────────────────────
// uiList — generic UI list control (standalone, does not inherit hudFlashBase)
//   Vtable: 0x82041614
// ─────────────────────────────────────────────────────────────────────────────
class uiList {
    // No virtual overrides identified in vtable_layout_map.
    // Field layout unknown.
};
