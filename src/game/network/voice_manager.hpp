/**
 * voice_manager.hpp — who can be heard
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/pong_live_manager.hpp"

/** Functions of the interface for voices that are used here. The names are conclusions from the use. */
class VoiceEngine {
public:
    virtual void vfn_00() = 0;
    virtual void vfn_01() = 0;
    virtual void vfn_02() = 0;
    virtual void vfn_03() = 0;
    virtual void vfn_04() = 0;
    virtual void vfn_05() = 0;
    virtual void vfn_06() = 0;
    virtual void vfn_07() = 0;
    virtual void vfn_08() = 0;
    virtual void vfn_09() = 0;
    virtual void vfn_10() = 0;
    virtual void vfn_11() = 0;
    virtual void vfn_12() = 0;
    virtual void vfn_13() = 0;
    virtual int IsLocalTalking(uint32_t userIndex) = 0;     // [14]
    virtual int IsRemoteTalking(uint64_t xuid) = 0;         // [15]
};

/** Only what is needed here. The name is not known. */
class VoiceManager {
public:
    /** @ 0x8236B550, TODO: not decompiled */
    void RemoveAllTalkers();
    /** @ 0x8236AD30, TODO: not decompiled */
    bool AddTalker(const pongLiveManager::Gamer* gamer, uint32_t ip);
    /** @ 0x8236B278, TODO: not decompiled */
    bool RemoveTalker(const netGamerId& gamer);
    /** The gamer is in the list of the local or of the other talkers. @ 0x8236B660 */
    bool IsTalker(const pongLiveManager::Gamer* gamer);
    /** @ 0x8236B6F0 */
    bool IsMuted(const netGamerId& listener, const netGamerId& talker);

    uint8_t m_unk00[0x48];
    VoiceEngine* m_pEngine;         // +0x48
    uint8_t m_unk4C[8];
    uint8_t m_isRunning : 1;        // +0x54
    uint8_t m_unk54 : 7;
};

extern VoiceManager* g_pVoiceManager;           // @ 0x8271A828
