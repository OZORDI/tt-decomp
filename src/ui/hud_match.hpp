/**
 * hud_match.hpp — the display over the picture of a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/match/pong_context.hpp"
#include "hud.hpp"

/**
 * [vtables @ 0x8205C75C, 0x8205C784 (+0x04), 0x8205C794 (+0x60)], 0x1230 bytes. Shows the "HUD" movie.
 * TODO: most of the class is not written yet, 0x822ED740 to 0x822F99D0.
 */
class hudHUD : public hudFlashBase, public pongMessageSink {
public:
    /** Values of the movie's "SPECTATOR_MODE" are 0 and 1; the names say when the mode is set. */
    enum SpectatorMode : int32_t { SPECTATOR_NONE = 0, SPECTATOR_WATCHING = 2 };

    hudHUD();                                               //     @ 0x822EDB58
    ~hudHUD() override;                                     // [0] @ 0x822EDE90, body @ 0x822EDEE0
    void Update() override;                                 // [2] @ 0x822EE2F0
    void OnEnter() override;                                // [5] @ 0x822EF778
    void Draw() override;                                   // [6] @ 0x822F0030
    void OnMessage(const pongMessage* message) override;    // sink [1] @ 0x822F0070

    void LoadMovie();                                       // @ 0x822EE010
    void SetSpectatorMode(int mode);                        // @ 0x822F14A8

    uint8_t m_unk64[0x58];          // +0x0064
    bool m_unkBC;                   // +0x00BC  set for every match
    uint8_t m_unkBD[0xD98 - 0xBD];  // +0x00BD
    void* m_pUnkD98;                // +0x0D98  one byte, owned
    int32_t m_unkD9C;               // +0x0D9C
    int32_t m_spectatorMode;        // +0x0DA0
    uint8_t m_unkDA4[0xC];          // +0x0DA4
    int32_t m_unkDB0;               // +0x0DB0  number of the current game of an online tournament, for pongHUDLive
    int32_t m_unkDB4;               // +0x0DB4  0 or less: no such number
    uint8_t m_unkDB8[0x1230 - 0xDB8];   // +0x0DB8
};
