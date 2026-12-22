/**
 * pong_frontend.hpp — the front end: main menu, character and level choice
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/match/pong_context.hpp"
#include "game/match/pong_ui_data.hpp"
#include "ui/hud.hpp"

struct pongFrontendState;

/** Xbox Live side of the front end, 0x19F4 bytes.  [vtable @ 0x8205DEB4] Not lifted. */
class pongFrontendLive {
public:
    virtual ~pongFrontendLive();                    // [0]
};

/** Leaderboard screen inside the front end.  [vtable @ 0x820629B4, sink vtable @ 0x82062A1C] */
class pongLeaderboardContext : public pongContextBase, public pongMessageSink {
public:
    ~pongLeaderboardContext() override;             // [0]  @ 0x82322EC8  m_pHud is not freed
    bool OnActivate() override;                     // [11] @ 0x82323020  not lifted
    bool OnDeactivate() override;                   // [12] @ 0x82309E00  clears m_pHud
    void OnUpdate() override;                       // [16] @ 0x82323050  not lifted
    void OnDraw() override;                         // [18] @ 0x82323138  not lifted
    virtual void vfn_23();                          // [23] @ 0x82322F30  not lifted, called once after creation
    void OnMessage(const pongMessage* message) override;    // sink [1]  @ 0x82323190  not lifted

    hudFlashBase* m_pHud = nullptr;                 // +0x18
    uint8_t m_unk1C = 0;                            // +0x1C
};

/** Statistics screen inside the front end, 0x7C bytes.  [vtable @ 0x82062914, sink vtable @ 0x82062978] */
class pongStatsContext : public pongContextBase, public pongMessageSink {
public:
    ~pongStatsContext() override;                   // [0]  @ 0x82322530
    bool OnActivate() override;                     // [11] @ 0x82322598  not lifted
    void OnUpdate() override;                       // [16] @ 0x82322C10  not lifted
    void OnDraw() override;                         // [18] @ 0x82322E28  not lifted
    void OnMessage(const pongMessage* message) override;    // sink [1]  not lifted

    hudFlashBase* m_pListHud = nullptr;             // +0x18  the front end's hudList
    uint8_t m_unk1C[0x60] = {};                     // +0x1C
};

/** [vtable @ 0x8205F7E4, sink vtable @ 0x8205F848] 0x184 bytes. */
class pongFrontendContext : public pongContextBase, public pongMessageSink {
public:
    explicit pongFrontendContext(pongFrontendState* state);     // @ 0x8230D020
    ~pongFrontendContext() override;                // [0]  @ 0x8230D110

    bool OnActivate() override;                     // [11] @ 0x8230D198
    bool OnDeactivate() override;                   // [12] @ 0x8230D958
    void OnReset() override;                        // [14] @ 0x8230DA70
    void OnUpdate() override;                       // [16] @ 0x8230DB30  4,024 bytes, not lifted
    void OnPostUpdate() override;                   // [17] @ 0x8230EAE8
    void OnDraw() override;                         // [18] @ 0x8230EC00
    void OnMessage(const pongMessage* message) override;    // sink [1]  @ 0x8230EE00  1,168 bytes, not lifted

    void Load();                                    // @ 0x8230D278  creates the parts and reads the settings; not lifted
    void Restart(bool unkFlag);                     // @ 0x8230D770  not lifted

    // Whether the player in a slot has a loaded character the game knows.
    static bool HasCharacter(int slot);             // @ 0x8230DA80

    uint32_t m_unk18[3] = {};                       // +0x18
    pongFrontendState* m_pState;                    // +0x24
    hudFrontEnd* m_pHud = nullptr;                  // +0x28
    pongFrontendLive* m_pLive = nullptr;            // +0x2C
    pongLeaderboardContext* m_pLeaderboards = nullptr;  // +0x30
    hudList* m_pListHud = nullptr;                  // +0x34
    pongStatsContext* m_pStats = nullptr;           // +0x38
    int32_t m_unk3C = 0;                            // +0x3C  set to 30 by OnReset
    uint8_t m_unk40 = 0;                            // +0x40
    uint8_t m_unk41 = 1;                            // +0x41
    int32_t m_unk44 = -1;                           // +0x44
    uint8_t m_unk48[4] = {};                        // +0x48
    int32_t m_framesStalled[2] = {};                 // +0x4C  compared with "DrawCharacterStall"; the original constructor leaves it unset
    uint8_t m_bShowPlayer[2] = {};                  // +0x54
    char m_unk56[2][0x80];                          // +0x56  two strings; only the first byte is cleared
    int32_t m_shotSet = -1;             // +0x158 index of the camera shot set "Frontend"
    uint8_t m_unk15C = 0;                           // +0x15C
    int32_t m_playersShown = 0;                     // +0x160
    XmlTree m_settingsTree;             // +0x164
    frontendData* m_pSettings = nullptr;            // +0x174 node inside m_settingsTree
    int32_t m_unk178 = 0;                           // +0x178 nothing is drawn from 2 up
    int32_t m_unk17C[2] = { -1, -1 };               // +0x17C
};

/** [vtable @ 0x8205F79C] */
struct pongFrontendState : public pongStateBase {
    void onCreate(int argument) override;           // [7]  @ 0x823057E8 (was OnCreate)
    void onDestroy() override;                      // [8]  @ 0x82306EA8 (was OnDestroy)
    void onEnterState(int previousState) override;  // [11] @ 0x82310750 (was OnEnter)
    void onExitState(int nextState) override;       // [12] @ 0x82310B20 (was OnExit)
    const char* GetName() const override;           // [13] @ 0x82310EA8
    void Init() override;                           // [14] @ 0x823106E0

    // Blocks until no character is loading and both players are gone.
    static void WaitForCharLoadToEnd();             // @ 0x82310D00

    pongFrontendContext* m_pContext = nullptr;      // +0x08
};
