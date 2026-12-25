/**
 * aud_control3d.cpp — audControl3d and the listeners
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "aud_control.hpp"

#include <cmath>
#include <cstring>

extern "C" float g_cm_frameRate;  // @ 0x825CAEC4  1 / frame time

namespace rage {

audListener g_audListeners[audListener::kMaxListeners];
int32_t     g_audNumListeners = 0;
bool        g_audHasListenerMoved = false;
bool        g_audForceSpatialUpdate = false;  // Only cleared in the original; no code sets it.

static constexpr float kPanStep = 0.02f;               // @ 0x825C8138  smaller changes of the pan are ignored
static constexpr float kDopplerStep = 0.001f;          // @ 0x8202D168
static constexpr float kMinimumPanDistance = 1e-6f;    // @ 0x82079B10
static constexpr float kSpeedOfSound = 330.0f;         // @ 0x8202D9A0

static audVector operator-(const audVector& a, const audVector& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

static float Dot(const audVector& a, const audVector& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// The original refines an estimate of the inverse square root, so its result differs in the last bits.
static float GetDistance(const audVector& a, const audVector& b) {
    const audVector offset = a - b;
    return std::sqrt(Dot(offset, offset));
}

static bool IsEqual(const audVector& a, const audVector& b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

/** Compares two matrices; one equal row is enough for false. @ 0x82160698 | size: 0xC8 */
static bool DoAllRowsDiffer(const audMatrix& a, const audMatrix& b) {
    return !IsEqual(a.m_aAxes[0], b.m_aAxes[0]) && !IsEqual(a.m_aAxes[1], b.m_aAxes[1]) &&
           !IsEqual(a.m_aAxes[2], b.m_aAxes[2]) && !IsEqual(a.m_position, b.m_position);
}

// ── audListener ──────────────────────────────────────────────────────────────────────────────────────────────────────

// Does not set the unused components of the axes. Inlined in the original.
void audMatrix::SetIdentity() {
    for (int32_t i = 0; i < 3; ++i) {
        m_aAxes[i].x = i == 0 ? 1.0f : 0.0f;
        m_aAxes[i].y = i == 1 ? 1.0f : 0.0f;
        m_aAxes[i].z = i == 2 ? 1.0f : 0.0f;
    }
    m_position = {};
}

/** audListener::Reset @ 0x821613C8 | size: 0xBC */
void audListener::Reset() {
    m_position = {};
    m_previousPosition = {};
    m_matrix.SetIdentity();
    m_reservedMatrix.SetIdentity();
    m_isDopplerDisabled = false;
}

/**
 * audListener::Add @ 0x82160EE8 | size: 0x1CC
 *
 * Adds a listener for this frame; a fifth one starts again at the first. The position, which replaces that of the
 * matrix for distances, is optional. The original has a third parameter that it does not use. It compares the matrix
 * with the copy it has just stored, so that comparison has no effect unless every row contains NaN.
 */
void audListener::Add(const audMatrix& matrix, const audVector* pPosition) {
    if (!audIsEnabled()) {
        return;
    }
    const int32_t index = g_audNumListeners < kMaxListeners ? g_audNumListeners : 0;

    if (g_audHandles3d) {
        uint32_t aParams[10] = {static_cast<uint32_t>(index)};
        static constexpr size_t kVectorSize = 3 * sizeof(float);
        std::memcpy(&aParams[1], &matrix.m_position, kVectorSize);
        std::memcpy(&aParams[4], &matrix.m_aAxes[2], kVectorSize);
        std::memcpy(&aParams[7], &matrix.m_aAxes[1], kVectorSize);
        audDriver_Send(kAudCommandSystem, kAudSystemSetListener, aParams, 10);
    }

    audListener& listener = g_audListeners[index];
    listener.m_matrix = matrix;
    listener.m_position = pPosition ? *pPosition : matrix.m_position;
    listener.m_isDopplerDisabled = false;
    g_audHasListenerMoved = DoAllRowsDiffer(listener.m_matrix, matrix) ||
                            (pPosition && !IsEqual(listener.m_previousPosition, *pPosition));
    g_audNumListeners = index + 1;
}

// ── audControl3d ─────────────────────────────────────────────────────────────────────────────────────────────────────

/** audControl3d::audControl3d @ 0x821607A0 | size: 0xA8 */
audControl3d::audControl3d() {
    m_changes |= kAudChangeDistances;
}

/** audControl3d::~audControl3d, deleting destructor @ 0x82160848 | size: 0x5C — only that of audControl. */
audControl3d::~audControl3d() = default;

/** audControl3d::Update @ 0x821608A8 | size: 0x100 */
void audControl3d::Update() {
    if (!m_isDone) {
        constexpr uint32_t kSpatialChanges = kAudChangePosition | kAudChangeDistances | kAudChangeRolloff;
        if ((m_changes & kSpatialChanges) || g_audHasListenerMoved || g_audForceSpatialUpdate) {
            UpdateSpatial();
        }
        if (m_state == kAudControlStopped && m_pEntry && m_pEntry->m_restartWhenAudible && GetVolume() >= kAudSilence) {
            audControl::Play();
        }
        audControl::Update();
    }
    m_previousPosition = m_position;
}

/** audControl3d::Play @ 0x821609E0 | size: 0xF8 */
void audControl3d::Play() {
    UpdateSpatial();
    Link();
    if (GetDirectVolume() >= kAudSilence) {
        m_isDone = false;
        audControl::Play();
        if (g_audHandles3d) {
            m_changes |= kAudChangePosition;
        }
    } else {
        m_isDone = !(m_pEntry && m_pEntry->m_restartWhenAudible);
    }
}

/** audControl3d::Stop @ 0x82160AD8 | size: 0x4C */
void audControl3d::Stop() {
    audControl::Stop();
    m_isDone = true;
    if (m_isLinked) {
        Unlink();
    }
}

/** audControl3d::ApplyChanges @ 0x82160B28 | size: 0x16C */
void audControl3d::ApplyChanges(uint32_t changes) {
    audControl::ApplyChanges(changes);
    if (!g_audHandles3d || !m_pVoice) {
        return;
    }

    if (changes & kAudChangePosition) {
        if (g_audNumListeners == 0) {
            m_pVoice->SetRelativePosition(m_position.x, m_position.y, m_position.z);
        } else if (g_audNumListeners <= g_audDriverSettings.m_numListeners) {
            m_pVoice->SetPosition(m_position.x, m_position.y, m_position.z);
        } else {
            const audMatrix& matrix = g_audListeners[m_listener < g_audNumListeners ? m_listener : 0].m_matrix;
            const audVector offset = m_position - matrix.m_position;
            m_pVoice->SetRelativePosition(Dot(matrix.m_aAxes[0], offset), Dot(matrix.m_aAxes[1], offset),
                                          Dot(matrix.m_aAxes[2], offset));
        }
    }
    if (changes & kAudChangeDistances) {
        m_pVoice->SetDistances(m_minimumDistance, m_maximumDistance);
    }
}

/** audControl3d::GetPitch @ 0x82160EC0 | size: 0x28 */
float audControl3d::GetPitch() const {
    return g_audHandlesDoppler ? m_pitch : m_dopplerPitch * m_pitch;
}

/** audControl3d::IsActive @ 0x821609A8 | size: 0x34 */
bool audControl3d::IsActive() const {
    return audIsEnabled() && !m_isDone;
}

/** audControl3d::SetPosition @ 0x82160C98 | size: 0x6C — a position equal to that of the last frame is ignored. */
void audControl3d::SetPosition(const audVector& position) {
    if (!IsEqual(m_previousPosition, position)) {
        m_position = position;
        m_changes |= kAudChangePosition;
    }
}

/** audControl3d::UpdateSpatial @ 0x82160D08 | size: 0x1A4 — updates the values that depend on the nearest listener. */
void audControl3d::UpdateSpatial() {
    if (g_audNumListeners == 0) {
        g_audListeners[0].Reset();
    }

    m_listener = 0;
    audVector offset = m_position - g_audListeners[0].m_position;
    float nearest = Dot(offset, offset);
    for (int32_t i = 1; i < g_audNumListeners; ++i) {
        offset = m_position - g_audListeners[i].m_position;
        const float distanceSquared = Dot(offset, offset);
        if (distanceSquared < nearest) {
            nearest = distanceSquared;
            m_listener = i;
        }
    }

    float attenuation = 0.0f;
    float pan = 0.0f;
    if (nearest <= m_cullDistanceSquared) {
        ComputeSpatial(g_audListeners[m_listener], m_position, attenuation, pan);
    }
    if (attenuation != m_attenuation) {
        m_attenuation = attenuation;
        m_changes |= kAudChangeVolume;
    }
    if (!g_audHandles3d) {
        pan = audClampPan(pan);
        if (pan < m_pan - kPanStep || pan > m_pan + kPanStep) {
            m_pan = pan;
            m_changes |= kAudChangePan;
        }
    }
}

/**
 * audControl3d::ComputeSpatial @ 0x821610B8 | size: 0x30C
 *
 * Computes the attenuation and the pan, and updates m_dopplerPitch. Everything that the driver does itself is skipped.
 */
void audControl3d::ComputeSpatial(const audListener& listener, const audVector& position, float& attenuation,
                                  float& pan) {
    const float distance = GetDistance(listener.m_position, position);

    if (g_audHandlesAttenuation || distance <= m_minimumDistance) {
        attenuation = 1.0f;
    } else if (distance >= m_maximumDistance) {
        attenuation = 0.0f;
    } else {
        const float fraction = (distance - m_minimumDistance) / (m_maximumDistance - m_minimumDistance);
        attenuation = std::pow(1.0f - fraction, m_rolloff);
        attenuation = attenuation >= 0.0f ? attenuation : 0.0f;
        attenuation = attenuation >= 1.0f ? 1.0f : attenuation;
    }

    pan = 0.0f;
    if (!g_audHandles3d && distance > kMinimumPanDistance) {
        const float scale = 1.0f / distance;
        const audVector offset = position - listener.m_matrix.m_position;
        const audVector direction = {offset.x * scale, offset.y * scale, offset.z * scale};
        const audVector& right = listener.m_matrix.m_aAxes[0];
        pan = Dot(direction, right);
        if (right.x * direction.z - direction.x * right.z > 0.0f) {
            pan = 2.0f - pan;  // behind the listener
        }
    }

    if (!g_audHandlesDoppler && m_dopplerScale > 0.0f && !listener.m_isDopplerDisabled) {
        const float previousDistance = GetDistance(listener.m_previousPosition, m_previousPosition);
        const float speed = (distance - previousDistance) * (m_dopplerScale * g_cm_frameRate);
        float pitch = kSpeedOfSound / (speed + kSpeedOfSound);
        pitch = pitch >= 0.125f ? pitch : 0.125f;
        pitch = pitch >= 4.0f ? 4.0f : pitch;
        if (std::fabs(m_dopplerPitch - pitch) > kDopplerStep) {
            m_dopplerPitch = pitch;
            m_changes |= kAudChangePitch;
        }
    }
}

}  // namespace rage
