/**
 * aud_control_manager.cpp — audControlMgr
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "aud_control.hpp"

#include "aud_bank.hpp"
#include "rage/rage_allocator.h"
#include "rage/rage_string.h"
#include "rage/audio/aud_control_mgr.hpp"

#include <cstring>

rage::audControlMgr* g_pAudioManager = nullptr;  // @ 0x82606410

namespace rage {

char*       g_audBankPath = nullptr;  // @ 0x825EBCB4
const char* g_audPathArgument = nullptr;  // @ 0x825CA90C  value of the command line option "audiopath"
float       g_audReverbVolume = 0.0f;

bool g_audHandles3d = false;
bool g_audHandlesAttenuation = false;
bool g_audHandlesDoppler = false;
bool g_audHandlesGroups = false;

/** audControlMgr::audControlMgr @ 0x82160048 | size: 0x60 */
audControlMgr::audControlMgr(bool isEnabled) : m_isEnabled(isEnabled) {
    if (isEnabled) {
        audDriver_Init();
    }
    g_audControlGroups = nullptr;
}

/** audControlMgr::~audControlMgr @ 0x821600A8 | size: 0x50 and 0x821600F8 | size: 0x188 */
audControlMgr::~audControlMgr() {
    g_audDefaultGroup->Release();
    g_audDefaultGroup = nullptr;
    while (g_audControls) {
        delete g_audControls;
    }
    audVoice_DeleteAll();

    rage_free(g_audBankPath);
    g_audBankPath = nullptr;
    delete g_pAudBankMgr;
    g_pAudBankMgr = nullptr;

    if (m_isEnabled) {
        audDriver_Shutdown();
    }
}

/**
 * audControlMgr::Init @ 0x82160280 | size: 0x294
 *
 * The parameters are those of audDriver_Start.
 */
void audControlMgr::Init(int32_t packetSize, const char* pSettingsName, audHeap* pSampleHeap, audHeap* pDriverHeap) {
    if (m_isEnabled) {
        audDriver_Start(packetSize, pSettingsName, pSampleHeap, pDriverHeap);
    }
    if (!g_audDriverStarted) {
        m_isEnabled = false;
    }
    if (m_isEnabled) {
        audDriver_Reset();
    }

    const bool hasArgument = g_audPathArgument && g_audPathArgument[0] != '\0';
    const char* const pRoot = hasArgument ? g_audPathArgument : "$/";
    char aBankPath[256];
    std::strcpy(aBankPath, pRoot);
    std::strcat(aBankPath, "AUDIO/X360BANKS/");
    char aStreamPath[256];
    std::strcpy(aStreamPath, pRoot);
    std::strcat(aStreamPath, "AUDIO/X360BANKS/");

    g_pAudBankMgr = new audBankMgr;
    g_audBankPath = rage_strDuplicate(aBankPath);

    g_audReverbVolume = 0.0f;
    g_audControls = nullptr;
    g_audDefaultGroup = nullptr;
    audVoiceSfx::CreateVoices(g_audNumSfx);
    audVoiceStream::CreateVoices(g_audNumStreams, aStreamPath);
    g_audDefaultGroup = new audControlGroup(true, "Default");

    g_audHandles3d = g_audDriverSettings.m_handles3d;
    g_audHandlesAttenuation = g_audDriverSettings.m_handlesAttenuation;
    g_audHandlesDoppler = g_audDriverSettings.m_handlesDoppler;
    g_audHandlesGroups = g_audDriverSettings.m_handlesGroups;
}

/** audControlMgr::Update @ 0x82160518 | size: 0x60 */
void audControlMgr::Update() {
    UpdateControls();
    g_audForceSpatialUpdate = false;
    if (m_isEnabled && g_audDriverStarted) {
        audDriver_Flush(false);
        audDriver_UpdateVoiceStates();
    }
}

/** audControlMgr::UpdateControls @ 0x82161610 | size: 0xEC */
void audControlMgr::UpdateControls() {
    audControl* pControl = g_audControls;
    while (pControl) {
        audControl* const pNext = pControl->m_pNext;
        pControl->Update();
        pControl = pNext;
    }

    static bool s_isFirstUpdate = true;  // @ 0x825D4FB4
    if (s_isFirstUpdate && audIsEnabled()) {
        const uint32_t level = 0;
        audDriver_Send(kAudCommandSystem, 0x100C, &level, 1);
        s_isFirstUpdate = false;
    }
    for (audControlGroup* pGroup = g_audControlGroups; pGroup; pGroup = pGroup->m_pNext) {
        pGroup->m_changes = 0;
    }
    audVoiceStream::ReclaimStopped();
}

/** audControlMgr::PauseAll @ 0x82160578 | size: 0x4C — pauses the groups. */
void audControlMgr::PauseAll() {
    for (audControlGroup* pGroup = g_audControlGroups; pGroup; pGroup = pGroup->m_pNext) {
        pGroup->SetPaused(true);
    }
}

/** audControlMgr::ResumeAll @ 0x821605C8 | size: 0x4C — resumes the groups. */
void audControlMgr::ResumeAll() {
    for (audControlGroup* pGroup = g_audControlGroups; pGroup; pGroup = pGroup->m_pNext) {
        pGroup->SetPaused(false);
    }
}

/** audControlMgr::StopExcept @ 0x82160618 | size: 0x80 — stops the controls of all other groups. */
void audControlMgr::StopExcept(const audControlGroup* pGroup) {
    if (!audIsEnabled()) {
        return;
    }
    audControl* pControl = g_audControls;
    while (pControl) {
        audControl* const pNext = pControl->m_pNext;
        if (pControl->m_pGroup != pGroup) {
            pControl->Stop();
        }
        pControl = pNext;
    }
}

}  // namespace rage
