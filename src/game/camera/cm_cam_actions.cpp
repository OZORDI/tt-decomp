/**
 * cm_cam_actions.cpp — Camera actions of the connection machine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The named actions that camera files use, for example H_LookAt or P_Drive.
 * Angles are in radians. A yaw or bearing of zero looks along -z.
 */

#include "cm_cam_actions.hpp"

#include <cmath>

using rage::cmVec4;

extern "C" void rage_DebugLog(const char* fmt, ...);  // @ 0x8240E6D0, empty in this build

static constexpr float kPi     = 3.1415927f;
static constexpr float kHalfPi = 1.5707964f;
static constexpr float kTwoPi  = 6.2831855f;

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

static float Length(const cmVec4& v) { return std::sqrt(cmDot3(v, v)); }

static cmVec4 Normalize(const cmVec4& v) {
    const float length = Length(v);
    return length != 0.0f ? v * (1.0f / length) : cmVec4{};
}

/** RotateX @ 0x8223AB00 | size: 0x6C */
static void RotateX(cmVec4& v, float angle) {
    const float sine = std::sin(angle);
    const float cosine = std::cos(angle);
    const float y = v.y;
    v.y = y * cosine - v.z * sine;
    v.z = v.z * cosine + y * sine;
}

/** RotateY @ 0x8223AB70 | size: 0x6C */
static void RotateY(cmVec4& v, float angle) {
    const float sine = std::sin(angle);
    const float cosine = std::cos(angle);
    const float x = v.x;
    v.x = x * cosine + v.z * sine;
    v.z = v.z * cosine - x * sine;
}

/**
 * RotateAboutAxis — rotates v about a unit axis.
 *
 * The original builds the matrix at 0x820C3DA0 and applies it with
 * TransformPoint3x4. That function takes a zero axis to be -z.
 */
static cmVec4 RotateAboutAxis(const cmVec4& v, cmVec4 axis, float angle) {
    if (axis.x == 0.0f && axis.y == 0.0f && axis.z == 0.0f) {
        axis.z = -1.0f;
    }
    const float sine = std::sin(angle);
    const float cosine = std::cos(angle);
    const cmVec4 cross = {axis.y * v.z - axis.z * v.y, axis.z * v.x - axis.x * v.z, axis.x * v.y - axis.y * v.x, 0.0f};
    return v * cosine + cross * sine + axis * (cmDot3(axis, v) * (1.0f - cosine));
}

/** AngleBetween @ 0x8223ABE0 | size: 0xCC — unsigned; 0 if either vector has no length. */
static float AngleBetween(const cmVec4& a, const cmVec4& b) {
    const float lengths = std::sqrt(cmDot3(b, b) * cmDot3(a, a));
    if (lengths == 0.0f) {
        return 0.0f;
    }
    const float cosine = cmDot3(a, b) / lengths;
    if (cosine > 0.9999999f) {
        return 0.0f;
    }
    return cosine < -1.0f ? kPi : std::acos(cosine);
}

/** GetYawTo @ 0x82179668 | size: 0xBC — yaw that faces from one point to another. */
static float GetYawTo(const cmVec4& from, const cmVec4& to) {
    cmVec4 direction = to - from;
    direction.y = 0.0f;
    const float angle = AngleBetween(direction, {0.0f, 0.0f, -1.0f, 0.0f});
    return direction.x > 0.0f ? -angle : angle;
}

struct LookAtAngles {
    float m_pitch;
    float m_yaw;
    float m_roll;
};

/**
 * GetLookAtAngles @ 0x82179430 | size: 0x238
 *
 * Angles that face from one point to another. The roll is zero unless an up
 * vector is given. (The original takes a flag as well as the vector.)
 */
static LookAtAngles GetLookAtAngles(const cmVec4& from, const cmVec4& to, const cmVec4* pUp) {
    LookAtAngles angles;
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

    angles.m_roll = 0.0f;
    if (pUp != nullptr) {
        cmVec4 up = *pUp;
        RotateX(up, -angles.m_pitch);
        RotateY(up, -angles.m_yaw);
        up.z = 0.0f;
        up = Normalize(up);
        angles.m_roll = std::atan2(up.x, up.y);
    }
    return angles;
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

/** cmAction::ReadPortFloat @ 0x822610B8 | size: 0x8C */
float cmAction::ReadPortFloat(int index) const {
    return GetPort(index).GetFloat();
}

/** cmAction::ReadPortVector @ 0x82261148 | size: 0x88 */
cmVec4 cmAction::ReadPortVector(int index) const {
    return GetPort(index).GetVector();
}

static float GetFloatSlot(const cmCamState* pState, int slot) {
    return *static_cast<const float*>(pState->m_pParams->GetSlot(slot));
}

/**
 * ReadSlot @ 0x82276E48 | size: 0x70
 *
 * An action sees its own output in the slots that it writes, and the input state in the others.
 */
static float ReadSlot(const cmCamSample* pSample, int slot, const cmAction* pAction) {
    const bool isOwn = (pAction->m_slotMask & CamSlotBit(slot)) != 0;
    return GetFloatSlot(isOwn ? pSample->m_pOutput : pSample->m_pInput, slot);
}

/** WriteSlot @ 0x82275CC8 | size: 0x6C */
static void WriteSlot(cmCamState* pState, int slot, float value) {
    *static_cast<float*>(pState->m_pParams->GetSlot(slot)) = value;
    pState->MarkWritten(CamSlotBit(slot));
}

static void WriteVectorSlot(cmCamSample* pSample, int slot, const cmVec4& value) {
    *static_cast<cmVec4*>(pSample->m_pOutput->m_pParams->GetSlot(slot)) = value;
    pSample->m_pOutput->MarkWritten(CamSlotBit(slot));
}

static void WriteOffset(cmCamSample* pSample, const cmVec4& offset) {
    WriteSlot(pSample->m_pOutput, CAM_SLOT_OFFSET_X, offset.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_OFFSET_Y, offset.y);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_OFFSET_Z, offset.z);
}

static void WritePlatform(cmCamSample* pSample, const cmVec4& position, float bearing) {
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_X, position.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Y, position.y);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Z, position.z);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, bearing);
}

/** GetPlatformPosition @ 0x82183378 | size: 0xB4 — from the input state. */
static cmVec4 GetPlatformPosition(const cmCamSample* pSample) {
    return {GetFloatSlot(pSample->m_pInput, CAM_SLOT_PLATFORM_X), GetFloatSlot(pSample->m_pInput, CAM_SLOT_PLATFORM_Y),
            GetFloatSlot(pSample->m_pInput, CAM_SLOT_PLATFORM_Z), 0.0f};
}

/** GetCameraPosition @ 0x82183220 | size: 0x154 — world position of the camera in the input state. */
static cmVec4 GetCameraPosition(const cmCamSample* pSample) {
    cmVec4 offset = {GetFloatSlot(pSample->m_pInput, CAM_SLOT_OFFSET_X), GetFloatSlot(pSample->m_pInput, CAM_SLOT_OFFSET_Y),
                     GetFloatSlot(pSample->m_pInput, CAM_SLOT_OFFSET_Z), 0.0f};
    RotateY(offset, GetFloatSlot(pSample->m_pInput, CAM_SLOT_PLATFORM_BEARING));
    return offset + GetPlatformPosition(pSample);
}

// ── Set actions ──────────────────────────────────────────────────────────────

/** CamSample_DoNothing @ 0x82179728 | size: 0x18 — the DoNothing actions. Leaves the slots as they are but claims them. */
void CamSample_DoNothing(cmCamSample* pSample, const cmAction* pAction) {
    pSample->m_pOutput->MarkWritten(pAction->m_slotMask);
}

/** CamSample_SetDepth @ 0x82179740 | size: 0xB8 — D_Set. */
void CamSample_SetDepth(cmCamSample* pSample, const cmAction* pAction) {
    const cmVec4 depthA = pAction->ReadPortVector(0);
    const cmVec4 depthB = pAction->ReadPortVector(1);
    WriteVectorSlot(pSample, CAM_SLOT_DEPTH_A, depthA);
    WriteVectorSlot(pSample, CAM_SLOT_DEPTH_B, depthB);
}

static bool OwnsWholeFilm(const cmAction* pAction) {
    constexpr uint32_t kFilm = CamSlotBit(CAM_SLOT_DISTANCE) | CamSlotBit(CAM_SLOT_EDGE) | CamSlotBit(CAM_SLOT_VERTIGO);
    return (pAction->m_slotMask & kFilm) == kFilm;
}

/** CamSample_SetDistanceEdge @ 0x821797F8 | size: 0xAC — F_Set and F_SetDistanceEdgeOnly. */
void CamSample_SetDistanceEdge(cmCamSample* pSample, const cmAction* pAction) {
    const float distance = pAction->ReadPortFloat(0);
    const float edge = pAction->ReadPortFloat(1);
    if (OwnsWholeFilm(pAction)) {
        pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_VERTIGO));
    }
    WriteSlot(pSample->m_pOutput, CAM_SLOT_DISTANCE, distance);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_EDGE, edge);
}

/** CamSample_SetVertigo @ 0x821798A8 | size: 0x70 — F_SetVertigo and F_SetVertigoOnly. */
void CamSample_SetVertigo(cmCamSample* pSample, const cmAction* pAction) {
    const float vertigo = pAction->ReadPortFloat(0);
    if (OwnsWholeFilm(pAction)) {
        pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_DISTANCE) | CamSlotBit(CAM_SLOT_EDGE));
    }
    WriteSlot(pSample->m_pOutput, CAM_SLOT_VERTIGO, vertigo);
}

/** CamSample_SetFilm @ 0x82179918 | size: 0xB8 — F_SetAll. */
void CamSample_SetFilm(cmCamSample* pSample, const cmAction* pAction) {
    const float distance = pAction->ReadPortFloat(0);
    const float edge = pAction->ReadPortFloat(1);
    const float vertigo = pAction->ReadPortFloat(2);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_DISTANCE, distance);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_EDGE, edge);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_VERTIGO, vertigo);
}

/** CamSample_SetHeading @ 0x821799D0 | size: 0xB8 — H_Set. Ports: roll, pitch, yaw. */
void CamSample_SetHeading(cmCamSample* pSample, const cmAction* pAction) {
    const float roll = pAction->ReadPortFloat(0);
    const float pitch = pAction->ReadPortFloat(1);
    const float yaw = pAction->ReadPortFloat(2);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_ROLL, roll);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PITCH, pitch);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_YAW, yaw);
}

/** CamSample_SetCamera @ 0x82179A88 | size: 0xA8 — C_Set. */
void CamSample_SetCamera(cmCamSample* pSample, const cmAction* pAction) {
    const cmVec4 offset = pAction->ReadPortVector(0);
    const float value = pAction->ReadPortFloat(1);
    WriteOffset(pSample, offset);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_9, value);
}

/** CamSample_SetPlatform @ 0x82179B30 | size: 0xA8 — P_Set. */
void CamSample_SetPlatform(cmCamSample* pSample, const cmAction* pAction) {
    const cmVec4 position = pAction->ReadPortVector(0);
    const float bearing = pAction->ReadPortFloat(1);
    WritePlatform(pSample, position, bearing);
}

/**
 * CamSample_SetAll @ 0x8217A060 | size: 0x1D8 — All_SetDofs.
 *
 * Ports: platform position and bearing, camera offset and slot 9, angles as
 * (pitch, yaw, roll), then the three film values.
 */
void CamSample_SetAll(cmCamSample* pSample, const cmAction* pAction) {
    const cmVec4 platform = pAction->ReadPortVector(0);
    const float bearing = pAction->ReadPortFloat(1);
    const cmVec4 offset = pAction->ReadPortVector(2);
    const float slot9 = pAction->ReadPortFloat(3);
    const cmVec4 angles = pAction->ReadPortVector(4);
    const float distance = pAction->ReadPortFloat(5);
    const float edge = pAction->ReadPortFloat(6);
    const float vertigo = pAction->ReadPortFloat(7);

    WriteSlot(pSample->m_pOutput, CAM_SLOT_DISTANCE, distance);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_EDGE, edge);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_VERTIGO, vertigo);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PITCH, angles.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_YAW, angles.y);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_ROLL, angles.z);
    WriteOffset(pSample, offset);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_9, slot9);
    WritePlatform(pSample, platform, bearing);
}

// ── Look-at actions ──────────────────────────────────────────────────────────

/**
 * CamSample_LookAt @ 0x82179BD8 | size: 0x1A4
 *
 * H_LookAt, H_LookAtWithUp and H_LookAtWithRoll. Ports: camera position, target
 * position, then an up vector or a roll. Without the third port the roll slot is
 * only marked as written.
 */
void CamSample_LookAt(cmCamSample* pSample, const cmAction* pAction) {
    const cmVec4 position = pAction->ReadPortVector(0);
    const cmVec4 target = pAction->ReadPortVector(1);

    int32_t rollSource = rage::CM_DIM_NONE;
    if ((pAction->m_slotMask & CamSlotBit(CAM_SLOT_ROLL)) != 0 && pAction->m_pPorts->m_count > 2) {
        rollSource = pAction->GetPort(2).GetDim();
    }

    cmVec4 up;
    if (rollSource == rage::CM_DIM_VECTOR) {
        up = pAction->GetPort(2).GetVector();
    }
    const LookAtAngles angles = GetLookAtAngles(position, target, rollSource == rage::CM_DIM_VECTOR ? &up : nullptr);

    WriteSlot(pSample->m_pOutput, CAM_SLOT_YAW, angles.m_yaw - ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PITCH, angles.m_pitch);
    if (rollSource == rage::CM_DIM_VECTOR) {
        WriteSlot(pSample->m_pOutput, CAM_SLOT_ROLL, angles.m_roll);
    } else if (rollSource == rage::CM_DIM_FLOAT) {
        WriteSlot(pSample->m_pOutput, CAM_SLOT_ROLL, pAction->GetPort(2).GetFloat());
    } else {
        pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_ROLL));
    }
}

/** Angles from the camera to a target, relative to the platform. A target at the camera is moved along z. */
static LookAtAngles GetAnglesFromCamera(const cmCamSample* pSample, const cmAction* pAction, cmVec4 target) {
    const cmVec4 position = GetCameraPosition(pSample);
    if (target.x == position.x && target.y == position.y && target.z == position.z) {
        rage_DebugLog("Warning: target == camera in h_smoothlookat");
        target.z += 0.2f;
    }
    LookAtAngles angles = GetLookAtAngles(position, target, nullptr);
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

static void WriteBlendedAngles(cmCamSample* pSample, const LookAtAngles& from, const LookAtAngles& to, float t) {
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PITCH, BlendAngle(from.m_pitch, to.m_pitch, t));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_YAW, BlendAngle(from.m_yaw, to.m_yaw, t));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_ROLL, BlendAngle(from.m_roll, to.m_roll, t));
}

/** CamSample_SmoothLookAt @ 0x82179D80 | size: 0x2E0 — H_SmoothLookAt. Ports: blend factor, target position. */
void CamSample_SmoothLookAt(cmCamSample* pSample, const cmAction* pAction) {
    const float t = rage::cmSaturate(pAction->ReadPortFloat(0));
    const LookAtAngles wanted = GetAnglesFromCamera(pSample, pAction, pAction->ReadPortVector(1));

    LookAtAngles current;
    current.m_pitch = ReadSlot(pSample, CAM_SLOT_PITCH, pAction);
    current.m_yaw = ReadSlot(pSample, CAM_SLOT_YAW, pAction);
    current.m_roll = ReadSlot(pSample, CAM_SLOT_ROLL, pAction);
    WriteBlendedAngles(pSample, current, wanted, t);
}

/** cmSmoothLookAtLimitedTiltAction::OnBeginSample @ 0x8217B550 | size: 0x14 */
void cmSmoothLookAtLimitedTiltAction::OnBeginSample(cmCamSample* /*pSample*/) {
    m_tilt = 0.0f;
    m_tiltSpeed = 0.0f;
}

/**
 * cmSmoothLookAtLimitedTiltAction::OnSample @ 0x8217B1D8 | size: 0x378
 *
 * As H_SmoothLookAt, but the pitch is not blended: it follows the target
 * directly, plus a tilt that the ports steer between two limits.
 */
void cmSmoothLookAtLimitedTiltAction::OnSample(cmCamSample* pSample) {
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
    current.m_yaw = ReadSlot(pSample, CAM_SLOT_YAW, this);
    current.m_roll = ReadSlot(pSample, CAM_SLOT_ROLL, this);

    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_DISTANCE) | CamSlotBit(CAM_SLOT_EDGE));
    WriteBlendedAngles(pSample, current, wanted, t);
}

// ── Whole-camera actions ─────────────────────────────────────────────────────

/**
 * CamSample_StartBehindPlayer @ 0x8217A238 | size: 0x24C — All_StartBehindPlayer.
 *
 * Ports: a point whose height the platform takes, target position, camera
 * position, field of view. The platform is put under the camera.
 */
void CamSample_StartBehindPlayer(cmCamSample* pSample, const cmAction* pAction) {
    const cmVec4 base = pAction->ReadPortVector(0);
    const cmVec4 target = pAction->ReadPortVector(1);
    const cmVec4 position = pAction->ReadPortVector(2);
    const float fieldOfView = pAction->ReadPortFloat(3);

    const float distance = Length(target - position);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_DISTANCE, distance);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_EDGE, std::tan(fieldOfView * 0.5f) * distance * 2.0f);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_VERTIGO));

    const LookAtAngles angles = GetLookAtAngles(position, target, nullptr);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PITCH, angles.m_pitch);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_YAW, 0.0f);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_ROLL, angles.m_roll);
    WriteOffset(pSample, {0.0f, position.y - base.y, 0.0f, 0.0f});
    WriteSlot(pSample->m_pOutput, CAM_SLOT_9, 0.0f);
    WritePlatform(pSample, {position.x, base.y, position.z, 0.0f}, angles.m_yaw);

    pSample->m_flags |= 1;
}

/**
 * CamSample_TwoPointAlignment @ 0x8217A488 | size: 0x330 — All_TwoPointAlignment.
 *
 * Ports: platform position, a near point relative to it, the position of a far
 * point, a pitch, a distance. The camera is put on a line through the near
 * point: the line to the far point, turned about the horizontal axis by the pitch.
 */
void CamSample_TwoPointAlignment(cmCamSample* pSample, const cmAction* pAction) {
    const cmVec4 platform = pAction->ReadPortVector(0);
    cmVec4 nearPoint = pAction->ReadPortVector(1);
    const cmVec4 farPoint = pAction->ReadPortVector(2);
    const float pitch = pAction->ReadPortFloat(3);
    const float distance = pAction->ReadPortFloat(4);

    RotateY(nearPoint, GetYawTo(platform, farPoint));
    nearPoint = nearPoint + platform;

    const cmVec4 toFar = farPoint - nearPoint;
    const cmVec4 side = Normalize({-toFar.z, 0.0f, toFar.x, 0.0f});  // toFar x up
    const cmVec4 line = RotateAboutAxis(toFar, side, -pitch);
    const cmVec4 position = nearPoint + Normalize(line) * distance;
    const LookAtAngles angles = GetLookAtAngles(position, nearPoint + line, nullptr);

    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_DISTANCE) | CamSlotBit(CAM_SLOT_EDGE) |
                                    CamSlotBit(CAM_SLOT_VERTIGO));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PITCH, angles.m_pitch - pitch);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_YAW, angles.m_yaw);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_ROLL, angles.m_roll);
    WriteOffset(pSample, position - platform);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_9, 0.0f);
    WritePlatform(pSample, platform, 0.0f);
}

// ── Platform actions ─────────────────────────────────────────────────────────

/** Platform position that the action sees, without its height. */
static cmVec4 ReadFlatPlatform(const cmCamSample* pSample, const cmAction* pAction) {
    return {ReadSlot(pSample, CAM_SLOT_PLATFORM_X, pAction), 0.0f, ReadSlot(pSample, CAM_SLOT_PLATFORM_Z, pAction), 0.0f};
}

/**
 * CamSample_FollowSimple @ 0x8217A7B8 | size: 0x1B0 — P_FollowSimple.
 *
 * Ports: distance, target position. Keeps the platform at that distance and at the target's height.
 */
void CamSample_FollowSimple(cmCamSample* pSample, const cmAction* pAction) {
    const float distance = pAction->ReadPortFloat(0);
    const cmVec4 target = pAction->ReadPortVector(1);

    cmVec4 offset = ReadFlatPlatform(pSample, pAction) - target;
    offset.y = 0.0f;
    offset = offset * (distance / Length(offset));
    WritePlatform(pSample, {offset.x + target.x, target.y, offset.z + target.z, 0.0f}, std::atan2(offset.x, offset.z));
}

/** CamSample_Drive @ 0x8217A968 | size: 0x1E4 — P_Drive. Ports: forward speed, turning speed. */
void CamSample_Drive(cmCamSample* pSample, const cmAction* pAction) {
    constexpr float kMoveScale = 5.0f;  // @ 0x8202C504

    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_PLATFORM_Y));
    const float speed = pAction->ReadPortFloat(0);
    const float turn = pAction->ReadPortFloat(1);
    const float time = rage::cmGetTimeStep();

    // The turning speed scales with the forward speed.
    const float bearing = ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction) + time * turn * speed;
    cmVec4 forward = {0.0f, 0.0f, 1.0f, 0.0f};
    RotateY(forward, bearing);
    const cmVec4 position = ReadFlatPlatform(pSample, pAction) + forward * (time * speed * kMoveScale);

    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, bearing);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Z, position.z);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_X, position.x);
}

/**
 * CamSample_Pivot @ 0x8217AB50 | size: 0x17C — P_Pivot.
 *
 * Ports: a factor, the pivot position, an angle. Turns the platform about the
 * pivot by angle * factor. The bearing written is the one before the turn.
 */
void CamSample_Pivot(cmCamSample* pSample, const cmAction* pAction) {
    const float factor = pAction->ReadPortFloat(0);
    cmVec4 pivot = pAction->ReadPortVector(1);
    const float angle = pAction->ReadPortFloat(2);
    pivot.y = 0.0f;

    cmVec4 offset = ReadFlatPlatform(pSample, pAction) - pivot;
    const float bearing = std::atan2(offset.x, offset.z);
    RotateY(offset, angle * factor);
    const cmVec4 position = offset + pivot;

    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, bearing);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_X, position.x);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_PLATFORM_Y));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Z, position.z);
}

/** cmVelocityFollowAction::ShiftOrigin @ 0x8217B188 | size: 0x4C */
void cmVelocityFollowAction::ShiftOrigin(const cmVec4& shift) {
    cmAction::ShiftOrigin(shift);
    m_lastTarget = m_lastTarget - shift;
}

/** cmVelocityFollowAction::OnBeginSample @ 0x8217ACD0 | size: 0x110 */
void cmVelocityFollowAction::OnBeginSample(cmCamSample* pSample) {
    const cmVec4 target = ReadPortVector(3);
    const cmVec4 offset = ReadFlatPlatform(pSample, this) - target;
    m_bearingOffset = static_cast<float>(std::atan2(offset.x, offset.z)) -
                      ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, this);
    m_lastTarget = target;
    m_height = ReadSlot(pSample, CAM_SLOT_PLATFORM_Y, this);
}

/** cmVelocityFollowAction::OnSample @ 0x8217ADE0 | size: 0x3A4 */
void cmVelocityFollowAction::OnSample(cmCamSample* pSample) {
    constexpr float kSoftZone = 0.2f;    // @ 0x825C8084  part of the range at each end
    constexpr float kHeightSpeed = 5.0f;  // @ 0x8202C504
    constexpr float kSettleRate = 3.0f;   // @ 0x825C2EA0

    const float minDistance = ReadPortFloat(0);
    const float maxDistance = ReadPortFloat(1);
    const float rate = ReadPortFloat(2);
    const cmVec4 target = ReadPortVector(3);
    const float time = rage::cmGetTimeStep();

    cmVec4 position = {ReadSlot(pSample, CAM_SLOT_PLATFORM_X, this), ReadSlot(pSample, CAM_SLOT_PLATFORM_Y, this),
                       ReadSlot(pSample, CAM_SLOT_PLATFORM_Z, this), 0.0f};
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
    WritePlatform(pSample, position, bearing - m_bearingOffset);
}

// ── Transition actions ───────────────────────────────────────────────────────
//
// These express the same view with another platform. The transition actions do
// not blend; the machine does that between actions.

static constexpr uint32_t kFilmSlots =
    CamSlotBit(CAM_SLOT_DISTANCE) | CamSlotBit(CAM_SLOT_EDGE) | CamSlotBit(CAM_SLOT_VERTIGO);
static constexpr uint32_t kAllFloatSlots = 0x3FFF;

/**
 * CamSample_ToPlatform @ 0x8217B568 | size: 0x1B0 — All_TransToPlatAttach.
 *
 * Ports: platform position, yaw. Turns the platform so that the camera is
 * straight behind it, on its -z side.
 */
void CamSample_ToPlatform(cmCamSample* pSample, const cmAction* pAction) {
    const cmVec4 platform = pAction->ReadPortVector(0);
    const float yaw = pAction->ReadPortFloat(1);
    const cmVec4 position = GetCameraPosition(pSample);
    const float yawToPlatform = GetYawTo(position, platform);
    const cmVec4 offset = position - platform;

    pSample->m_pOutput->MarkWritten(kFilmSlots | CamSlotBit(CAM_SLOT_PITCH));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_ROLL, 0.0f);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_YAW, kPi - yawToPlatform + yaw);
    WritePlatform(pSample, platform, WrapValueInRange(yawToPlatform + kPi, 0.0f, kTwoPi));
    WriteOffset(pSample, {0.0f, offset.y, -std::sqrt(offset.z * offset.z + offset.x * offset.x), 0.0f});
    WriteSlot(pSample->m_pOutput, CAM_SLOT_9, 0.0f);
}

/** CamSample_ToZeroBearingPlatform @ 0x8217B718 | size: 0x178 — All_TransToZeroBearingPlatAttach. Port: platform position. */
void CamSample_ToZeroBearingPlatform(cmCamSample* pSample, const cmAction* pAction) {
    const cmVec4 platform = pAction->ReadPortVector(0);
    const cmVec4 position = GetCameraPosition(pSample);
    const float yaw = ReadSlot(pSample, CAM_SLOT_YAW, pAction);
    const float bearing = ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction);

    pSample->m_pOutput->MarkWritten(kFilmSlots | CamSlotBit(CAM_SLOT_PITCH) | CamSlotBit(CAM_SLOT_9));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_ROLL, 0.0f);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_YAW, bearing + yaw);
    WriteOffset(pSample, position - platform);
    WritePlatform(pSample, platform, 0.0f);
}

/**
 * CamSample_FromPlatform @ 0x8217B890 | size: 0x170 — All_TransFromPlatAttach.
 *
 * Ports: target position, world yaw. Puts the platform under the camera, at the
 * target's height and facing the target.
 */
void CamSample_FromPlatform(cmCamSample* pSample, const cmAction* pAction) {
    const cmVec4 target = pAction->ReadPortVector(0);
    const float yaw = pAction->ReadPortFloat(1);
    const cmVec4 position = GetCameraPosition(pSample);
    const float bearing = GetYawTo(position, target);

    pSample->m_pOutput->MarkWritten(kFilmSlots | CamSlotBit(CAM_SLOT_PITCH) | CamSlotBit(CAM_SLOT_ROLL) |
                                    CamSlotBit(CAM_SLOT_9));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_YAW, yaw - bearing);
    WritePlatform(pSample, {position.x, target.y, position.z, 0.0f}, bearing);
    WriteOffset(pSample, {0.0f, position.y - target.y, 0.0f, 0.0f});
}

static void WriteTurnedOffset(cmCamSample* pSample, const cmAction* pAction, float angle) {
    cmVec4 offset = {ReadSlot(pSample, CAM_SLOT_OFFSET_X, pAction), 0.0f,
                     ReadSlot(pSample, CAM_SLOT_OFFSET_Z, pAction), 0.0f};
    RotateY(offset, angle);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_OFFSET_X, offset.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_OFFSET_Z, offset.z);
}

/** CamSample_BearingToPlatform @ 0x8217BA00 | size: 0x120 — All_TransBearingToPlatform. Moves the yaw into the bearing. */
void CamSample_BearingToPlatform(cmCamSample* pSample, const cmAction* pAction) {
    pSample->m_pOutput->MarkWritten(kAllFloatSlots);
    const float bearing = ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction);
    const float yaw = ReadSlot(pSample, CAM_SLOT_YAW, pAction);
    WriteTurnedOffset(pSample, pAction, -yaw);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, WrapValueInRange(yaw + bearing, 0.0f, kTwoPi));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_YAW, 0.0f);
}

/** CamSample_BearingToHead @ 0x8217BB20 | size: 0x120 — All_TransBearingToHead. Moves the bearing into the yaw. */
void CamSample_BearingToHead(cmCamSample* pSample, const cmAction* pAction) {
    pSample->m_pOutput->MarkWritten(kAllFloatSlots);
    const float bearing = ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction);
    const float yaw = ReadSlot(pSample, CAM_SLOT_YAW, pAction);
    WriteTurnedOffset(pSample, pAction, bearing);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_YAW, WrapValueInRange(yaw + bearing, 0.0f, kTwoPi));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_BEARING, 0.0f);
}

/**
 * CamSample_BearingToHeadMovePlatform @ 0x8217BC40 | size: 0x1A0 — All_TransBearingToHead_MovePlatform.
 *
 * Ports: target position, camera position. Puts the platform under the camera,
 * at the target's height and facing the target, and keeps the view direction.
 */
void CamSample_BearingToHeadMovePlatform(cmCamSample* pSample, const cmAction* pAction) {
    const cmVec4 target = pAction->ReadPortVector(0);
    const cmVec4 position = pAction->ReadPortVector(1);
    pSample->m_pOutput->MarkWritten(kAllFloatSlots);
    const float oldBearing = ReadSlot(pSample, CAM_SLOT_PLATFORM_BEARING, pAction);
    const float yaw = ReadSlot(pSample, CAM_SLOT_YAW, pAction);

    const cmCamTunable* pHeightOffset = cmCamTunables_Find(pSample->m_pTunables, "cr_offset");
    const float heightOffset = pHeightOffset != nullptr ? pHeightOffset->m_value : 0.0f;
    WriteOffset(pSample, {0.0f, position.y - target.y - heightOffset, 0.0f, 0.0f});

    const float bearing = GetYawTo(position, target);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_YAW, WrapValueInRange(yaw + oldBearing - bearing, 0.0f, kTwoPi));
    WritePlatform(pSample, {position.x, target.y, position.z, 0.0f}, bearing);

    pSample->m_flags |= 2;
}

// ── Cut actions ──────────────────────────────────────────────────────────────

/** CamSample_CutCamera @ 0x8217BDE0 | size: 0x8C — C_SwingCut. Centres the camera on its platform. */
void CamSample_CutCamera(cmCamSample* pSample, const cmAction* /*pAction*/) {
    WriteSlot(pSample->m_pOutput, CAM_SLOT_OFFSET_X, 0.0f);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_OFFSET_Y));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_OFFSET_Z, 0.0f);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_9));
}

/** CamSample_CutPlatform @ 0x8217BE70 | size: 0x88 — P_SwingCut. Moves the platform under the camera. */
void CamSample_CutPlatform(cmCamSample* pSample, const cmAction* /*pAction*/) {
    const cmVec4 position = GetCameraPosition(pSample);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_PLATFORM_Y));
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_X, position.x);
    WriteSlot(pSample->m_pOutput, CAM_SLOT_PLATFORM_Z, position.z);
    pSample->m_pOutput->MarkWritten(CamSlotBit(CAM_SLOT_PLATFORM_BEARING));
}

// ── cmAction ─────────────────────────────────────────────────────────────────

/** cmAction::End @ 0x82260F40 | size: 0x4C */
void cmAction::End() {
    m_pPorts = nullptr;
    if (m_pUnk1C != nullptr) {
        m_pUnk1C->Reset();
    }
    OnEnd();
}

/** cmAction::Begin @ 0x82260F90 | size: 0xA0 — switches to the fallback if the action cannot run. */
void cmAction::Begin() {
    OnBegin();
    if (CanRun()) {
        return;
    }
    if (m_pFallback != nullptr) {
        m_useFallback = true;
        rage_DebugLog("Warning: Can't run action '%s'. Using '%s' as a fallback", m_pName, m_pFallback->m_pName);
    } else {
        rage_DebugLog("Warning: Can't run action '%s'", m_pName);
    }
}

/** cmAction::SetPorts @ 0x82261030 | size: 0x24 */
void cmAction::SetPorts(const cmPortArray* pPorts) {
    if (m_useFallback) {
        m_pFallback->SetPorts(pPorts);
    } else {
        SetBlockPorts(pPorts);
    }
}

/** cmAction::BeginSample @ 0x82261058 | size: 0x30 */
void cmAction::BeginSample(cmCamSample* pSample) {
    if (m_useFallback) {
        m_pFallback->OnBeginSample(pSample);  // slot 13, unlike Sample below
    } else {
        OnBeginSample(pSample);
    }
}

/** cmAction::Sample @ 0x82261088 | size: 0x30 */
void cmAction::Sample(cmCamSample* pSample) {
    if (m_useFallback) {
        m_pFallback->Sample(pSample);
    } else {
        OnSample(pSample);
    }
}
