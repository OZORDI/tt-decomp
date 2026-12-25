/**
 * dcam_polar_cam.cpp — Debug camera that orbits a target
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "dcam_polar_cam.hpp"

#include <cmath>
#include <cstring>

#if defined(_MSC_VER)
#include <malloc.h>
#else
#define alloca __builtin_alloca
#endif

#include "graphics/grc_device.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/math/refined_estimate.hpp"
#include "rage/math/scaled_sum.hpp"

using rage::cmVec4;

struct phMat44;
void  ph_BuildRotationMatrixX(void* outMatrix, float angle);              // @ 0x820C3F10
void  ph_BuildRotationMatrixY(void* outMatrix, float angle);              // @ 0x820C3F98
void  ph_BuildRotationMatrixZ(void* outMatrix, float angle);              // @ 0x820C4020
void  Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);      // @ 0x820C3BC8

// Draws text with a shadow and returns the y of the next line. In rage/data/rage_dat.cpp.
int DrawDebugText(int x, int y, const char* text, uint32_t color);  // @ 0x8227DEC0

/** SafeAcos @ 0x8227DD20 | size: 0x78 */
static float SafeAcos(float x) {
    if (x > -1.0f) {
        return x < 1.0f ? std::acos(x) : 0.0f;
    }
    return 3.1415927f;
}

/** dcamPolarCam::dcamPolarCam @ 0x8227DFD8 | size: 0x16C — 10 units from the origin, slightly above */
dcamPolarCam::dcamPolarCam() : m_buttons() {
    m_zUp = false;
    m_reservedAxis = {0.0f, 1.0f, 0.0f, 0.0f};
    SetPolar({0.0f, 0.0f, 0.0f, 0.0f}, 10.0f, 0.0f, 0.1f);
}

/** dcamPolarCam::SetPolar @ 0x823F6920 | size: 0x680 — also makes the values the defaults. */
void dcamPolarCam::SetPolar(const cmVec4& target, float distance, float azimuth, float incline) {
    enum Source { kKeyboard = 0, kPad = 6 };
    struct Mapping {
        Source   m_source;
        uint32_t m_parameter;      // the bit of a button of the pad, or the scan code of a key
        Button   m_button;
    };
    static const Mapping kMappings[] = {
        {kPad, 0x0008, kMoveAway},
        {kPad, 0x0004, kMoveCloser},
        {kPad, 0x0100, kFast},
        {kPad, 0x8000, kTurnLeft},
        {kPad, 0x2000, kTurnRight},
        {kPad, 0x1000, kTiltUp},
        {kPad, 0x4000, kTiltDown},
        {kPad, 0x0002, kRaiseTarget},
        {kPad, 0x0001, kLowerTarget},
        {kKeyboard, 0xD2, kMoveAway},      // insert
        {kKeyboard, 0xC9, kMoveCloser},    // page up
        {kKeyboard, 0xD3, kTurnLeft},      // delete
        {kKeyboard, 0xD1, kTurnRight},     // page down
        {kKeyboard, 0xC7, kTiltUp},        // home
        {kKeyboard, 0xCF, kTiltDown},      // end
        {kKeyboard, 0x2A, kPanMode},       // shift
        {kKeyboard, 0x36, kPanMode},
        {kKeyboard, 0x1D, kFast},          // control
        {kKeyboard, 0x9D, kFast},
        {kKeyboard, 0x38, kFaster},        // alt
        {kKeyboard, 0xB8, kFaster},
    };

    m_distance = m_defaultDistance = distance;
    m_azimuth = m_defaultAzimuth = azimuth;
    m_incline = m_defaultIncline = incline;
    m_target = m_defaultTarget = target;
    m_followAzimuth = 0.0f;
    m_moveSpeed = 10.0f;
    m_turnSpeed = 2.0f;
    m_followRate = 0.05f;
    m_pTrackPosition = nullptr;
    m_pFollowAxis = nullptr;
    m_isTargetTurning = false;
    m_acceptsInput = true;
    m_matrix.m_aRows[0] = {1.0f, 0.0f, 0.0f, m_matrix.m_aRows[0].w};
    m_matrix.m_aRows[1] = {0.0f, 1.0f, 0.0f, m_matrix.m_aRows[1].w};
    m_matrix.m_aRows[2] = {0.0f, 0.0f, 1.0f, m_matrix.m_aRows[2].w};
    m_matrix.m_aRows[3] = {};

    m_mapper.m_count = 0;
    for (const Mapping& mapping : kMappings) {
        m_mapper.Add(mapping.m_source, mapping.m_parameter, &m_buttons[mapping.m_button]);
    }
    UpdateMatrix();
}

/** dcamPolarCam::LookAt @ 0x823F6FA0 | size: 0x170 */
void dcamPolarCam::LookAt(const cmVec4* pPosition, const cmVec4* pTarget) {
    constexpr float kHalfPi = 1.5707964f;                    // @ 0x8202CFF0

    const cmVec4 offset = *pPosition - *pTarget;
    const float distance = rage::RefinedLength(cmDot3(offset, offset));
    const float forward = m_zUp ? offset.y : offset.z;
    const float up = m_zUp ? offset.z : offset.y;
    const float azimuth = std::acos(forward / std::sqrt(offset.x * offset.x + forward * forward));
    const float incline = kHalfPi - std::acos(up / distance);
    SetPolar(*pTarget, distance, azimuth, incline);
}

/** dcamPolarCam::Update @ 0x823F7700 | size: 0xD0 */
bool dcamPolarCam::Update(float deltaTime) {
    const bool isChanged = m_acceptsInput && ProcessInput(deltaTime);
    if (m_pFollowAxis != nullptr) {
        const float wanted = std::atan2(m_pFollowAxis->x, m_zUp ? m_pFollowAxis->y : m_pFollowAxis->z);
        const float rate = std::pow(m_followRate, deltaTime * 60.0f);
        const float difference = Angle_Wrap(wanted - m_followAzimuth);
        m_followAzimuth = Angle_Wrap(rate * difference + m_followAzimuth);
    }
    UpdateMatrix();
    return isChanged;
}

/** dcamPolarCam::BuildMatrix @ 0x823F7A10 | size: 0xF8 */
void dcamPolarCam::BuildMatrix(float distance, float azimuth, float incline, rage::cmMatrix34* pMatrix) const {
    pMatrix->m_aRows[0] = {1.0f, 0.0f, 0.0f, pMatrix->m_aRows[0].w};
    pMatrix->m_aRows[1] = {0.0f, 1.0f, 0.0f, pMatrix->m_aRows[1].w};
    pMatrix->m_aRows[2] = {0.0f, 0.0f, 1.0f, pMatrix->m_aRows[2].w};
    pMatrix->m_aRows[3] = {};

    rage::cmMatrix34 rotation;
    phMat44* const pResult = reinterpret_cast<phMat44*>(pMatrix);
    const phMat44* const pRotation = reinterpret_cast<const phMat44*>(&rotation);
    ph_BuildRotationMatrixX(&rotation, -incline);
    Matrix_MultiplyColumns(pResult, pRotation);
    if (m_zUp) {
        ph_BuildRotationMatrixZ(&rotation, azimuth);
    } else {
        ph_BuildRotationMatrixY(&rotation, azimuth);
    }
    Matrix_MultiplyColumns(pResult, pRotation);
    pMatrix->m_aRows[3] = pMatrix->m_aRows[2] * distance;
}

/** dcamPolarCam::UpdateMatrix @ 0x823F7880 | size: 0x18C */
void dcamPolarCam::UpdateMatrix() {
    BuildMatrix(m_distance, m_followAzimuth + m_azimuth, m_incline, &m_matrix);
    cmVec4& position = m_matrix.m_aRows[3];
    position = position + m_target;
    if (m_pTrackPosition != nullptr) {
        position = position + *m_pTrackPosition;
        if (m_isTargetTurning) {
            position = position - m_target;
            const cmVec4* const pAxes = m_matrix.m_aRows;
            const float x = m_target.x * pAxes[0].x + m_target.y * pAxes[1].x + m_target.z * pAxes[2].x;
            const float y = m_target.x * pAxes[0].y + m_target.y * pAxes[1].y + m_target.z * pAxes[2].y;
            const float z = m_target.x * pAxes[0].z + m_target.y * pAxes[1].z + m_target.z * pAxes[2].z;
            position = position + cmVec4{x, y, z, x};     // the w of a position has no meaning; it gets x here
        }
    }

    rage::cmMatrix34 inverse;
    Matrix_Invert(&inverse.m_aRows[0].x, &m_matrix.m_aRows[0].x);
    for (int row = 0; row < 4; ++row) {
        m_view[row][0] = inverse.m_aRows[row].x;
        m_view[row][1] = inverse.m_aRows[row].y;
        m_view[row][2] = inverse.m_aRows[row].z;
        m_view[row][3] = row == 3 ? 1.0f : 0.0f;
    }
}

bool dcamPolarCam::IsActive(Button button) const {
    const ButtonState& state = m_buttons[button];
    return (state.m_flip ^ state.m_current) > 0x7F;
}

/**
 * dcamPolarCam::ProcessInput @ 0x823F7128 | size: 0x5D8
 *
 * Normally the buttons turn, tilt and zoom the camera and raise its target.
 * In pan mode they move the target instead: sideways along the x axis of the
 * camera, up and down, and forwards along its z axis made horizontal.
 */
bool dcamPolarCam::ProcessInput(float deltaTime) {
    float turn = m_turnSpeed * deltaTime;
    float move = m_moveSpeed * deltaTime;

    m_mapper.Update();

    if (IsActive(kFast)) {
        turn *= 2.0f;
        move *= 10.0f;
    } else if (IsActive(kFaster)) {
        turn *= 4.0f;
        move *= 100.0f;
    }

    bool changed = false;
    float& targetHeight = m_zUp ? m_target.z : m_target.y;

    if (IsActive(kPanMode)) {
        if (IsActive(kTurnLeft)) {
            m_target = rage::AddScaled(m_target, m_matrix.m_aRows[0], -move);
            changed = true;
        }
        if (IsActive(kTurnRight)) {
            m_target = rage::AddScaled(m_target, m_matrix.m_aRows[0], move);
            changed = true;
        }
        if (IsActive(kTiltUp)) {
            targetHeight += move;
            changed = true;
        }
        if (IsActive(kTiltDown)) {
            targetHeight -= move;
            changed = true;
        }
        if (!IsActive(kMoveCloser) && !IsActive(kMoveAway)) {
            return changed;
        }

        // y is cleared even when z is up. The original guards the reciprocal
        // square root of a zero length with constants set at run time
        // (0x82606750, 0x82619BF0), taken here to leave the direction zero.
        cmVec4 direction = m_matrix.m_aRows[2];
        direction.y = 0.0f;
        const float lengthSquared = direction.x * direction.x + direction.z * direction.z;
        const float scale = rage::RefinedInverseRoot(lengthSquared);
        const float amount = IsActive(kMoveCloser) ? -move : move;
        direction.x *= scale;
        direction.y *= scale;
        direction.z *= scale;
        direction.w *= scale;
        m_target = rage::AddScaled(m_target, direction, amount);
        return true;
    }

    if (IsActive(kRaiseTarget)) {
        targetHeight += move;
        changed = true;
    }
    if (IsActive(kLowerTarget)) {
        targetHeight -= move;
        changed = true;
    }
    if (IsActive(kMoveAway)) {
        m_distance += move;
        changed = true;
    }
    if (IsActive(kMoveCloser)) {
        m_distance -= move;
        changed = true;
    }
    if (IsActive(kTurnLeft)) {
        m_azimuth -= turn;
        changed = true;
    }
    if (IsActive(kTurnRight)) {
        m_azimuth += turn;
        changed = true;
    }
    if (IsActive(kTiltUp)) {
        m_incline += turn;
        changed = true;
    }
    if (IsActive(kTiltDown)) {
        m_incline -= turn;
        changed = true;
    }
    return changed;
}

/**
 * dcamPolarCam::SetMatrix @ 0x8227E1A8 | size: 0x160
 *
 * Puts the camera at a matrix, with the target at the default distance in front of it.
 */
void dcamPolarCam::SetMatrix(const rage::cmMatrix34* pMatrix) {
    const cmVec4& xAxis = pMatrix->m_aRows[0];
    const cmVec4& yAxis = pMatrix->m_aRows[1];
    const cmVec4& zAxis = pMatrix->m_aRows[2];

    m_matrix = *pMatrix;
    m_isTargetTurning = false;
    if (m_pTrackPosition != nullptr) {
        m_matrix.m_aRows[3] = m_matrix.m_aRows[3] - *m_pTrackPosition;
    }

    m_distance = m_defaultDistance;
    m_followAzimuth = 0.0f;
    m_target = rage::AddScaled(pMatrix->m_aRows[3], zAxis, -m_defaultDistance);

    m_azimuth = SafeAcos(xAxis.x);
    if (m_zUp ? xAxis.y < 0.0f : xAxis.z > 0.0f) {
        m_azimuth = -m_azimuth;
    }

    if (m_zUp) {
        m_incline = -SafeAcos(zAxis.z);
    } else {
        m_incline = -SafeAcos(yAxis.y);
        if (zAxis.y > 0.0f) {
            m_incline = -m_incline;
        }
    }
}

/**
 * dcamPolarCam::FrameSphere @ 0x823F77D0 | size: 0xAC
 *
 * Targets a sphere from twice its radius. The distance is measured along the
 * z axis of the matrix, so a negative radius gives a positive distance too.
 */
void dcamPolarCam::FrameSphere(const dcamSphere* pSphere) {
    const cmVec4 center = pSphere->m_center;
    const cmVec4 position = rage::AddScaled(center, m_matrix.m_aRows[2], pSphere->m_radius * 2.0f);
    const cmVec4 offset = position - center;
    m_distance = rage::RefinedLength(cmDot3(offset, offset));
    m_target = center;
}

static uint32_t GetTextColor(float opacity) {
    return static_cast<uint32_t>(static_cast<int32_t>(opacity * 255.0f)) << 24 | 0xFFFFFF;
}

/** dcamPolarCam::DrawHelp @ 0x823F7B08 | size: 0x11C */
void dcamPolarCam::DrawHelp(int x, int y, float opacity) {
    grcBeginScreenSpace();
    const uint32_t color = GetTextColor(opacity);
    y = DrawDebugText(x, y, "L1 & R1: zoom in/out", color);
    y = DrawDebugText(x, y, "L2 & R2: up/down", color);
    y = DrawDebugText(x, y, "lLeft & lRight: azimuth left/right", color);
    DrawDebugText(x, y, "lUp & lDown: incline left/right", color);

    grcEndScreenSpace();
}

/** dcamPolarCam::DrawTitle @ 0x8227DD98 | size: 0x124 — the name, underlined with dashes. */
void dcamPolarCam::DrawTitle(int x, int y, float opacity) {
    const uint32_t color = GetTextColor(opacity);
    y = DrawDebugText(x, y, GetName(), color);
    const char* const pName = GetName();
    const int length = pName != nullptr ? static_cast<int>(std::strlen(pName)) : 0;
    char* const pUnderline = static_cast<char*>(alloca(length + 1));
    for (int i = 0; i < length; ++i) {
        pUnderline[i] = '-';
    }
    pUnderline[length] = '\0';
    DrawDebugText(x, y, pUnderline, color);
}
