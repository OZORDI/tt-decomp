/**
 * pong_ambience_player.hpp — pongAmbiencePlayer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/random_order.hpp"
#include "rage/audio/aud_control.hpp"

/** pongAmbiencePlayer, 0x1F0 bytes  [vtable @ 0x8203C36C] — the background noise of a level and its crowd. */
class pongAmbiencePlayer {
public:
    /** A reaction of the crowd, for which there are several sounds. */
    struct CrowdCue {
        char        m_name[0x20];    // +0x00
        randomOrder m_order1;        // +0x20
        randomOrder m_order2;        // +0x34
        bool        m_unk48;         // +0x48
        int32_t     m_unk4C;         // +0x4C
        float       m_unk50;         // +0x50
        float       m_unk54;         // +0x54
        float       m_unk58;         // +0x58
    };
    static constexpr int32_t kNumCrowdCues = 45;

    pongAmbiencePlayer();                       // @ 0x821B8918
    virtual ~pongAmbiencePlayer();              // [0] @ 0x821B8C90
    pongAmbiencePlayer(const pongAmbiencePlayer&) = delete;
    pongAmbiencePlayer& operator=(const pongAmbiencePlayer&) = delete;

    void Start();                               // @ 0x821B8D60
    void Stop();                                // @ 0x821B9028
    void Update();                              // @ 0x821BBC68
    bool IsSlowMotionCuePlaying() const {
        return (m_pUnkFC || m_pUnk100) &&
               (m_unk1D8 == -1 || m_unk1D8 == -2 || m_unk1D8 == 0x1D || m_unk1D8 == 0x14);
    }

    bool              m_isStarted = false;      // +0x04
    bool              m_hasCrowd = false;       // +0x05
    bool              m_unk06 = false;          // +0x06
    bool              m_unk07 = false;          // +0x07
    float             m_unk08 = 0.0f;           // +0x08
    bool              m_unk0C = false;          // +0x0C
    int32_t           m_unk10 = 0;              // +0x10
    int32_t           m_unk14 = 0;              // +0x14
    int32_t           m_unk18 = 0;              // +0x18
    bool              m_unk1C = false;          // +0x1C
    bool              m_unk1D = false;          // +0x1D
    int32_t           m_unk20 = 1;              // +0x20
    rage::audControl  m_front;                  // +0x24
    rage::audControl  m_surround;               // +0x6C
    rage::audControl  m_roomTone;               // +0xB4
    rage::audControl* m_pUnkFC = nullptr;       // +0xFC
    rage::audControl* m_pUnk100 = nullptr;      // +0x100
    CrowdCue*         m_apCrowdCues[kNumCrowdCues];  // +0x104
    float             m_unk1B8;                 // +0x1B8
    float             m_unk1BC;                 // +0x1BC
    float             m_unk1C0 = 0.0f;          // +0x1C0
    bool              m_unk1C4 = false;         // +0x1C4
    int32_t           m_unk1C8 = 0;             // +0x1C8
    float             m_unk1CC = 0.0f;          // +0x1CC
    float             m_unk1D0 = 0.0f;          // +0x1D0
    bool              m_unk1D4 = false;         // +0x1D4
    bool              m_unk1D5 = false;         // +0x1D5
    int32_t           m_unk1D8 = -3;            // +0x1D8
    float             m_unk1DC = 0.0f;          // +0x1DC
    int32_t           m_unk1E0 = 4;             // +0x1E0
    int32_t           m_unk1E4 = -3;            // +0x1E4
    int32_t*          m_pUnk1E8;                // +0x1E8  one per level
    int32_t*          m_pUnk1EC;                // +0x1EC  one per level
};
