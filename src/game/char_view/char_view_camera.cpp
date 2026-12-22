/**
 * char_view_camera.cpp — camera of the character viewer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "char_view_camera.hpp"

#include <algorithm>
#include <cmath>

#include "rage/misc/rage_cm_types.hpp"

extern float lbl_825CAEB8[];        // @ 0x825CAEB8  frame timer; [2] is the step in seconds, with time warp
extern void* g_pShell;              // @ 0x825EAB30  also holds the display settings
extern void* g_pAudioManager;       // @ 0x82606410  the sound manager

// Registers a field for the XML reader; type 1 is a bool, 6 a float. @ 0x82177B60
extern "C" void RegisterTuningField(void* pParser, int type, const char* pName, void* pField, int unk1,
                                    int unk0);
extern "C" float WrapValueInRange(float value, float minimum, float maximum);   // @ 0x821129D0
extern void audControl_SetGroup(rage::audControl* pControl, rage::audControlGroup* pGroup);  // @ 0x821621B8 (was pg_21B8_g)  sets the group

/** State of one controller, 0x24 bytes. Which stick each byte belongs to follows from their use only. */
struct ControllerInput {
    uint8_t m_unk00[0x0C];
    uint8_t m_rotationStick;        // +0x0C  0 to 255, centre 127.5
    uint8_t m_heightStick;          // +0x0D
    uint8_t m_unk0E;                // +0x0E
    uint8_t m_zoomStick;            // +0x0F
    uint8_t m_unk10[0x14];          // +0x10
};
static_assert(sizeof(ControllerInput) == 0x24, "ControllerInput");
extern ControllerInput lbl_82619AF0[4];     // @ 0x82619AF0

namespace {

constexpr float kFrameTime = 1.0f / 60.0f;      // @ 0x825CAF0C, writable in the original
constexpr float kPi = 3.14159265f;

/** Part of a value's range, at each end, in which its speed is reduced. */
constexpr float kSlowZone = 0.2f;               // @ 0x825C8084
constexpr float kSlowZoneZoomed = 0.3f;         // @ 0x825C4890  added to it for the height at full zoom

struct SoundManagerView {
    uint8_t                m_unk00[0x38];
    rage::audControlGroup* m_pUnk38;            // +0x38
};

/** The upper limit wins if the limits are the wrong way round. */
float Clamp(float value, float minimum, float maximum) {
    return std::min(std::max(value, minimum), maximum);
}

float Lerp(float from, float to, float t) {
    return (to - from) * t + from;
}

/** Stick position from -1 to 1, with a dead zone around the centre. */
float ReadStick(uint8_t raw, float deadZone) {
    const float value = Clamp((static_cast<float>(raw) - 127.5f) * (1.0f / 127.0f), -1.0f, 1.0f);
    if (value > deadZone) {
        return (value - deadZone) / (1.0f - deadZone);
    }
    if (value < -deadZone) {
        return (value + deadZone) / (1.0f - deadZone);
    }
    return 0.0f;
}

/** Limits a speed near the ends of a range; `position` runs from 0 to 1 along it. */
float LimitSpeed(float speed, float maxSpeed, float position, float slowZone) {
    if (position < slowZone) {
        return Clamp(speed, -(position / slowZone * maxSpeed), maxSpeed);
    }
    const float upperZone = 1.0f - slowZone;
    if (position > upperZone) {
        const float depth = upperZone != 1.0f ? (position - upperZone) / (1.0f - upperZone) : 1.0f;
        return Clamp(speed, -maxSpeed, (1.0f - depth) * maxSpeed);
    }
    return speed;
}

}  // namespace

/** charViewCS::charViewCS @ 0x8216BC48 | size: 0xD8 */
charViewCS::charViewCS() {
    // Values of the base constructor @ 0x8216D9B8, which camBaseCS does not set.
    m_matrix = {};
    m_matrix.m_aRows[0].x = m_matrix.m_aRows[1].y = m_matrix.m_aRows[2].z = 1.0f;
    m_matrix50 = m_matrix;
    m_unk9C = 1.2f;
    m_blendGoal = 1.0f;
    m_fieldOfView = 65.0f;
    m_nearClip = 0.25f;
    m_farClip = 150.0f;

    audControl_SetGroup(&m_sound, static_cast<SoundManagerView*>(g_pAudioManager)->m_pUnk38);
    m_sound.SetSound("HUD:CHARVIEW_CAMERA_LP");
}

/** charViewCS::RegisterFields @ 0x8216DBB8 | size: 0xF4 */
void charViewCS::RegisterFields(void* pParser) {
    RegisterTuningField(pParser, 6, "BlendTime", &m_unk9C, 1, 0);
    RegisterTuningField(pParser, 6, "BlendGoal", &m_blendGoal, 1, 0);
    RegisterTuningField(pParser, 6, "CameraFOV", &m_fieldOfView, 1, 0);
    RegisterTuningField(pParser, 6, "CameraNear", &m_nearClip, 1, 0);
    RegisterTuningField(pParser, 6, "CameraFar", &m_farClip, 1, 0);
    RegisterTuningField(pParser, 1, "IgnoreTimeWarp", &m_isTimeWarpIgnored, 1, 0);
}

/** charViewCS::PostLoad @ 0x8216DCB0, a jump to 0x8216DB10 (size 0x74) */
void charViewCS::PostLoad() {
    if (m_pViewport != nullptr) {
        m_pViewport->SetPerspective(
            m_fieldOfView, GetDisplayAspectRatio(static_cast<const displaySettings*>(g_pShell)),
            m_nearClip, m_farClip);
    }
}

/** charViewCS::GetDirectory @ 0x8216DB00 */
const char* charViewCS::GetDirectory() const {
    return "tune/camera";
}

/** charViewCS::GetFileType @ 0x82177840 */
const char* charViewCS::GetFileType() const {
    return "parFileIO";
}

/** charViewCS::Translate @ 0x8216DB88 | size: 0x2C */
void charViewCS::Translate(const rage::cmVec4* pOffset) {
    m_matrix.m_aRows[3] = m_matrix.m_aRows[3] + *pOffset;
    m_matrix50.m_aRows[3] = m_matrix50.m_aRows[3] + *pOffset;
}

float charViewCS::GetTimeStep() const {
    return m_isTimeWarpIgnored ? kFrameTime : lbl_825CAEB8[2];
}

/** 0 at the smallest distance, 1 at the largest. */
float charViewCS::GetZoomFraction() const {
    const CharViewAxis& zoom = m_pSettings->m_axes[CHAR_VIEW_ZOOM];
    if (zoom.m_min == zoom.m_max) {
        return 1.0f;
    }
    return (m_values[CHAR_VIEW_ZOOM] - zoom.m_min) / (zoom.m_max - zoom.m_min);
}

/** charViewCS::ApplyToViewport @ 0x8216BED0 | size: 0x48 */
void charViewCS::ApplyToViewport() {
    for (int i = 0; i < kAllControllers; ++i) {
        if (i == m_controller || m_controller >= kAllControllers) {
            ReadController(i);
        }
    }
}

/** charViewCS::ReadController @ 0x8216BF18 | size: 0x1E4 */
void charViewCS::ReadController(int controller) {
    const ControllerInput& input = lbl_82619AF0[controller];
    const float deadZone = m_pSettings->m_deadZone;

    const float rotation = -ReadStick(input.m_rotationStick, deadZone);
    if (rotation != 0.0f) {
        Accelerate(rotation, CHAR_VIEW_ROTATION);
    }
    const float zoom = ReadStick(input.m_zoomStick, deadZone);
    if (zoom != 0.0f) {
        Accelerate(zoom, CHAR_VIEW_ZOOM);
    }
    const float height = -ReadStick(input.m_heightStick, deadZone);
    if (height != 0.0f) {
        Accelerate(height, CHAR_VIEW_HEIGHT);
    }
}

/** charViewCS::Accelerate @ 0x8216C100 | size: 0x78 */
void charViewCS::Accelerate(float input, int axis) {
    const CharViewAxis& settings = m_pSettings->m_axes[axis];
    const float speed = settings.m_acceleration * GetTimeStep() * input + m_speeds[axis];
    m_speeds[axis] = Clamp(speed, -settings.m_maxSpeed, settings.m_maxSpeed);
}

/** charViewCS::SetView @ 0x8216BD88 | size: 0x144 */
void charViewCS::SetView(View view) {
    m_view = view;
    m_transitionTime = 0.0f;
    for (int i = 0; i < CHAR_VIEW_AXIS_COUNT; ++i) {
        const CharViewAxis& settings = m_pSettings->m_axes[i];
        m_speeds[i] = settings.m_initialSpeed;
        m_values[i] = view == VIEW_NEAR ? settings.m_nearValue : settings.m_farValue;
    }
    m_values[CHAR_VIEW_HEIGHT] = 1.0f;
}

/**
 * charViewCS::StartTransition @ 0x8216C178 | size: 0x88
 *
 * Remembers the current values. The start rotation is moved by a full turn if
 * that brings it closer to its goal, but only upwards.
 */
void charViewCS::StartTransition(View view) {
    m_view = view;
    std::copy(std::begin(m_values), std::end(m_values), std::begin(m_startValues));

    const CharViewAxis& rotation = m_pSettings->m_axes[CHAR_VIEW_ROTATION];
    const float goal = view == VIEW_NEAR ? rotation.m_nearValue : rotation.m_farValue;
    if (std::fabs(m_startValues[CHAR_VIEW_ROTATION] - goal) > kPi) {
        m_startValues[CHAR_VIEW_ROTATION] += 2.0f * kPi;
    }
}

/** Moves every value by its speed and slows it down. Part of Update @ 0x8216C200. */
void charViewCS::UpdateValues(float timeStep) {
    for (int i = 0; i < CHAR_VIEW_AXIS_COUNT; ++i) {
        const CharViewAxis& settings = m_pSettings->m_axes[i];
        if (settings.m_limit == CharViewAxis::kClamp) {
            float slowZone = kSlowZone;
            float maxSpeed = settings.m_maxSpeed;
            float minimum = settings.m_min;
            float maximum = settings.m_max;
            if (i == CHAR_VIEW_HEIGHT) {
                const float zoom = rage::cmEaseIn(GetZoomFraction());
                slowZone = zoom * kSlowZoneZoomed + kSlowZone;
                maxSpeed = Lerp(settings.m_maxSpeed, settings.m_zoomedMaxSpeed, zoom);
                minimum = 0.0f;
                maximum = 1.0f;
            }
            const float position =
                minimum == maximum ? 1.0f : (m_values[i] - minimum) / (maximum - minimum);
            m_speeds[i] = LimitSpeed(m_speeds[i], maxSpeed, position, slowZone);
        }
        m_values[i] += m_speeds[i] * timeStep;
        m_speeds[i] *= settings.m_friction;
    }
}

/**
 * charViewCS::Update @ 0x8216C200 | size: 0x510
 *
 * The far view does not move. A transition only waits: nothing between the two
 * views is shown by this camera.
 */
void charViewCS::Update() {
    const float timeStep = GetTimeStep();
    if (m_view == VIEW_NEAR) {
        UpdateValues(timeStep);
    } else if (m_view == VIEW_TO_NEAR || m_view == VIEW_TO_FAR) {
        if (m_transitionTime < m_pSettings->m_viewTransTimer) {
            m_transitionTime += timeStep;
        } else {
            SetView(m_view == VIEW_TO_NEAR ? VIEW_NEAR : VIEW_FAR);
        }
    }

    if (m_view == VIEW_NEAR) {
        for (int i = 0; i < CHAR_VIEW_AXIS_COUNT; ++i) {
            const CharViewAxis& settings = m_pSettings->m_axes[i];
            if (settings.m_limit == CharViewAxis::kWrap) {
                m_values[i] = WrapValueInRange(m_values[i], settings.m_min, settings.m_max);
            } else if (settings.m_limit == CharViewAxis::kClamp && i != CHAR_VIEW_HEIGHT) {
                m_values[i] = Clamp(m_values[i], settings.m_min, settings.m_max);
            }
        }
    }

    const float zoom = GetZoomFraction();
    const CharViewAxis& fieldOfView = m_pSettings->m_axes[CHAR_VIEW_FOV];
    const CharViewAxis& nearClip = m_pSettings->m_axes[CHAR_VIEW_NEAR_CLIP];
    const CharViewAxis& farClip = m_pSettings->m_axes[CHAR_VIEW_FAR_CLIP];
    m_fieldOfView = Lerp(fieldOfView.m_min, fieldOfView.m_max, zoom);
    m_nearClip = Lerp(nearClip.m_min, nearClip.m_max, zoom);
    m_farClip = Lerp(farClip.m_min, farClip.m_max, zoom);
    PostLoad();

    UpdateSound();
    UpdateMatrix();
}

/**
 * Places the camera, looking along +Z at the character. Part of Update @ 0x8216C200.
 *
 * The range of the height widens or narrows with the zoom.
 */
void charViewCS::UpdateMatrix() {
    // The original makes the half turn with the general function for Euler
    // angles @ 0x8214D4F0, from (-0, pi, 0).
    const float sine = std::sin(kPi);
    const float cosine = std::cos(kPi);
    rage::cmMatrix34 matrix;
    matrix.m_aRows[0] = {cosine, 0.0f, -sine, 0.0f};
    matrix.m_aRows[1] = {0.0f, 1.0f, 0.0f, 0.0f};
    matrix.m_aRows[2] = {sine, 0.0f, cosine, 0.0f};

    rage::cmVec4 position = matrix.m_aRows[2] * m_values[CHAR_VIEW_ZOOM];
    if (m_pTarget != nullptr) {
        position = position + m_pTarget->m_aRows[3];
    }

    const charViewData::CharacterHeight& character = *m_pSettings->m_ppHeights[m_pSettings->m_character];
    const CharViewAxis& height = m_pSettings->m_axes[CHAR_VIEW_HEIGHT];
    const float zoom = GetZoomFraction();
    const float lowest = Lerp(height.m_min, height.m_zoomedMin, zoom);
    const float highest = Lerp(height.m_max + character.m_maxHeightOffset, height.m_zoomedMax, zoom);
    position.x += m_values[CHAR_VIEW_OFFSET];
    position.y += Lerp(lowest, highest, m_values[CHAR_VIEW_HEIGHT]);
    if (m_view == VIEW_FAR || m_view == VIEW_TO_NEAR) {
        position.y += character.m_farViewHeightOffset;
    }

    matrix.m_aRows[3] = position;
    m_matrix = matrix;
}

/**
 * charViewCS::UpdateSound @ 0x8216C710 | size: 0x10C
 *
 * Plays the motor sound while the camera moves fast enough in the near view.
 */
void charViewCS::UpdateSound() {
    bool isMoving = false;
    if (m_view == VIEW_NEAR) {
        const float speed = std::fabs(m_speeds[CHAR_VIEW_ZOOM]) + std::fabs(m_speeds[CHAR_VIEW_ROTATION]) +
                            std::fabs(m_speeds[CHAR_VIEW_HEIGHT]);
        isMoving = speed > m_pSettings->m_minAudioMotorSpeed;
    }
    if (isMoving && !m_sound.IsActive()) {
        m_sound.Play();
    } else if (!isMoving && m_sound.IsActive()) {
        m_sound.Stop();
    }
}
