/**
 * cm_cam_actions.cpp — Camera actions of the connection machine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The named actions that camera files use, for example H_LookAt or P_Drive.
 * Angles are in radians. A yaw or bearing of zero looks along -z.
 */

#include "cm_cam_actions.hpp"

#include <cmath>

using rage::cmMatrix34;
using rage::cmVec4;

extern "C" void nop_8240E6D0(const char* pFormat, ...);  // debug text, compiled out

static constexpr float kPi     = 3.1415927f;
static constexpr float kHalfPi = 1.5707964f;
static constexpr float kTwoPi  = 6.2831855f;

static const cmVec4 kWorldUp = {0.0f, 1.0f, 0.0f, 0.0f};    // @ 0x825CB7A0

// ── Math helpers ─────────────────────────────────────────────────────────────

/**
 * TransformPoint3x4 @ 0x820E86A8 | size: 0x94
 *
 * Row vector times a 4x3 matrix with 16-byte rows; the last row is the translation.
 */
extern "C" void TransformPoint3x4(float* out, const float* pt, const float* mat) {
    const float x = pt[0], y = pt[1], z = pt[2];
    out[0] = x * mat[0] + (mat[8] * z + mat[4] * y) + mat[12];
    out[1] = y * mat[5] + (mat[1] * x + mat[9] * z) + mat[13];
    out[2] = y * mat[6] + (mat[2] * x + mat[10] * z) + mat[14];
}

/**
 * WrapValueInRange @ 0x821129D0 | size: 0x88
 *
 * Moves a value by whole ranges into [min, max]. Returns it unchanged if max is below min.
 */
extern "C" float WrapValueInRange(float value, float min, float max) {
    if (max < min) {
        return value;
    }
    if (max == min) {
        return min;
    }
    if (value < min) {
        return max - std::fmod(min - value, max - min);
    }
    if (value > max) {
        return std::fmod(value - max, max - min) + min;
    }
    return value;
}

struct phMat44;
void Vector_RotateX(float* vector, float angle);                                  // @ 0x8223AB00
void Vector_RotateY(float* vector, float angle);                                  // @ 0x8223AB70
void Matrix_FromAxisAngle(phMat44* matrix, const float* axis, float angle);       // @ 0x820C3DA0, 3x3 only
void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);               // @ 0x820C3BC8, 3x3 only
void ph_BuildRotationMatrixY(void* outMatrix, float angle);                       // @ 0x820C3F98, 3x3 only

static phMat44* AsPhysicsMatrix(cmMatrix34& matrix) { return reinterpret_cast<phMat44*>(&matrix); }

static float Length(const cmVec4& v) { return std::sqrt(cmDot3(v, v)); }

static cmVec4 Normalize(const cmVec4& v) {
    const float length = Length(v);
    return length != 0.0f ? v * (1.0f / length) : cmVec4{};
}

static cmVec4 Cross(const cmVec4& a, const cmVec4& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x, 0.0f};
}

static cmVec4 RotateAboutAxis(const cmVec4& v, const cmVec4& axis, float angle) {
    cmMatrix34 rotation;
    Matrix_FromAxisAngle(AsPhysicsMatrix(rotation), &axis.x, angle);
    rotation.m_aRows[3] = {};
    cmVec4 result;
    TransformPoint3x4(&result.x, &v.x, &rotation.m_aRows[0].x);
    return result;
}

/** GetYawTo @ 0x82179668 | size: 0xBC — yaw that faces from one point to another. */
static float GetYawTo(const cmVec4& from, const cmVec4& to) {
    const cmVec4 forward = {0.0f, 0.0f, -1.0f, 0.0f};
    cmVec4 direction = to - from;
    direction.y = 0.0f;
    const float angle = cmAngleBetween(direction, forward);
    const bool isRight = direction.z * forward.x - direction.x * forward.z > 0.0f;
    return (isRight ? -1.0f : 1.0f) * angle;
}

struct LookAtAngles {
    float m_pitch;
    float m_yaw;
    float m_roll;
};

/**
 * GetLookAtAngles @ 0x82179430 | size: 0x238
 *
 * Angles that face from one point to another. The up vector is only used for the
 * roll, which is zero without it.
 */
static void GetLookAtAngles(const cmVec4& from, const cmVec4& to, LookAtAngles& angles, bool hasRoll = false,
                            const cmVec4& worldUp = kWorldUp) {
    angles.m_yaw = GetYawTo(from, to);  // inlined in the original

    cmVec4 flat = to - from;
    flat.y = 0.0f;
    const float distance = Length(flat);
    if (distance != 0.0f) {
        angles.m_pitch = std::atan((to.y - from.y) / distance);
    } else if (std::fabs(to.y - from.y) < 0.0001f) {
        angles.m_pitch = 0.0f;
    } else {
        angles.m_pitch = to.y > from.y ? kHalfPi : -kHalfPi;
    }

    if (hasRoll) {
        cmVec4 up = worldUp;
        Vector_RotateX(&up.x, -angles.m_pitch);
        Vector_RotateY(&up.x, -angles.m_yaw);
        up.z = 0.0f;
        up = Normalize(up);
        angles.m_roll = std::atan2(up.x, up.y);
    } else {
        angles.m_roll = 0.0f;
    }
}

/**
 * Approach @ 0x82277AC8 | size: 0xB0
 *
 * Moves a value towards a target by distance^0.75 * rate * time. Returns whether it is there.
 */
static bool Approach(float* pValue, float target, float rate, float time) {
    const float distance = std::fabs(*pValue - target);
    const float step = static_cast<float>(std::pow(distance, 0.75)) * rate * time;
    if (step > distance) {
        *pValue = target;
        return true;
    }
    *pValue = target > *pValue ? *pValue + step : *pValue - step;
    return *pValue == target;
}

// ── Reading and writing slots ────────────────────────────────────────────────

namespace rage::cmSampleCamActions {

static float GetFloatSlot(const cmDofState* pState, int slot) {
    return pState->m_pValues->GetValue(slot)->m_float;
}

/**
 * ReadSlot @ 0x82276E48 | size: 0x70
 *
 * An action sees its own output in the slots that it writes, and the input state in the others.
 */
static float ReadSlot(const cmBlockUpdateData* pSample, int slot, const cmAction* pAction) {
    const bool isOwn = (pAction->m_slotMask & CamSlotBit(slot)) != 0;
    return GetFloatSlot(isOwn ? pSample->m_pOutput : pSample->m_pInput, slot);
}

/** WriteSlot @ 0x82275CC8 | size: 0x6C — the original also gets the action, which it does not use. */
void WriteSlot(cmDofState* pState, int slot, float value) {
    pState->m_pValues->GetValue(slot)->m_float = value;
    pState->MarkWritten(CamSlotBit(slot));
}

static void WriteVectorSlot(cmBlockUpdateData* pSample, int slot, const cmVec4& value) {
    pSample->m_pOutput->m_pValues->GetValue(slot)->m_vector = value;
    pSample->m_pOutput->MarkWritten(CamSlotBit(slot));
}

static void WriteOffset(cmBlockUpdateData* pSample, const cmVec4& offset) {
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_X, offset.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_Y, offset.y);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_Z, offset.z);
}

static void WritePlatformPosition(cmBlockUpdateData* pSample, const cmVec4& position) {
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_X, position.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Y, position.y);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Z, position.z);
}

/** As WriteOffset, but the height first. */
static void WriteOffsetHeightFirst(cmBlockUpdateData* pSample, const cmVec4& offset) {
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_Y, offset.y);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_X, offset.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_Z, offset.z);
}

/** As WritePlatformPosition, but the height first. */
static void WritePlatformHeightFirst(cmBlockUpdateData* pSample, const cmVec4& position) {
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Y, position.y);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_X, position.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Z, position.z);
}

/** A point in three slots that follow each other. The last one is read first, and w is not set. */
static cmVec4 ReadPosition(const cmDofState* pState, int firstSlot) {
    cmVec4 position;
    position.z = GetFloatSlot(pState, firstSlot + 2);
    position.y = GetFloatSlot(pState, firstSlot + 1);
    position.x = GetFloatSlot(pState, firstSlot);
    return position;
}

/** GetPlatformPosition @ 0x82183378 | size: 0xB4 — from the input state. */
cmVec4 GetPlatformPosition(const cmBlockUpdateData* pSample) {
    return ReadPosition(pSample->m_pInput, CAM_SLOT_PLATFORM_X);
}

/** GetCameraPosition @ 0x82183220 | size: 0x154 — world position of the camera in the input state. */
static cmVec4 GetCameraPosition(const cmBlockUpdateData* pSample) {
    const cmVec4 offset = ReadPosition(pSample->m_pInput, CAM_SLOT_CRANE_X);
    cmMatrix34 platform = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {}}};
    cmMatrix34 turn;
    ph_BuildRotationMatrixY(&turn, GetFloatSlot(pSample->m_pInput, CAM_SLOT_PLATFORM_BEARING));
    Matrix_MultiplyColumns(AsPhysicsMatrix(platform), AsPhysicsMatrix(turn));
    platform.m_aRows[3] = GetPlatformPosition(pSample);

    cmVec4 position;
    TransformPoint3x4(&position.x, &offset.x, &platform.m_aRows[0].x);
    return position;
}

// ── Set actions ──────────────────────────────────────────────────────────────

/** Safe_DoNothing @ 0x82179728 | size: 0x18 — the DoNothing actions. Leaves the slots as they are but claims them. */
void Safe_DoNothing(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    pSample->m_pOutput->MarkWritten(pAction->m_slotMask);
}

/** D_Set @ 0x82179740 | size: 0xB8 — D_Set. */
void D_Set(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const cmVec4 position = pAction->ReadPortVector(0);
    const cmVec4 orientation = pAction->ReadPortVector(1);
    WriteVectorSlot(pSample, CAM_SLOT_DEBUG_HEAD_POSITION, position);
    WriteVectorSlot(pSample, CAM_SLOT_DEBUG_HEAD_ORIENTATION, orientation);
}

static bool OwnsWholeFilm(const cmAction* pAction) {
    constexpr uint32_t kFilm = CamSlotBit(CAM_SLOT_FOCUS_DISTANCE) | CamSlotBit(CAM_SLOT_FOCUS_EDGE) | CamSlotBit(CAM_SLOT_FOCUS_VERTIGO_SHIFT);
    return (pAction->m_slotMask & kFilm) == kFilm;
}

/** F_Set @ 0x821797F8 | size: 0xAC — F_Set and F_SetDistanceEdgeOnly. */
void F_Set(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const float distance = pAction->ReadPortFloat(0);
    const float edge = pAction->ReadPortFloat(1);
    if (OwnsWholeFilm(pAction)) {
        pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_FOCUS_VERTIGO_SHIFT));
    }
    WriteSlot(pSample->m_pOutput, CAM_SLOT_FOCUS_DISTANCE, distance);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_FOCUS_EDGE, edge);
}

/** F_SetVertigo @ 0x821798A8 | size: 0x70 — F_SetVertigo and F_SetVertigoOnly. */
void F_SetVertigo(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const float vertigo = pAction->ReadPortFloat(0);
    if (OwnsWholeFilm(pAction)) {
        pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_FOCUS_DISTANCE) | CamSlotBit(CAM_SLOT_FOCUS_EDGE));
    }
    WriteSlot(pSample->m_pOutput, CAM_SLOT_FOCUS_VERTIGO_SHIFT, vertigo);
}

/** F_SetAll @ 0x82179918 | size: 0xB8 — F_SetAll. */
void F_SetAll(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const float distance = pAction->ReadPortFloat(0);
    const float edge = pAction->ReadPortFloat(1);
    const float vertigo = pAction->ReadPortFloat(2);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_FOCUS_DISTANCE, distance);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_FOCUS_EDGE, edge);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_FOCUS_VERTIGO_SHIFT, vertigo);
}

/** H_Set @ 0x821799D0 | size: 0xB8 — H_Set. Ports: roll, pitch, yaw. */
void H_Set(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const float roll = pAction->ReadPortFloat(0);
    const float pitch = pAction->ReadPortFloat(1);
    const float yaw = pAction->ReadPortFloat(2);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_ROLL, roll);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_TILT, pitch);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_BEARING, yaw);
}

/** C_Set @ 0x82179A88 | size: 0xA8 — C_Set. */
void C_Set(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const cmVec4 offset = pAction->ReadPortVector(0);
    const float value = pAction->ReadPortFloat(1);
    WriteOffset(pSample, offset);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_BEARING, value);
}

/** P_Set @ 0x82179B30 | size: 0xA8 — P_Set. */
void P_Set(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const cmVec4 position = pAction->ReadPortVector(0);
    const float bearing = pAction->ReadPortFloat(1);
    WritePlatformPosition(pSample, position);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, bearing);
}

/**
 * All_SetDofs @ 0x8217A060 | size: 0x1D8 — All_SetDofs.
 *
 * Ports: platform position and bearing, camera offset and slot 9, angles as
 * (pitch, yaw, roll), then the three film values.
 */
void All_SetDofs(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const cmVec4 platform = pAction->ReadPortVector(0);
    const float bearing = pAction->ReadPortFloat(1);
    const cmVec4 offset = pAction->ReadPortVector(2);
    const float craneBearing = pAction->ReadPortFloat(3);
    const cmVec4 angles = pAction->ReadPortVector(4);
    const float distance = pAction->ReadPortFloat(5);
    const float edge = pAction->ReadPortFloat(6);
    const float vertigo = pAction->ReadPortFloat(7);

    WriteSlot(pSample->m_pOutput, CAM_SLOT_FOCUS_DISTANCE, distance);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_FOCUS_EDGE, edge);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_FOCUS_VERTIGO_SHIFT, vertigo);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_TILT, angles.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_BEARING, angles.y);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_ROLL, angles.z);
    WriteOffsetHeightFirst(pSample, offset);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_BEARING, craneBearing);
    WritePlatformHeightFirst(pSample, platform);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, bearing);
}

// ── Look-at actions ──────────────────────────────────────────────────────────

/**
 * H_LookAt @ 0x82179BD8 | size: 0x1A4
 *
 * H_LookAt, H_LookAtWithUp and H_LookAtWithRoll. Ports: camera position, target
 * position, then an up vector or a roll. Without the third port the roll slot is
 * only marked as written.
 */
void H_LookAt(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const cmVec4 position = pAction->ReadPortVector(0);
    const cmVec4 target = pAction->ReadPortVector(1);

    int32_t rollSource = CM_DIM_NONE;
    if ((pAction->m_slotMask & CamSlotBit(CAM_SLOT_HEAD_ROLL)) != 0 && pAction->m_pPorts->GetCount() > 2) {
        rollSource = (*pAction->m_pPorts)[2].GetDim();
    }

    cmVec4 up = kWorldUp;
    if (rollSource == CM_DIM_VECTOR) {
        up = (*pAction->m_pPorts)[2].GetVector();
    }
    LookAtAngles angles;
    GetLookAtAngles(position, target, angles, rollSource == CM_DIM_VECTOR, up);

    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_BEARING, angles.m_yaw - ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_TILT, angles.m_pitch);
    if (rollSource == CM_DIM_VECTOR) {
        WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_ROLL, angles.m_roll);
    } else if (rollSource == CM_DIM_FLOAT) {
        WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_ROLL, (*pAction->m_pPorts)[2].GetFloat());
    } else {
        pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_HEAD_ROLL));
    }
}

/** Angles from the camera to a target, relative to the platform. A target at the camera is moved along z. */
static LookAtAngles GetAnglesFromCamera(const cmBlockUpdateData* pSample, const cmAction* pAction, cmVec4 target) {
    const cmVec4 position = GetCameraPosition(pSample);
    if (target.x == position.x && target.y == position.y && target.z == position.z) {
        nop_8240E6D0("Warning: target == camera in h_smoothlookat");
        target.z += 0.2f;
    }
    LookAtAngles angles;
    GetLookAtAngles(position, target, angles);
    angles.m_yaw -= ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction);
    return angles;
}

/** Blends two angles over the shorter arc. */
static float BlendAngle(float from, float to, float t) {
    from = WrapValueInRange(from, 0.0f, kTwoPi);
    to = WrapValueInRange(to, 0.0f, kTwoPi);
    if (from < kPi && to > from + kPi) {
        to -= kTwoPi;
    } else if (from > kPi && to < from - kPi) {
        to += kTwoPi;
    }
    return from + (to - from) * t;
}

static void WriteBlendedAngles(cmBlockUpdateData* pSample, const LookAtAngles& from, const LookAtAngles& to, float t) {
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_TILT, BlendAngle(from.m_pitch, to.m_pitch, t));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_BEARING, BlendAngle(from.m_yaw, to.m_yaw, t));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_ROLL, BlendAngle(from.m_roll, to.m_roll, t));
}

/** H_SmoothLookAt @ 0x82179D80 | size: 0x2E0 — H_SmoothLookAt. Ports: blend factor, target position. */
void H_SmoothLookAt(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const float t = rage::cmSaturate(pAction->ReadPortFloat(0));
    const LookAtAngles wanted = GetAnglesFromCamera(pSample, pAction, pAction->ReadPortVector(1));

    LookAtAngles current;
    current.m_pitch = ReadSlot(pSample, CAM_SLOT_HEAD_TILT, pAction);
    current.m_yaw = ReadSlot(pSample, CAM_SLOT_HEAD_BEARING, pAction);
    current.m_roll = ReadSlot(pSample, CAM_SLOT_HEAD_ROLL, pAction);
    WriteBlendedAngles(pSample, current, wanted, t);
}

/** H_SmoothLookAt_LimitedTilt::OnBeginSample @ 0x8217B550 | size: 0x14 */
void H_SmoothLookAt_LimitedTilt::OnBeginSample(cmBlockUpdateData* /*pSample*/) {
    m_tilt = 0.0f;
    m_tiltSpeed = 0.0f;
}

/**
 * H_SmoothLookAt_LimitedTilt::OnSample @ 0x8217B1D8 | size: 0x378
 *
 * As H_SmoothLookAt, but the pitch is not blended: it follows the target
 * directly, plus a tilt that the ports steer between two limits.
 */
void H_SmoothLookAt_LimitedTilt::OnSample(cmBlockUpdateData* pSample) {
    const float t = rage::cmSaturate(ReadPortFloat(0));
    const cmVec4 target = ReadPortVector(1);
    float wantedTiltSpeed = ReadPortFloat(2);
    const float tiltSpeedFactor = ReadPortFloat(3);
    const float minTilt = ReadPortFloat(4);
    const float maxTilt = ReadPortFloat(5);

    LookAtAngles wanted = GetAnglesFromCamera(pSample, this, target);

    if ((m_tilt > maxTilt && wantedTiltSpeed > 0.0f) || (m_tilt < minTilt && wantedTiltSpeed < 0.0f)) {
        wantedTiltSpeed = 0.0f;
    }
    m_tiltSpeed += (wantedTiltSpeed - m_tiltSpeed) * tiltSpeedFactor;
    m_tilt += m_tiltSpeed;
    wanted.m_pitch += m_tilt;

    LookAtAngles current;
    current.m_pitch = wanted.m_pitch;
    current.m_yaw = ReadSlot(pSample, CAM_SLOT_HEAD_BEARING, this);
    current.m_roll = ReadSlot(pSample, CAM_SLOT_HEAD_ROLL, this);

    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_FOCUS_DISTANCE) | CamSlotBit(CAM_SLOT_FOCUS_EDGE));
    WriteBlendedAngles(pSample, current, wanted, t);
}

// ── Whole-camera actions ─────────────────────────────────────────────────────

/**
 * All_StartBehindPlayer @ 0x8217A238 | size: 0x24C — All_StartBehindPlayer.
 *
 * Ports: a point whose height the platform takes, target position, camera
 * position, field of view. The platform is put under the camera.
 */
void All_StartBehindPlayer(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const cmVec4 base = pAction->ReadPortVector(0);
    const cmVec4 target = pAction->ReadPortVector(1);
    const cmVec4 position = pAction->ReadPortVector(2);
    const float fieldOfView = pAction->ReadPortFloat(3);

    const float distance = Length(target - position);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_FOCUS_DISTANCE, distance);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_FOCUS_EDGE, std::tan(fieldOfView * 0.5f) * distance * 2.0f);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_FOCUS_VERTIGO_SHIFT));

    LookAtAngles angles;
    GetLookAtAngles(position, target, angles);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_TILT, angles.m_pitch);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_BEARING, 0.0f);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_ROLL, angles.m_roll);
    WriteOffsetHeightFirst(pSample, {0.0f, position.y - base.y, 0.0f, 0.0f});
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_BEARING, 0.0f);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, angles.m_yaw);
    WritePlatformHeightFirst(pSample, {position.x, base.y, position.z, 0.0f});

    pSample->m_flags |= 1;
}

/**
 * All_TwoPointAlignment @ 0x8217A488 | size: 0x330 — All_TwoPointAlignment.
 *
 * Ports: platform position, a near point relative to it, the position of a far
 * point, a pitch, a distance. The camera is put on a line through the near
 * point: the line to the far point, turned about the horizontal axis by the pitch.
 */
void All_TwoPointAlignment(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const cmVec4 platform = pAction->ReadPortVector(0);
    cmVec4 nearPoint = pAction->ReadPortVector(1);
    const cmVec4 farPoint = pAction->ReadPortVector(2);
    const float pitch = pAction->ReadPortFloat(3);
    const float distance = pAction->ReadPortFloat(4);

    Vector_RotateY(&nearPoint.x, GetYawTo(platform, farPoint));
    nearPoint = nearPoint + platform;

    const cmVec4 toFar = farPoint - nearPoint;
    const cmVec4 side = Normalize(Cross(toFar, {0.0f, 1.0f, 0.0f, 0.0f}));
    const cmVec4 line = RotateAboutAxis(toFar, side, -pitch);
    const cmVec4 position = nearPoint + Normalize(line) * distance;
    LookAtAngles angles;
    GetLookAtAngles(position, nearPoint + line, angles);

    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_FOCUS_DISTANCE) | CamSlotBit(CAM_SLOT_FOCUS_EDGE) |
                                    CamSlotBit(CAM_SLOT_FOCUS_VERTIGO_SHIFT));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_TILT, angles.m_pitch - pitch);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_BEARING, angles.m_yaw);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_ROLL, angles.m_roll);
    WriteOffsetHeightFirst(pSample, position - platform);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_BEARING, 0.0f);
    WritePlatformHeightFirst(pSample, platform);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, 0.0f);
}

// ── Platform actions ─────────────────────────────────────────────────────────

/** Platform position that the action sees. */
static cmVec4 ReadPlatform(const cmBlockUpdateData* pSample, const cmAction* pAction) {
    const float z = ReadSlot(pSample, CAM_SLOT_PLATFORM_Z, pAction);
    const float y = ReadSlot(pSample, CAM_SLOT_PLATFORM_Y, pAction);
    const float x = ReadSlot(pSample, CAM_SLOT_PLATFORM_X, pAction);
    return {x, y, z, 0.0f};
}

/** The same without its height. */
static cmVec4 ReadFlatPlatform(const cmBlockUpdateData* pSample, const cmAction* pAction) {
    const float z = ReadSlot(pSample, CAM_SLOT_PLATFORM_Z, pAction);
    const float x = ReadSlot(pSample, CAM_SLOT_PLATFORM_X, pAction);
    return {x, 0.0f, z, 0.0f};
}

/**
 * P_FollowSimple @ 0x8217A7B8 | size: 0x1B0 — P_FollowSimple.
 *
 * Ports: distance, target position. Keeps the platform at that distance and at the target's height.
 */
void P_FollowSimple(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const float distance = pAction->ReadPortFloat(0);
    const cmVec4 target = pAction->ReadPortVector(1);

    cmVec4 offset = ReadFlatPlatform(pSample, pAction) - target;
    offset.y = 0.0f;
    offset = offset * (distance / Length(offset));
    const float bearing = std::atan2(offset.x, offset.z);
    WritePlatformPosition(pSample, {offset.x + target.x, target.y, offset.z + target.z, 0.0f});
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, bearing);
}

/** P_Drive @ 0x8217A968 | size: 0x1E4 — P_Drive. Ports: forward speed, turning speed. */
void P_Drive(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    constexpr float kMoveScale = 5.0f;  // @ 0x8202C504

    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_PLATFORM_Y));
    const float speed = pAction->ReadPortFloat(0);
    const float turn = pAction->ReadPortFloat(1);

    // The turning speed scales with the forward speed.
    const float oldBearing = ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction);
    const float bearing = rage::cmGetTimeStep() * turn * speed + oldBearing;
    const cmVec4 oldPosition = ReadFlatPlatform(pSample, pAction);
    cmVec4 forward = {0.0f, 0.0f, 1.0f, 0.0f};
    Vector_RotateY(&forward.x, bearing);
    const cmVec4 position = oldPosition + forward * (rage::cmGetTimeStep() * speed * kMoveScale);

    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, bearing);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Z, position.z);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_X, position.x);
}

/**
 * P_Pivot @ 0x8217AB50 | size: 0x17C — P_Pivot.
 *
 * Ports: a factor, the pivot position, an angle. Turns the platform about the
 * pivot by angle * factor. The bearing written is the one before the turn.
 */
void P_Pivot(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const float factor = pAction->ReadPortFloat(0);
    cmVec4 pivot = pAction->ReadPortVector(1);
    const float angle = pAction->ReadPortFloat(2);
    const cmVec4 oldPosition = ReadFlatPlatform(pSample, pAction);
    pivot.y = 0.0f;
    cmVec4 offset = oldPosition - pivot;
    const float bearing = std::atan2(offset.x, offset.z);
    Vector_RotateY(&offset.x, angle * factor);
    const cmVec4 position = offset + pivot;

    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, bearing);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_X, position.x);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_PLATFORM_Y));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Z, position.z);
}

/** P_VelocityFollow::ShiftOrigin @ 0x8217B188 | size: 0x4C */
void P_VelocityFollow::ShiftOrigin(const cmVec4& shift) {
    cmAction::ShiftOrigin(shift);
    m_lastTarget = m_lastTarget - shift;
}

/** P_VelocityFollow::OnBeginSample @ 0x8217ACD0 | size: 0x110 */
void P_VelocityFollow::OnBeginSample(cmBlockUpdateData* pSample) {
    const cmVec4 target = ReadPortVector(3);
    const cmVec4 offset = ReadPlatform(pSample, this) - target;
    m_bearingOffset = static_cast<float>(std::atan2(offset.x, offset.z)) -
                      ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, this);
    m_lastTarget = ReadPortVector(3);
    m_height = ReadSlot(pSample, CAM_SLOT_PLATFORM_Y, this);
}

/** P_VelocityFollow::OnSample @ 0x8217ADE0 | size: 0x3A4 */
void P_VelocityFollow::OnSample(cmBlockUpdateData* pSample) {
    constexpr float kSoftZone = 0.2f;    // @ 0x825C8084  part of the range at each end
    constexpr float kHeightSpeed = 5.0f;  // @ 0x8202C504
    constexpr float kSettleRate = 3.0f;   // @ 0x825C2EA0

    const float minDistance = ReadPortFloat(0);
    const float maxDistance = ReadPortFloat(1);
    const float rate = ReadPortFloat(2);
    const cmVec4 target = ReadPortVector(3);
    const float time = rage::cmGetTimeStep();

    cmVec4 position = ReadPlatform(pSample, this);
    const cmVec4 offset = position - target;
    const cmVec4 targetMotion = target - m_lastTarget;
    m_lastTarget = target;

    float distance = Length(offset);
    const cmVec4 direction = offset * (1.0f / distance);
    const float motion = cmDot3(targetMotion, direction);  // positive when the target approaches the platform

    // Near either limit, move along with the target, more so the closer the limit.
    const float softZone = (maxDistance - minDistance) * kSoftZone;
    if (distance < softZone + minDistance) {
        if (motion > 0.0f) {
            distance += motion * (1.0f - rage::cmSaturate((distance - minDistance) / softZone));
        }
    } else if (distance > maxDistance - softZone) {
        if (motion < 0.0f) {
            distance += motion * (1.0f - rage::cmSaturate((maxDistance - distance) / softZone));
        }
    }
    if (distance < minDistance) {
        Approach(&distance, minDistance, rate, time);
    } else if (distance > maxDistance) {
        Approach(&distance, maxDistance, rate, time);
    }
    position = direction * distance + target;

    // m_height moves to the target's height at a constant speed, and the platform eases towards m_height.
    const float heightStep = time * kHeightSpeed;
    const float heightLeft = std::fabs(m_height - target.y);
    if (heightStep >= heightLeft) {
        m_height = target.y;
    } else {
        m_height += (target.y - m_height) * (heightStep / heightLeft);
    }
    float height = ReadSlot(pSample, CAM_SLOT_PLATFORM_Y, this);
    Approach(&height, m_height, kSettleRate, time);

    const cmVec4 newOffset = position - target;
    const float bearing = std::atan2(newOffset.x, newOffset.z);
    Approach(&m_bearingOffset, 0.0f, kSettleRate, time);

    position.y = height;
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, bearing - m_bearingOffset);
    WritePlatformHeightFirst(pSample, position);
}

// ── Transition actions ───────────────────────────────────────────────────────
//
// These express the same view with another platform. The transition actions do
// not blend; the machine does that between actions.

static constexpr uint32_t kFilmSlots =
    CamSlotBit(CAM_SLOT_FOCUS_DISTANCE) | CamSlotBit(CAM_SLOT_FOCUS_EDGE) | CamSlotBit(CAM_SLOT_FOCUS_VERTIGO_SHIFT);
static constexpr uint32_t kAllFloatSlots = 0x3FFF;

/**
 * All_TransToPlatAttach @ 0x8217B568 | size: 0x1B0 — All_TransToPlatAttach.
 *
 * Ports: platform position, yaw. Turns the platform so that the camera is
 * straight behind it, on its -z side.
 */
void All_TransToPlatAttach(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const cmVec4 platform = pAction->ReadPortVector(0);
    const float yaw = pAction->ReadPortFloat(1);
    const cmVec4 position = GetCameraPosition(pSample);

    pSample->m_pOutput->MarkWritten(kFilmSlots | CamSlotBit(CAM_SLOT_HEAD_TILT));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_ROLL, 0.0f);
    const float yawToPlatform = GetYawTo(position, platform);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_BEARING, kPi - yawToPlatform + yaw);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, WrapValueInRange(yawToPlatform + kPi, 0.0f, kTwoPi));
    WritePlatformPosition(pSample, platform);

    const cmVec4 offset = position - platform;
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_X, 0.0f);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_Y, offset.y);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_Z, -std::sqrt(offset.z * offset.z + offset.x * offset.x));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_BEARING, 0.0f);
}

/** All_TransToZeroBearingPlatAttach @ 0x8217B718 | size: 0x178 — All_TransToZeroBearingPlatAttach. Port: platform position. */
void All_TransToZeroBearingPlatAttach(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const cmVec4 platform = pAction->ReadPortVector(0);
    const cmVec4 position = GetCameraPosition(pSample);

    pSample->m_pOutput->MarkWritten(kFilmSlots | CamSlotBit(CAM_SLOT_HEAD_TILT));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_ROLL, 0.0f);
    const float yaw = ReadSlot(pSample, CAM_SLOT_HEAD_BEARING, pAction);
    const float bearing = ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_BEARING, bearing + yaw);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_CRANE_BEARING));
    WriteOffset(pSample, position - platform);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, 0.0f);
    WritePlatformPosition(pSample, platform);
}

/**
 * All_TransFromPlatAttach @ 0x8217B890 | size: 0x170 — All_TransFromPlatAttach.
 *
 * Ports: target position, world yaw. Puts the platform under the camera, at the
 * target's height and facing the target.
 */
void All_TransFromPlatAttach(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const cmVec4 target = pAction->ReadPortVector(0);
    const float yaw = pAction->ReadPortFloat(1);
    const cmVec4 position = GetCameraPosition(pSample);

    pSample->m_pOutput->MarkWritten(kFilmSlots | CamSlotBit(CAM_SLOT_HEAD_TILT) | CamSlotBit(CAM_SLOT_HEAD_ROLL));
    const float bearing = GetYawTo(position, target);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_BEARING, yaw - bearing);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, bearing);
    WritePlatformPosition(pSample, {position.x, target.y, position.z, 0.0f});
    WriteOffset(pSample, {0.0f, position.y - target.y, 0.0f, 0.0f});
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_CRANE_BEARING));
}

static void WriteTurnedOffset(cmBlockUpdateData* pSample, const cmAction* pAction, float angle) {
    cmVec4 offset = {ReadSlot(pSample, CAM_SLOT_CRANE_X, pAction), 0.0f,
                     ReadSlot(pSample, CAM_SLOT_CRANE_Z, pAction), 0.0f};
    Vector_RotateY(&offset.x, angle);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_X, offset.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_Z, offset.z);
}

/** All_TransBearingToPlatform @ 0x8217BA00 | size: 0x120 — All_TransBearingToPlatform. Moves the yaw into the bearing. */
void All_TransBearingToPlatform(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    pSample->m_pOutput->MarkWritten(kAllFloatSlots);
    const float bearing = ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction);
    const float yaw = ReadSlot(pSample, CAM_SLOT_HEAD_BEARING, pAction);
    WriteTurnedOffset(pSample, pAction, -yaw);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, WrapValueInRange(yaw + bearing, 0.0f, kTwoPi));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_BEARING, 0.0f);
}

/** All_TransBearingToHead @ 0x8217BB20 | size: 0x120 — All_TransBearingToHead. Moves the bearing into the yaw. */
void All_TransBearingToHead(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    pSample->m_pOutput->MarkWritten(kAllFloatSlots);
    const float bearing = ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction);
    const float yaw = ReadSlot(pSample, CAM_SLOT_HEAD_BEARING, pAction);
    WriteTurnedOffset(pSample, pAction, bearing);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_BEARING, WrapValueInRange(yaw + bearing, 0.0f, kTwoPi));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, 0.0f);
}

/**
 * All_TransBearingToHead_MovePlatform @ 0x8217BC40 | size: 0x1A0 — All_TransBearingToHead_MovePlatform.
 *
 * Ports: target position, camera position. Puts the platform under the camera,
 * at the target's height and facing the target, and keeps the view direction.
 */
void All_TransBearingToHead_MovePlatform(cmBlockUpdateData* pSample, cmSimpleAction* pAction) {
    const cmVec4 target = pAction->ReadPortVector(0);
    const cmVec4 position = pAction->ReadPortVector(1);
    pSample->m_pOutput->MarkWritten(kAllFloatSlots);
    const float oldBearing = ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction);
    const float yaw = ReadSlot(pSample, CAM_SLOT_HEAD_BEARING, pAction);

    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_X, position.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Z, position.z);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Y, target.y);

    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_X, 0.0f);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_Z, 0.0f);
    const cmReporter* const pHeightOffset = pSample->m_pReporters->Find("cr_offset");
    const float heightOffset = pHeightOffset != nullptr ? pHeightOffset->m_value.m_float : 0.0f;
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_Y, position.y - target.y - heightOffset);

    const float bearing = GetYawTo(position, target);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_HEAD_BEARING, WrapValueInRange(yaw + oldBearing - bearing, 0.0f, kTwoPi));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, bearing);

    pSample->m_flags |= 2;
}

// ── Cut actions ──────────────────────────────────────────────────────────────

/** C_SwingCut @ 0x8217BDE0 | size: 0x8C — C_SwingCut. Centres the camera on its platform. */
void C_SwingCut(cmBlockUpdateData* pSample, cmSimpleAction* /*pAction*/) {
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_X, 0.0f);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_CRANE_Y));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_CRANE_Z, 0.0f);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_CRANE_BEARING));
}

/** P_SwingCut @ 0x8217BE70 | size: 0x88 — P_SwingCut. Moves the platform under the camera. */
void P_SwingCut(cmBlockUpdateData* pSample, cmSimpleAction* /*pAction*/) {
    const cmVec4 position = GetCameraPosition(pSample);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_PLATFORM_Y));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_X, position.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Z, position.z);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_PLATFORM_BEARING));
}

}  // namespace rage::cmSampleCamActions
