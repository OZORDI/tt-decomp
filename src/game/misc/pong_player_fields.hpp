/**
 * pong_player_fields.hpp — pongPlayer layout inferred from field accesses
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * src/game/player/pong_player.hpp has the maintained pongPlayer. The two cannot
 * be included together.
 */

#pragma once

#include <stdint.h>

// ── pongPlayer  [3 vtables — template/MI] ──────────────────────────
// Confirmed methods: Activate, Deactivate, Draw, FinalizeServe, FinalizeSwing, PostUpdate…
// Field hints: m_bActive:bool, m_pCreature:ptr, m_playerIndex:int, m_position:Vector3
struct pongPlayer {
    void**      vtable;           // +0x00

    // ── field access clusters ──
    uint8_t      m_field0x1;  // +0x0001  R:1 W:1
    uint32_t     m_flags;       // +0x0004  R:24 W:18 (atSingleton base)
    uint8_t      m_field0x5;  // +0x0005  R:1 W:0
    uint16_t     m_field0x6;  // +0x0006  R:5 W:4
    uint8_t      m_field0x7;  // +0x0007  R:1 W:0
    uint32_t     m_pCreature;   // +0x0008  R:25 W:15 pcrCreature* (debug: "creature already activated")
    uint8_t      m_field0xa;  // +0x000a  R:1 W:0
    uint32_t     m_flags2;      // +0x000c  R:6 W:9 second flag word
    uint32_t     m_pBody;       // +0x0010  R:10 W:7 body/transform ptr (float at +12 = speed)
    uint32_t     m_bActive;     // +0x0014  R:17 W:6 bool: player active (debug: "player is not active")
    uint32_t     m_field0x18;   // +0x0018  R:10 W:3
    uint32_t     m_pParent;     // +0x001c  R:11 W:1 parent/owner
    uint32_t     m_field0x20;   // +0x0020  R:8 W:4
    uint32_t     m_field0x24;   // +0x0024  R:10 W:3
    uint8_t      m_field0x26; // +0x0026  R:0 W:1
    uint32_t     m_field0x28;   // +0x0028  R:8 W:3
    uint8_t      m_field0x29; // +0x0029  R:1 W:3
    uint8_t      m_field0x2a; // +0x002a  R:2 W:1
    uint32_t     m_pLocomotionState; // +0x002c  R:29 W:4
    uint32_t     m_pLocoState2; // +0x0030  R:49 W:3
    uint32_t     m_locoParam1;  // +0x0034  R:14 W:3
    uint32_t     m_pLocoExtra; // +0x0038  R:21 W:2 aux loco-state ptr
    uint8_t      m_field0x39; // +0x0039  R:0 W:1
    uint32_t     m_pAnimList;   // +0x003c  R:20 W:6
    uint8_t      m_field0x3d; // +0x003d  R:1 W:0
    uint8_t      m_field0x3e; // +0x003e  R:0 W:1
    uint32_t     m_field0x40;   // +0x0040  R:10 W:3
    float        m_swingPhaseInput; // +0x0044  R:4 W:3 swing timing animation phase
    uint8_t      m_field0x45; // +0x0045  R:1 W:2
    float        m_swingDirectionAdj; // +0x0048  R:3 W:3 directional adjustment
    uint32_t     m_team;        // +0x004c  R:4 W:12 team/side byte (freq-written)
    uint8_t      m_field0x4d; // +0x004d  R:0 W:6
    float        m_swingTimingClamp; // +0x0050  R:34 W:5 swing timing adj [0,1]
    uint32_t     m_field0x54;   // +0x0054  R:8 W:4
    uint8_t      m_field0x55; // +0x0055  R:2 W:2
    uint8_t      m_field0x56; // +0x0056  R:2 W:2
    uint8_t      m_field0x57; // +0x0057  R:2 W:2
    uint8_t      m_field0x58; // +0x0058  R:2 W:3
    uint32_t     m_field0x5c; // +0x005c  R:0 W:1
    uint32_t     m_field0x60;   // +0x0060  R:2 W:1
    uint32_t     m_field0x64;   // +0x0064  R:4 W:0
    uint32_t     m_field0x68; // +0x0068  R:2 W:0
    uint32_t     m_field0x6c; // +0x006c  R:2 W:0
    uint32_t     m_field0x70;   // +0x0070  R:3 W:0
    uint32_t     m_field0x74; // +0x0074  R:2 W:0
    uint32_t     m_pSwingSubState; // +0x0078  R:4 W:2 pongTimingSubState*
    uint32_t     m_pSwingBlender; // +0x007c  R:6 W:0 pcrSwingBlender*
    uint32_t     m_pRecoveryState; // +0x0080  R:6 W:0 pongRecoveryState*
    uint32_t     m_field0x84; // +0x0084  R:3 W:0
    uint8_t      m_field0x85; // +0x0085  R:1 W:0
    uint32_t     m_pAnimState;  // +0x0088  R:8 W:0 pongAnimState*
    uint8_t      m_field0x8a; // +0x008a  R:3 W:0
    uint32_t     m_pCreatureState; // +0x008c  R:2 W:0 pongCreatureState*
    uint32_t     m_pCreatureState2; // +0x0090  R:4 W:1 pongCreatureState*
    uint32_t     m_pSwingData;  // +0x0094  R:2 W:5 pongSwingData*
    uint32_t     m_field0x98; // +0x0098  R:1 W:0
    uint32_t     m_field0x9c; // +0x009c  R:1 W:2
    uint8_t      m_field0x9d; // +0x009d  R:0 W:1
    uint32_t     m_pPhysicsBody; // +0x00a4  R:3 W:1 physics pose
    uint32_t     m_pPhysicsBound; // +0x00a8  R:9 W:1 phBoundCapsule
    uint32_t     m_physicsAux;  // +0x00ac  R:9 W:10 physics aux field
    float        m_animTimer;   // +0x00b0  R:1 W:0 compared vs g_recoveryTimerThreshold
    uint8_t     _pad0x00bc[8];
    uint32_t     m_pPlayerState; // +0x00bc  R:22 W:0 heap-alloc inner state
    uint32_t     m_playerStateAux; // +0x00c0  R:11 W:0 adjacent to m_pPlayerState
    uint8_t      m_field0xc4; // +0x00c4  R:1 W:2
    uint8_t      m_bSwingActive; // +0x00c5  R:1 W:1 set by SetSwingActiveState
    uint16_t     m_field0xc6; // +0x00c6  R:1 W:0
    int32_t      m_swingInputResult; // +0x00c8  R:2 W:0 BF18 evaluator result
    int32_t      m_swingInputSlot; // +0x00cc  R:8 W:0 index into g_pInputScoreTable
    uint32_t     m_field0xd0; // +0x00d0  R:0 W:1
    uint8_t      m_field0xd7; // +0x00d7  R:0 W:1
    uint8_t      m_field0xd8; // +0x00d8  R:0 W:1
    uint8_t     _pad0x00e6[10];
    uint8_t      m_bSwingCommit1; // +0x00e6  R:0 W:1 checked in 5890_g
    uint8_t      m_field0xec; // +0x00ec  R:0 W:1
    uint8_t      m_field0xed; // +0x00ed  R:0 W:1
    uint8_t      m_field0xf0; // +0x00f0  R:2 W:0
    uint32_t     m_field0xf4; // +0x00f4  R:0 W:1
    uint32_t     m_field0xf8; // +0x00f8  R:4 W:0
    uint32_t     m_field0x100; // +0x0100  R:0 W:1
    uint32_t     m_field0x104; // +0x0104  R:1 W:1
    uint32_t     m_field0x108; // +0x0108  R:1 W:0
    uint32_t     m_field0x10c; // +0x010c  R:2 W:0
    uint64_t     m_field0x110; // +0x0110  R:0 W:1
    uint32_t     m_field0x118; // +0x0118  R:0 W:1
    uint32_t     m_field0x11c; // +0x011c  R:1 W:0
    uint32_t     m_field0x120; // +0x0120  R:2 W:1
    uint32_t     m_field0x124; // +0x0124  R:1 W:1
    uint32_t     m_field0x128; // +0x0128  R:0 W:1
    uint32_t     m_field0x12c; // +0x012c  R:0 W:1
    uint32_t     m_field0x130; // +0x0130  R:0 W:2
    uint16_t     m_field0x132; // +0x0132  R:0 W:1
    uint32_t     m_field0x134; // +0x0134  R:0 W:2
    uint16_t     m_field0x136; // +0x0136  R:0 W:1
    uint8_t      m_field0x138; // +0x0138  R:2 W:1
    uint8_t      m_field0x139; // +0x0139  R:0 W:1
    uint8_t      m_field0x13a; // +0x013a  R:0 W:1
    uint32_t     m_field0x13c; // +0x013c  R:0 W:2
    uint8_t      m_field0x13d; // +0x013d  R:0 W:1
    uint32_t     m_field0x144; // +0x0144  R:0 W:3
    uint32_t     m_field0x14c; // +0x014c  R:0 W:1
    uint8_t      m_field0x14e; // +0x014e  R:1 W:0
    uint32_t     m_field0x150; // +0x0150  R:2 W:1
    uint8_t      m_field0x152; // +0x0152  R:0 W:1
    uint32_t     m_field0x154; // +0x0154  R:1 W:2
    uint32_t     m_field0x158; // +0x0158  R:0 W:1
    uint32_t     m_field0x15c; // +0x015c  R:0 W:1
    uint8_t      m_field0x160; // +0x0160  R:1 W:2
    uint8_t     _pad0x0184[32];
    uint32_t     m_field0x184; // +0x0184  R:1 W:0
    uint32_t     m_field0x188; // +0x0188  R:1 W:0
    uint8_t      m_field0x18c; // +0x018c  R:0 W:1
    uint8_t      m_field0x18d; // +0x018d  R:1 W:1
    uint32_t     m_field0x194; // +0x0194  R:0 W:1
    uint32_t     m_field0x19c; // +0x019c  R:3 W:0
    uint8_t     _pad0x01bc[28];
    uint32_t     m_pDrawData;   // +0x01bc  R:2 W:0 draw/render data object
    uint32_t     m_drawState;   // +0x01c0  R:23 W:1 draw/state field
    uint32_t     m_pOpponent;   // +0x01c4  R:66 W:0 pongPlayer* opponent (set once at init)
    uint32_t     m_opponentExtra; // +0x01c8  R:5 W:0
    uint32_t     m_opponentFlags; // +0x01cc  R:60 W:2 adjacent to m_pOpponent, heavily read
    int32_t      m_inputSlotIdx; // +0x01d0  R:112 W:2 MOST ACCESSED — per-frame input slot
    uint32_t     m_field0x1d4; // +0x01d4  R:1 W:2
    uint32_t     m_field0x1d8; // +0x01d8  R:0 W:1
    uint8_t      m_field0x1da; // +0x01da  R:0 W:4
    uint8_t      m_field0x1dc; // +0x01dc  R:0 W:1
    uint8_t      m_field0x1dd; // +0x01dd  R:0 W:1
    uint8_t      m_field0x1de; // +0x01de  R:0 W:1
    uint8_t      m_field0x1df; // +0x01df  R:0 W:2
    uint8_t      m_field0x1e0; // +0x01e0  R:0 W:1
    uint8_t      m_field0x1e1; // +0x01e1  R:0 W:1
    uint8_t      m_field0x1e2; // +0x01e2  R:0 W:1
    uint32_t     m_field0x1e4; // +0x01e4  R:1 W:2
    uint32_t     m_field0x1e8; // +0x01e8  R:4 W:1
    uint32_t     m_actionRead1; // +0x01ec  R:23 W:0 read-only field near m_pActionState
    uint32_t     m_pActionState; // +0x01f0  R:23 W:0 passed to pongPlayer_InitActionState
    uint32_t     m_actionRead2; // +0x01f4  R:10 W:0
    uint32_t     m_field0x1f8; // +0x01f8  R:0 W:1
    uint8_t     _pad0x0220[36];
    uint8_t      m_field0x220; // +0x0220  R:0 W:1
    uint8_t     _pad0x022c[8];
    uint8_t      m_field0x22c; // +0x022c  R:0 W:1
    uint8_t      m_field0x22d; // +0x022d  R:0 W:1
    uint32_t     m_field0x234; // +0x0234  R:0 W:2
    uint8_t      m_field0x238; // +0x0238  R:0 W:1
    uint8_t     _pad0x0244[8];
    uint32_t     m_field0x244; // +0x0244  R:0 W:1
    uint32_t     m_field0x248; // +0x0248  R:0 W:1
    uint32_t     m_field0x24c; // +0x024c  R:0 W:1
    uint8_t     _pad0x027c[44];
    uint8_t      m_field0x27c; // +0x027c  R:0 W:1
    uint8_t      m_field0x27d; // +0x027d  R:0 W:1
    uint32_t     m_field0x284; // +0x0284  R:0 W:1
    uint8_t     _pad0x02cc[68];
    uint8_t      m_field0x2cc; // +0x02cc  R:0 W:1
    uint8_t      m_field0x2cd; // +0x02cd  R:0 W:1
    uint32_t     m_field0x2d4; // +0x02d4  R:0 W:1
    uint8_t     _pad0x031c[68];
    uint32_t     m_field0x31c;  // +0x031c  R:7 W:1
    uint8_t      m_field0x31d; // +0x031d  R:0 W:1
    uint32_t     m_field0x320; // +0x0320  R:6 W:6
    uint32_t     m_field0x324; // +0x0324  R:4 W:5
    uint32_t     m_field0x328; // +0x0328  R:2 W:0
    uint8_t     _pad0x0350[36];
    uint32_t     m_field0x350; // +0x0350  R:0 W:1
    uint32_t     m_field0x354; // +0x0354  R:0 W:1
    uint8_t     _pad0x0380[40];
    uint32_t     m_field0x380; // +0x0380  R:2 W:0
    uint32_t     m_field0x388; // +0x0388  R:2 W:0
    uint8_t     _pad0x03b0[36];
    uint8_t      m_field0x3b0; // +0x03b0  R:0 W:1
    uint8_t      m_field0x3b1; // +0x03b1  R:0 W:1
    uint32_t     m_field0x3b4; // +0x03b4  R:1 W:1
    uint32_t     m_field0x3b8; // +0x03b8  R:1 W:1
    uint8_t      m_field0x3bc; // +0x03bc  R:0 W:2
    uint32_t     m_field0x3c0; // +0x03c0  R:0 W:1
    uint8_t      m_field0x3c4; // +0x03c4  R:0 W:1
    uint8_t      m_field0x3c5; // +0x03c5  R:0 W:1
    uint8_t      m_field0x3c6; // +0x03c6  R:0 W:1
    uint8_t      m_field0x3c7; // +0x03c7  R:0 W:1
    uint8_t      m_field0x3c8; // +0x03c8  R:0 W:2
    uint32_t     m_field0x3cc; // +0x03cc  R:0 W:3
    uint8_t     _pad0x03dc[12];
    uint32_t     m_field0x3dc; // +0x03dc  R:0 W:1
    uint32_t     m_field0x3e0;  // +0x03e0  R:10 W:1
    uint8_t     _pad0x0410[44];
    uint32_t     m_field0x410; // +0x0410  R:0 W:1
    uint32_t     m_field0x414; // +0x0414  R:0 W:1
    uint32_t     m_field0x418; // +0x0418  R:0 W:1
    uint8_t     _pad0x0448[44];
    uint32_t     m_field0x448; // +0x0448  R:1 W:0
    uint8_t     _pad0x0460[20];
    uint8_t      m_field0x460; // +0x0460  R:1 W:7
    uint32_t     m_field0x464; // +0x0464  R:0 W:1
    uint8_t      m_field0x46c; // +0x046c  R:1 W:9
    uint32_t     m_field0x474; // +0x0474  R:2 W:4
    uint32_t     m_field0x478; // +0x0478  R:2 W:0
    uint8_t     _pad0x0484[8];
    uint32_t     m_field0x484; // +0x0484  R:0 W:1
    uint8_t     _pad0x0490[8];
    uint8_t      m_field0x490; // +0x0490  R:1 W:3
    uint32_t     m_field0x494; // +0x0494  R:1 W:2
    uint8_t     _pad0x04bc[36];
    uint32_t     m_field0x4bc; // +0x04bc  R:0 W:2
    uint32_t     m_field0x4c0; // +0x04c0  R:0 W:2
    uint8_t     _pad0x04e1[29];
    uint8_t      m_field0x4e1; // +0x04e1  R:1 W:7
    uint8_t      m_field0x4e2; // +0x04e2  R:1 W:1
    uint8_t      m_field0x4e3; // +0x04e3  R:0 W:2
    uint32_t     m_field0x4e4; // +0x04e4  R:2 W:3
    uint32_t     m_field0x4e8; // +0x04e8  R:3 W:4
    uint32_t     m_field0x4ec; // +0x04ec  R:0 W:1
    uint8_t      m_field0x4f0; // +0x04f0  R:1 W:2
    uint32_t     m_field0x4f4; // +0x04f4  R:0 W:2
    uint8_t      m_field0x4f8; // +0x04f8  R:1 W:3
    uint8_t      m_field0x4f9; // +0x04f9  R:0 W:1
    uint32_t     m_field0x4fc; // +0x04fc  R:0 W:1
    uint32_t     m_field0x500; // +0x0500  R:0 W:4
    uint32_t     m_initZero504; // +0x0504  R:0 W:14 write-only init field
    uint32_t     m_field0x508; // +0x0508  R:0 W:1
    uint32_t     m_field0x50c; // +0x050c  R:0 W:1
    uint32_t     m_field0x510; // +0x0510  R:1 W:4
    uint32_t     m_field0x514; // +0x0514  R:1 W:1
    uint8_t      m_field0x518; // +0x0518  R:2 W:2
    uint32_t     m_field0x51c; // +0x051c  R:4 W:1
    uint8_t      m_field0x520; // +0x0520  R:2 W:4
    uint8_t      m_field0x521; // +0x0521  R:1 W:2
    uint8_t      m_field0x522; // +0x0522  R:3 W:2
    uint8_t      m_field0x523; // +0x0523  R:1 W:2
    uint8_t     _pad0x0710[489];
    uint8_t      m_field0x710; // +0x0710  R:0 W:1
    uint32_t     m_field0x714; // +0x0714  R:1 W:1
    uint32_t     m_field0x718; // +0x0718  R:0 W:1
    uint8_t     _pad0x0734[24];
    uint32_t     m_field0x734; // +0x0734  R:1 W:0
    uint8_t     _pad0x074c[20];
    uint32_t     m_field0x74c; // +0x074c  R:1 W:0
    uint32_t     m_field0x754; // +0x0754  R:0 W:2
    uint8_t      m_field0x758; // +0x0758  R:1 W:1
    uint32_t     m_field0x75c; // +0x075c  R:2 W:2
    uint32_t     m_field0x760; // +0x0760  R:2 W:2
    uint8_t      m_field0x764; // +0x0764  R:1 W:2
    uint8_t      m_field0x765; // +0x0765  R:1 W:1
    uint8_t      m_field0x766; // +0x0766  R:1 W:0
    uint8_t      m_field0x767; // +0x0767  R:0 W:1
    uint8_t      m_field0x768; // +0x0768  R:0 W:1
    uint32_t     m_field0x76c; // +0x076c  R:1 W:2
    uint32_t     m_field0x770; // +0x0770  R:1 W:2
    uint8_t     _pad0x0790[28];
    uint8_t      m_field0x790; // +0x0790  R:0 W:1
    uint8_t     _pad0x0db4[1568];
    uint32_t     m_field0xdb4; // +0x0db4  R:1 W:0
    uint8_t     _pad0x1580[1992];
    uint8_t      m_field0x1580; // +0x1580  R:2 W:1
    uint8_t      m_field0x1588; // +0x1588  R:0 W:1
    uint8_t      m_field0x1589; // +0x1589  R:0 W:1
    uint8_t     _pad0x15e0[83];
    uint32_t     m_field0x15e0; // +0x15e0  R:0 W:1
    uint32_t     m_field0x15e4; // +0x15e4  R:0 W:1
    uint32_t     m_field0x15e8; // +0x15e8  R:0 W:1
    uint8_t     _pad0x17e8[508];
    uint32_t     m_field0x17e8; // +0x17e8  R:0 W:2
    uint32_t     m_field0x17ec; // +0x17ec  R:2 W:2
    uint32_t     m_field0x17f0; // +0x17f0  R:13 W:0
    uint8_t     _pad0x17fc[8];
    uint32_t     m_field0x17fc; // +0x17fc  R:3 W:0
    uint32_t     m_field0x1800; // +0x1800  R:4 W:0
    uint32_t     m_field0x1804; // +0x1804  R:3 W:0
    uint8_t     _pad0x1814[12];
    uint32_t     m_field0x1814; // +0x1814  R:3 W:0
    uint16_t     m_field0x1818; // +0x1818  R:7 W:0
    uint32_t     m_field0x181c; // +0x181c  R:2 W:0
    uint32_t     m_field0x1820; // +0x1820  R:1 W:0
    uint32_t     m_field0x1824; // +0x1824  R:1 W:0
    uint8_t     _pad0x183c[20];
    uint32_t     m_field0x183c; // +0x183c  R:2 W:0
    uint32_t     m_field0x1840; // +0x1840  R:5 W:0
    uint32_t     m_field0x1844; // +0x1844  R:0 W:1
    uint32_t     m_field0x1848; // +0x1848  R:0 W:1
    uint8_t     _pad0x1854[8];
    uint8_t      m_field0x1854; // +0x1854  R:0 W:1
    uint8_t      m_field0x1855; // +0x1855  R:0 W:1
    uint32_t     m_field0x1858; // +0x1858  R:0 W:1
    uint8_t      m_field0x1860; // +0x1860  R:0 W:2
    uint8_t      m_field0x1862; // +0x1862  R:0 W:1
    uint32_t     m_field0x1864; // +0x1864  R:2 W:0
    uint64_t     m_field0x1868; // +0x1868  R:0 W:2
    uint32_t     m_field0x186c; // +0x186c  R:0 W:1
    uint32_t     m_field0x1870; // +0x1870  R:1 W:0
    uint64_t     m_field0x1874; // +0x1874  R:0 W:2
    uint32_t     m_field0x1878; // +0x1878  R:0 W:1
    uint32_t     m_field0x187c; // +0x187c  R:0 W:1
    uint8_t     _pad0x1888[8];
    uint32_t     m_field0x1888; // +0x1888  R:3 W:0
    uint64_t     m_field0x188c; // +0x188c  R:0 W:2
    uint32_t     m_field0x1890; // +0x1890  R:0 W:1
    uint32_t     m_field0x1898; // +0x1898  R:0 W:1
    uint8_t     _pad0x18a8[12];
    uint32_t     m_field0x18a8; // +0x18a8  R:0 W:1
    uint32_t     m_field0x18ac; // +0x18ac  R:1 W:2
    uint32_t     m_field0x18b0; // +0x18b0  R:2 W:1
    uint32_t     m_field0x18b4; // +0x18b4  R:2 W:1
    uint8_t      m_field0x18b8; // +0x18b8  R:3 W:4
    uint8_t      m_field0x18b9; // +0x18b9  R:0 W:3
    uint8_t      m_field0x18ba; // +0x18ba  R:0 W:1
    uint32_t     m_field0x18bc; // +0x18bc  R:1 W:1
    uint32_t     m_field0x18c0; // +0x18c0  R:3 W:2
    uint32_t     m_field0x18c4; // +0x18c4  R:2 W:0
    uint8_t      m_field0x18c6; // +0x18c6  R:0 W:2
    uint8_t      m_field0x18c8; // +0x18c8  R:0 W:3
    uint8_t      m_field0x18c9; // +0x18c9  R:0 W:2
    uint8_t      m_field0x18ca; // +0x18ca  R:0 W:1
    uint8_t      m_field0x18cb; // +0x18cb  R:0 W:1
    uint32_t     m_field0x18d0; // +0x18d0  R:0 W:1
    uint32_t     m_field0x18d4; // +0x18d4  R:0 W:1
    uint32_t     m_field0x18d8; // +0x18d8  R:0 W:1
    uint32_t     m_field0x18dc; // +0x18dc  R:0 W:1
    uint32_t     m_field0x18e0; // +0x18e0  R:3 W:8
    uint8_t      m_field0x18e4; // +0x18e4  R:2 W:3
    uint32_t     m_field0x18e8; // +0x18e8  R:2 W:2
    uint8_t      m_field0x18ec; // +0x18ec  R:1 W:2
    uint32_t     m_field0x18f0; // +0x18f0  R:0 W:1
    uint32_t     m_field0x18f4; // +0x18f4  R:0 W:2
    uint32_t     m_field0x18f8; // +0x18f8  R:0 W:2
    uint8_t      m_field0x18fc; // +0x18fc  R:0 W:1
    uint32_t     m_field0x1900; // +0x1900  R:0 W:2
    uint32_t     m_field0x1908; // +0x1908  R:0 W:5
    uint32_t     m_field0x190c; // +0x190c  R:0 W:5
    uint32_t     m_field0x1910; // +0x1910  R:0 W:5
    uint32_t     m_field0x1914; // +0x1914  R:0 W:5
    uint32_t     m_field0x1918; // +0x1918  R:0 W:2
    uint32_t     m_field0x191c; // +0x191c  R:0 W:2
    uint8_t     _pad0x1940[32];
    uint32_t     m_field0x1940; // +0x1940  R:0 W:2
    uint32_t     m_field0x1944; // +0x1944  R:0 W:2
    uint8_t      m_field0x1948; // +0x1948  R:0 W:2
    uint32_t     m_field0x194c; // +0x194c  R:0 W:2
    uint32_t     m_field0x1950; // +0x1950  R:0 W:3
    uint32_t     m_field0x1954; // +0x1954  R:0 W:3
    uint32_t     m_field0x1958; // +0x1958  R:1 W:3
    uint8_t      m_field0x1959; // +0x1959  R:0 W:2
    uint32_t     m_field0x195c; // +0x195c  R:0 W:4
    uint8_t      m_field0x195d; // +0x195d  R:0 W:1
    uint32_t     m_field0x1960; // +0x1960  R:2 W:3
    uint32_t     m_field0x1964; // +0x1964  R:0 W:1
    uint8_t      m_field0x1968; // +0x1968  R:4 W:4
    uint8_t      m_field0x1969; // +0x1969  R:1 W:1
    uint8_t      m_field0x196c; // +0x196c  R:4 W:1
    uint8_t      m_field0x196d; // +0x196d  R:0 W:2
    uint32_t     m_field0x1970; // +0x1970  R:1 W:5
    uint32_t     m_field0x1974; // +0x1974  R:1 W:5
    uint8_t      m_field0x1978; // +0x1978  R:1 W:0
    uint64_t     m_field0x197c; // +0x197c  R:0 W:2
    uint32_t     m_field0x1980; // +0x1980  R:0 W:1
    uint32_t     m_field0x1984; // +0x1984  R:1 W:4
    uint8_t      m_field0x1988; // +0x1988  R:1 W:3
    uint8_t      m_field0x1989; // +0x1989  R:4 W:3
    uint32_t     m_field0x198c; // +0x198c  R:2 W:1
    uint8_t     _pad0x19a4[20];
    uint32_t     m_field0x19a4; // +0x19a4  R:1 W:3
    uint32_t     m_field0x19a8; // +0x19a8  R:1 W:2
    uint32_t     m_field0x19ac; // +0x19ac  R:1 W:4
    uint8_t     _pad0x19c0[16];
    uint8_t      m_field0x19c0; // +0x19c0  R:0 W:5
    uint8_t      m_field0x19c1; // +0x19c1  R:0 W:5
    uint8_t      m_field0x19c2; // +0x19c2  R:0 W:5
    uint8_t      m_field0x19c3; // +0x19c3  R:0 W:5
    uint8_t      m_field0x19c4; // +0x19c4  R:0 W:1
    uint8_t      m_field0x19c5; // +0x19c5  R:0 W:1
    uint32_t     m_field0x19c8; // +0x19c8  R:2 W:1
    uint32_t     m_field0x19cc; // +0x19cc  R:0 W:2
    uint32_t     m_field0x19d0; // +0x19d0  R:0 W:1
    uint8_t      m_field0x19d3; // +0x19d3  R:0 W:1
    uint8_t      m_field0x19d4; // +0x19d4  R:0 W:2
    uint8_t      m_field0x19d5; // +0x19d5  R:0 W:1
    uint8_t      m_field0x19d6; // +0x19d6  R:0 W:5
    uint8_t      m_field0x19d7; // +0x19d7  R:1 W:2
    uint8_t      m_field0x19d8; // +0x19d8  R:0 W:2
    uint32_t     m_field0x19dc; // +0x19dc  R:1 W:5
    uint8_t      m_field0x19e0; // +0x19e0  R:0 W:1
    uint8_t      m_field0x19e1; // +0x19e1  R:0 W:4
    uint8_t      m_field0x19e2; // +0x19e2  R:0 W:3
    uint32_t     m_field0x19e4; // +0x19e4  R:1 W:1
    uint32_t     m_field0x19e8; // +0x19e8  R:1 W:1
    uint8_t      m_field0x19ec; // +0x19ec  R:0 W:1
    uint8_t      m_field0x19ed; // +0x19ed  R:1 W:4
    uint8_t      m_field0x19ee; // +0x19ee  R:0 W:3
    uint8_t      m_field0x19ef; // +0x19ef  R:1 W:2
    uint8_t      m_field0x19f3; // +0x19f3  R:8 W:1
    uint32_t     m_field0x19f4; // +0x19f4  R:7 W:9
    uint32_t     m_field0x19f8; // +0x19f8  R:0 W:1
    uint32_t     m_field0x19fc; // +0x19fc  R:0 W:1
    uint8_t     _pad0x25a8[2984];
    uint32_t     m_field0x25a8; // +0x25a8  R:3 W:0
    uint8_t     _pad0x525c[11440];
    uint32_t     m_field0x525c; // +0x525c  R:1 W:0

    // ── virtual methods ──
    virtual ~pongPlayer();                  // [0] @ 0x8218b3c0
    virtual void ScalarDtor(int flags); // [1] @ 0x8218edb0
    virtual void vfn_2();  // [2] @ 0x8218f958
    virtual void vfn_7();  // [7] @ 0x8218ee10
    virtual void vfn_9();  // [9] @ 0x821935b8

    // ── non-virtual methods (from debug strings) ──
    void Activate();
    void Draw();
    void Render();
    void Process();
    void Teleport();
    void StartSwing();
    void Deactivate();
    void PostUpdate();
    void Update2();
    void UpdateReplay();
    void FinalizeServe();
    void FinalizeSwing();
};
