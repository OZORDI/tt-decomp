/**
 * aud_control_pool.cpp — audControlPool and the owners of its controls
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "aud_control_pool.hpp"

#include <cmath>

extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in this build

namespace rage {

// ── Owners ───────────────────────────────────────────────────────────────────────────────────────────────────────────

/**
 * audControlWrapper::~audControlWrapper @ 0x823F7C28 | size: 0x5C, with the deleting destructors 0x823F7C88 | size: 0x50
 * and, for arrays, 0x823F8138 | size: 0xD0
 */
audControlWrapper::~audControlWrapper() {
    delete m_pControl;
    m_pControl = nullptr;
}

/** audControl2dWrapper::audControl2dWrapper @ 0x823F7D60 | size: 0x88 */
audControl2dWrapper::audControl2dWrapper() : audControlWrapper(nullptr) {
    m_pControl = new audControl;
}

/** audControl3dWrapper::audControl3dWrapper @ 0x823F7CD8 | size: 0x88 */
audControl3dWrapper::audControl3dWrapper() : audControlWrapper(nullptr) {
    m_pControl = new audControl3d;
}

// ── audWrapperList, inlined in the original ──────────────────────────────────────────────────────────────────────────

audWrapperList::~audWrapperList() {
    if (m_capacity != 0) {
        delete[] m_ppItems;
    }
}

void audWrapperList::Reserve(uint16_t capacity) {
    m_ppItems = new audControlWrapper*[capacity];
    m_capacity = capacity;
}

void audWrapperList::RemoveAt(int32_t index) {
    for (int32_t i = index; i < m_count - 1; ++i) {
        m_ppItems[i] = m_ppItems[i + 1];
    }
    --m_count;
}

// ── audControlPool ───────────────────────────────────────────────────────────────────────────────────────────────────

/**
 * audControlPool::audControlPool @ 0x823F7DE8 | size: 0x34C
 *
 * The only call passes 15 and 25, and the compiler has put these numbers into the original.
 */
audControlPool::audControlPool(int32_t num2d, int32_t num3d)
    : m_p2dWrappers(new audControl2dWrapper[num2d]), m_p3dWrappers(new audControl3dWrapper[num3d]) {
    m_unused2d.Reserve(static_cast<uint16_t>(num2d));
    m_used2d.Reserve(static_cast<uint16_t>(num2d));
    m_unused3d.Reserve(static_cast<uint16_t>(num3d));
    m_used3d.Reserve(static_cast<uint16_t>(num3d));
    for (int32_t i = 0; i < num2d; ++i) {
        m_unused2d.Push(&m_p2dWrappers[i]);
    }
    for (int32_t i = 0; i < num3d; ++i) {
        m_unused3d.Push(&m_p3dWrappers[i]);
    }
}

/** audControlPool::~audControlPool @ 0x823F8208 | size: 0x104 */
audControlPool::~audControlPool() {
    delete[] m_p2dWrappers;
    m_p2dWrappers = nullptr;
    delete[] m_p3dWrappers;
    m_p3dWrappers = nullptr;
}

/**
 * audControlPool::Get @ 0x823F8310 | size: 0x294
 *
 * Returns an unused control with default settings, or null. isAutoReleased: the pool takes the control back when its
 * sound has ended.
 */
audControl* audControlPool::Get(bool is3d, bool isAutoReleased) {
    static constexpr uint32_t kMaxWarnings = 5;
    static constexpr float kPitchTolerance = 0.001f;

    if ((is3d ? m_unused3d : m_unused2d).m_count == 0) {
        static uint32_t s_num3dWarnings = 0;  // @ 0x8271A840
        static uint32_t s_num2dWarnings = 0;  // @ 0x8271A844
        if (is3d) {
            if (s_num3dWarnings++ < kMaxWarnings) {
                rage_DebugLog("[audControlPool] Out of 3d audio controls!");
            }
        } else if (s_num2dWarnings++ < kMaxWarnings) {
            rage_DebugLog("[audControlPool] Out of 2d audio controls!");
        }
        return nullptr;
    }

    audControlWrapper* const pWrapper = (is3d ? m_unused3d : m_unused2d).Pop();
    (is3d ? m_used3d : m_used2d).Push(pWrapper);
    pWrapper->m_isAutoReleased = isAutoReleased;

    audControl* const pControl = pWrapper->m_pControl;
    audControl_SetVolume(pControl, 1.0f);
    if (!is3d) {
        pControl->m_pan = 0.0f;
        pControl->m_changes |= kAudChangePan;
    }
    if (std::fabs(pControl->m_pitch - 1.0f) > kPitchTolerance) {
        pControl->m_pitch = 1.0f;
        pControl->m_changes |= kAudChangePitch;
    }
    pControl->m_reverbVolume = 0.0f;
    pControl->m_effectVolume = 0.0f;
    pControl->m_changes |= kAudChangeReverbVolume | kAudChangeEffectVolume;
    if (is3d) {
        audControl3d* const pControl3d = static_cast<audControl3d*>(pControl);
        pControl3d->m_minimumDistance = 10.0f;
        pControl3d->m_maximumDistance = 100.0f;
        pControl3d->m_cullDistanceSquared = 10000.0f;
        pControl3d->m_dopplerScale = 0.0f;
        pControl->m_changes |= kAudChangeDistances;
    }
    audControl_SetGroup(pControl, g_audDefaultGroup);
    pControl->m_unk38 = 0;
    pControl->m_effect = -1;
    pControl->m_isEffectEnabled = false;
    pControl->m_changes |= kAudChangeEffect;
    return pControl;
}

bool audControlPool::ReleaseFrom(audWrapperList& used, audWrapperList& unused, const audControl* pControl) {
    for (int32_t i = 0; i < used.m_count; ++i) {
        audControlWrapper* const pWrapper = used.m_ppItems[i];
        if (pWrapper->m_pControl == pControl) {
            pWrapper->m_pControl->Stop();
            pWrapper->m_isAutoReleased = false;
            used.RemoveAt(i);
            unused.Push(pWrapper);
            return true;
        }
    }
    return false;
}

/** audControlPool::Release @ 0x823F85A8 | size: 0x1D8 — stops a control and takes it back. */
void audControlPool::Release(audControl* pControl) {
    if (pControl != nullptr) {
        if (pControl->Is3d()) {
            ReleaseFrom(m_used3d, m_unused3d, pControl);
        } else {
            ReleaseFrom(m_used2d, m_unused2d, pControl);
        }
    }
}

void audControlPool::ReleaseStopped(audWrapperList& used, audWrapperList& unused) {
    for (int32_t i = 0; i < used.m_count; ++i) {
        audControlWrapper* const pWrapper = used.m_ppItems[i];
        if (pWrapper->m_isAutoReleased && !pWrapper->m_pControl->IsActive()) {
            pWrapper->m_isAutoReleased = false;
            used.RemoveAt(i);
            --i;
            unused.Push(pWrapper);
        }
    }
}

/** audControlPool::Update @ 0x823F8780 | size: 0x1D4 — takes back the controls whose sound has ended. */
void audControlPool::Update() {
    ReleaseStopped(m_used3d, m_unused3d);
    ReleaseStopped(m_used2d, m_unused2d);
}

}  // namespace rage

// ── Settings of a control ────────────────────────────────────────────────────────────────────────────────────────────

/** audControl_SetGroup @ 0x821621B8 | size: 0x60 — moves the control to another group; pGroup must not be null. */
void audControl_SetGroup(rage::audControl* pControl, rage::audControlGroup* pGroup) {
    if (pControl->m_pGroup != nullptr) {
        pControl->m_pGroup->Release();
    }
    pControl->m_pGroup = pGroup;
    ++pGroup->m_numUsers;
    pControl->m_changes |= rage::kAudChangePause;
}

/** audControl_SetVolume @ 0x82162218 | size: 0xA0 — limits the volume to 0 to 1 and ignores very small changes. */
void audControl_SetVolume(rage::audControl* pControl, float volume) {
    if (std::fabs(volume - pControl->m_volume) < rage::kAudSilence) {
        return;
    }
    if (volume < 0.0f) {
        rage_DebugLog("\033[33maudControl::SetVolume < 0 attempted\033[0m");
        pControl->m_volume = 0.0f;
    } else if (volume > 1.0f) {
        rage_DebugLog("\033[33maudControl::SetVolume > 1 attempted\033[0m");
        pControl->m_volume = 1.0f;
    } else {
        pControl->m_volume = volume;
    }
    pControl->m_changes |= rage::kAudChangeVolume;
}
