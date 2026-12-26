/**
 * aud_control_mgr.hpp — the manager of all sounds
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/data/dat_base.hpp"

namespace rage { class audControlMgr; }
extern rage::audControlMgr* g_pAudioManager;  // @ 0x82606410  the audControlMgr of the game

namespace rage {

class audControlGroup;
struct audHeap;

/** audControlMgr  [vtable @ 0x82035570] */
class audControlMgr : public rage::datBase {
public:
    explicit audControlMgr(bool isEnabled);                              // @ 0x82160048
    ~audControlMgr() override;                                           // [0] @ 0x821600A8

    virtual void Init(int32_t packetSize, const char* pSettingsName, audHeap* pSampleHeap,
                      audHeap* pDriverHeap);                      // [1] @ 0x82160280
    virtual void Update();                                               // [2] @ 0x82160518
    virtual void PauseAll();                                             // [3] @ 0x82160578  every group
    virtual void ResumeAll();                                            // [4] @ 0x821605C8  every group
    virtual void StopExcept(const audControlGroup* pGroup);              // [5] @ 0x82160618

    static void UpdateControls();                                        // @ 0x82161610

    bool m_isEnabled;  // +0x04
};

/** Whether there is any sound at all. Inlined in the original. */
inline bool audIsEnabled() {
    return g_pAudioManager->m_isEnabled;
}

}  // namespace rage
