/**
 * ph_bound_misnamed.cpp — small functions that an early naming pass filed
 * under phBoundCapsule or phBoundOTGrid but that do not touch a bound.
 *
 * Each belongs to another subsystem (math, camera, character view, audio
 * sample packing, runtime heap). They stay together here, with names taken
 * from what the code does, until their owners are known. The old name is
 * given where it differs. Objects of unknown class are read by offset.
 */

#include "ph_bound_layout.hpp"
#include "game/camera/camera_viewport.hpp"
#include "ph_physics.hpp"

void ph_SinCos(float* outCos, float* outSin, float angle);  // @ 0x820D04F0

template <class T> static inline T& At(void* object, uint32_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}
template <class T> static inline const T& At(const void* object, uint32_t offset) {
    return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(object) + offset);
}

static const float kPi = 3.14159265f;     // @ 0x82079B30
static const float kTwoPi = 6.28318531f;  // @ 0x8202C02C

// ── Rotations ───────────────────────────────────────────────────────────────

void ph_BuildRotationMatrixX(void* outMatrix, float angle);  // @ 0x820C3F10
void ph_BuildRotationMatrixY(void* outMatrix, float angle);  // @ 0x820C3F98
void ph_BuildRotationMatrixZ(void* outMatrix, float angle);  // @ 0x820C4020
void Matrix_Orthonormalize(float* matrix);                   // @ 0x820C9220
void ph_SinCos(float* outCos, float* outSin, float angle);   // @ 0x820D04F0

/**
 * Matrix_FromUnitAxisAngle @ 0x820C40A8 | size: 0x13C (was TransformByDirection)
 * Rodrigues rotation about a unit axis. Writes the 3x3 part only.
 */
void Matrix_FromUnitAxisAngle(phMat44* matrix, const float* axis, float angle) {
    const float c = cosf(angle);
    const float s = sinf(angle);
    const float t = 1.0f - c;
    const float x = axis[0], y = axis[1], z = axis[2];

    matrix->row[0].x = x * x * t + c;
    matrix->row[1].y = y * y * t + c;
    matrix->row[2].z = z * z * t + c;
    matrix->row[0].y = x * t * y + s * z;
    matrix->row[1].x = x * t * y - s * z;
    matrix->row[0].z = x * t * z - s * y;
    matrix->row[2].x = x * t * z + s * y;
    matrix->row[1].z = t * z * y + s * x;
    matrix->row[2].y = t * z * y - s * x;
}

/**
 * Matrix_FromAxisAngle @ 0x820C3DA0 | size: 0x170 (was InitializeFromDirection)
 * As above for an axis of any length. Writes the 3x3 part only.
 */
void Matrix_FromAxisAngle(phMat44* matrix, const float* axis, float angle) {
    if (angle == 0.0f) {
        for (int i = 0; i < 3; i++) {
            matrix->row[i].x = i == 0 ? 1.0f : 0.0f;
            matrix->row[i].y = i == 1 ? 1.0f : 0.0f;
            matrix->row[i].z = i == 2 ? 1.0f : 0.0f;
        }
        return;
    }

    const float x = axis[0], y = axis[1], z = axis[2];
    if (x == 0.0f && y == 0.0f) {
        ph_BuildRotationMatrixZ(matrix, z > 0.0f ? angle : -angle);
    } else if (x == 0.0f && z == 0.0f) {
        ph_BuildRotationMatrixY(matrix, y > 0.0f ? angle : -angle);
    } else if (y == 0.0f && z == 0.0f) {
        ph_BuildRotationMatrixX(matrix, x > 0.0f ? angle : -angle);
    } else {
        const phVec4 unit = phNormalize3({x, y, z, 0.0f});
        Matrix_FromUnitAxisAngle(matrix, &unit.x, angle);
    }
}

/** Turns two basis rows by `angle` in the plane they span. */
static void RotateRowPair(phVec4* first, phVec4* second, float angle) {
    float c, s;
    ph_SinCos(&c, &s, angle);
    const phVec4 oldFirst = *first;
    const phVec4 oldSecond = *second;
    *second = oldSecond * c - oldFirst * s;
    *first = oldFirst * c + oldSecond * s;
}

/** Rotates a matrix about its own x axis. @ 0x820D05A0 | size: 0xB4 (was RotateVectors) */
void Matrix_RotateLocalX(phMat44* matrix, float angle) {
    RotateRowPair(&matrix->row[1], &matrix->row[2], angle);
}

/** Rotates a matrix about its own y axis. @ 0x82111EA0 | size: 0xB0 (was phBoundCapsule_1EA0_g) */
void Matrix_RotateLocalY(phMat44* matrix, float angle) {
    RotateRowPair(&matrix->row[2], &matrix->row[0], angle);
}

/** Rotates a matrix about its own z axis. @ 0x82175D88 | size: 0xB0 (was RotateVectorsAlt) */
void Matrix_RotateLocalZ(phMat44* matrix, float angle) {
    RotateRowPair(&matrix->row[0], &matrix->row[1], angle);
}

/** Rotates a vector about the x axis. @ 0x8223AB00 | size: 0x6C (was RotateAxisXZ) */
void Vector_RotateX(float* vec, float angle) {
    const float s = sinf(angle);
    const float c = cosf(angle);
    const float y = vec[1], z = vec[2];
    vec[1] = y * c - z * s;
    vec[2] = z * c + y * s;
}

/** Rotates a vector about the y axis. @ 0x8223AB70 | size: 0x6C (was RotateAxisYZ) */
void Vector_RotateY(float* vec, float angle) {
    const float s = sinf(angle);
    const float c = cosf(angle);
    const float x = vec[0], z = vec[2];
    vec[0] = x * c + z * s;
    vec[2] = z * c - x * s;
}

/**
 * Matrix_GetEulers @ 0x820D0658 | size: 0xE8 (was DecomposeMatrixToEuler)
 * Angles about x, y and z of an orthonormalised copy of `matrix`.
 */
void Matrix_GetEulers(const phMat44* matrix, float* outAngles) {
    phMat44 basis = *matrix;
    Matrix_Orthonormalize(&basis.row[0].x);
    // atan2(0, 0) is avoided: both angles are 0 in that case.
    const float zy = basis.row[0].y, zx = basis.row[1].y;
    const float yy = basis.row[2].x, yx = basis.row[2].z;
    const float aboutZ = (zx != 0.0f || zy != 0.0f) ? atan2f(zy, zx) : 0.0f;
    const float aboutY = (yx != 0.0f || yy != 0.0f) ? atan2f(yy, yx) : 0.0f;
    outAngles[0] = asinf(-basis.row[2].y);
    outAngles[1] = aboutY;
    outAngles[2] = aboutZ;
}

/** Heading of a vector in the xz plane, in [0, 2 pi). @ 0x822238A8 | size: 0x6C (was ComputeNormalizedAngle) */
float Vector_GetHeading(const float* vec) {
    float angle = atan2f(vec[0], vec[2]);
    while (angle < 0.0f) {
        angle += kTwoPi;
    }
    while (angle >= kTwoPi) {
        angle -= kTwoPi;
    }
    return angle;
}

/**
 * Gaussian_Density @ 0x821426B8 | size: 0x84 (was phBoundCapsule_26B8)
 * Zero-mean normal density at `x`. The original skips its second float argument.
 */
float Gaussian_Density(float x, float unused, float sigma) {
    (void)unused;
    const float variance = sigma * sigma;
    const float normaliser = 1.0f / sqrtf(variance * kTwoPi);
    return normaliser * expf(-(x * x / (variance * 2.0f)));
}

/**
 * Box_GetCorners @ 0x82147EF8 | size: 0x1C8 (was ApplyTransform)
 * The eight corners of an axis-aligned box: +z face first, y down to up within
 * a face, x fastest. w is the centre's.
 */
void Box_GetCorners(phVec4* outCorners, const phVec4* centre, const phVec4* size) {
    const phVec4 half = *size * 0.5f;
    for (int i = 0; i < 8; i++) {
        outCorners[i].x = centre->x + ((i & 1) ? half.x : -half.x);
        outCorners[i].y = centre->y + ((i & 2) ? half.y : -half.y);
        outCorners[i].z = centre->z + ((i & 4) ? -half.z : half.z);
        outCorners[i].w = centre->w;
    }
}

/**
 * Vector2_ApplyDeadZone @ 0x82199048 | size: 0xB8 (was NormalizeVector2D)
 * Rescales the ring 0.75 .. 1 to 0 .. 1. Returns false, with a zero output,
 * inside the dead zone.
 */
bool Vector2_ApplyDeadZone(const float* in, float* out) {
    const float kDeadZone = 0.75f;  // @ 0x8202D124
    const float magnitude = sqrtf(in[0] * in[0] + in[1] * in[1]);
    if (magnitude <= kDeadZone) {
        out[0] = 0.0f;
        out[1] = 0.0f;
        return false;
    }
    const float scale = (magnitude - kDeadZone) * 4.0f / magnitude;
    out[0] = in[0] * scale;
    out[1] = in[1] * scale;
    return true;
}

// ── Game objects of unknown class ─────────────────────────────────────────

extern void* g_pGlobalClock;     // @ 0x8271A304
extern void* g_pCameraMgr;       // @ 0x8260641C, the camera machine
extern void* g_pGameData;        // @ 0x825EAB28

/** Byte +0xC0 of the object at +0x30 of the camera machine. Its meaning is not known. */
static bool GetCameraFlagC0() {
    return At<uint8_t>(phGuestPtr(At<uint32_t>(g_pCameraMgr, 0x30)), 0xC0) != 0;
}

/**
 * 1 or -1: the sign of `value` if the flag is set, the opposite sign if not.
 * Zero gives -1. @ 0x8216BB88 | size: 0x5C (was CheckValueSign)
 */
int Value_GetSide(const float* value) {
    const bool flag = GetCameraFlagC0();
    return ((*value > 0.0f && flag) || (*value < 0.0f && !flag)) ? 1 : -1;
}

/**
 * The same, but 0 within 0.4 of the size at +0x10 of the object at
 * 0x8271A304. @ 0x8216BAF0 | size: 0x98 (was CheckScaledValueSign)
 */
int Value_GetSideWithMargin(const float* value) {
    const float limit = At<float>(g_pGlobalClock, 0x10) * 0.4f;  // @ 0x825C9A40
    const bool flag = GetCameraFlagC0();
    if ((*value > limit && flag) || (*value < -limit && !flag)) {
        return 1;
    }
    if ((*value < -limit && flag) || (*value > limit && !flag)) {
        return -1;
    }
    return 0;
}

/**
 * @ 0x820D9730 | size: 0xB0 (was phBoundCapsule_InitFromTemplate)
 *
 * Matrix at the position +0x180 of `object`, turned half way round y unless
 * the flag at +0x40 of its record is set. +0x190 is the record's byte offset
 * from the object at 0x825EAB28.
 */
void Matrix_FromObjectPosition(phMat44* matrix, const void* object) {
    // Identity @ 0x825CB800
    *matrix = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};
    const uint32_t recordOffset = At<uint32_t>(object, 0x190);
    if (At<uint8_t>(g_pGameData, recordOffset + 0x40) == 0) {
        ph_BuildRotationMatrixY(matrix, kPi);
    }
    matrix->row[3] = At<phVec4>(object, 0x180);
}

/** One 0x68-byte entry of the table at +8 of the next two functions' object. */
struct RangeRecord {
    float m_symmetric;       // +0x00
    float m_range[3][2];     // +0x04, +0x0C, +0x14
    float m_unk1C[2];        // +0x1C
    float m_unk24;           // +0x24
    float m_unk28;           // +0x28  negative: use the fallback record
    float m_unk2C;           // +0x2C
    float m_unk30;           // +0x30
    float m_unk34[13];       // +0x34
};
PH_CHECK_OFFSET(RangeRecord, m_unk24, 0x24);
static_assert(sizeof(RangeRecord) == 0x68, "RangeRecord");

static const int kFallbackRecord = 11;

/**
 * @ 0x820DF420 | size: 0xC4 (was GetJointLimitsForAxis)
 *
 * Axis 0 gives one value for both ends. A negative low end selects the
 * fallback record. If that is negative as well the original never returns; so
 * would this.
 */
void RecordTable_GetRange(const void* table, int index, uint32_t axis, float* outLow, float* outHigh) {
    const RangeRecord* records = phGuestPtr<const RangeRecord>(At<uint32_t>(table, 8));
    for (;;) {
        const RangeRecord& record = records[index];
        switch (axis) {
            case 0:
                *outHigh = record.m_symmetric;
                *outLow = record.m_symmetric;
                break;
            case 1:
                *outLow = record.m_range[1][0];
                *outHigh = record.m_range[1][1];
                break;
            case 2:
                *outLow = record.m_range[0][0];
                *outHigh = record.m_range[0][1];
                break;
            case 3:
                *outLow = record.m_range[2][0];
                *outHigh = record.m_range[2][1];
                break;
            default:
                break;
        }
        if (!(*outLow < 0.0f)) {
            return;
        }
        index = kFallbackRecord;
    }
}

/**
 * @ 0x820DF548 | size: 0x80 (was phBoundCapsule_FindFirstValid)
 * Four values of a record, or of the fallback record. If both are unset the
 * outputs are left alone.
 */
void RecordTable_GetValues(const void* table, int index, float* out24, float* out30, float* out2C, float* out28) {
    const RangeRecord* records = phGuestPtr<const RangeRecord>(At<uint32_t>(table, 8));
    while (records[index].m_unk28 < 0.0f) {
        if (index == kFallbackRecord) {
            return;
        }
        index = kFallbackRecord;
    }
    const RangeRecord& record = records[index];
    *out24 = record.m_unk24;
    *out30 = record.m_unk30;
    *out2C = record.m_unk2C;
    *out28 = record.m_unk28;
}

/**
 * @ 0x820D59A8 | size: 0xCC (was TransformPointToLocal)
 *
 * Takes `point` into the frame of one matrix of an array (index at +0x14 of
 * the object at +0x60, array at +0x14 of the object at +0x50) and returns
 * the length of (cos a, sin a / 2), a being the point's angle in the local xy
 * plane. The float argument is stored but never used.
 */
float Object_GetLocalAngleScale(const void* object, const phVec4* point, float unused) {
    (void)unused;
    const phMat44* matrices = phGuestPtr<const phMat44>(At<uint32_t>(phGuestPtr(At<uint32_t>(object, 0x50)), 0x14));
    const phMat44& frame = matrices[At<uint16_t>(phGuestPtr(At<uint32_t>(object, 0x60)), 0x14)];
    const phVec4 offset = *point - frame.row[3];
    const float angle = atan2f(phDot3(frame.row[1], offset), phDot3(frame.row[0], offset));
    const float s = sinf(angle);
    const float c = cosf(angle);
    return sqrtf(c * c + s * s * 0.25f);
}

extern void phBoundCapsule_ComputeAngleXZ(void* object, const phVec4* vec);  // @ 0x82258FC0

/**
 * @ 0x82256C28 | size: 0x108 (was phBoundCapsule_6C28_fw)
 *
 * For every object of a list (+4 count, +0x28 pointers): with d = vec x +0xC0,
 * adds d to +0xC0 and d x +0x130 to +0x140. +0xC0 is read before the call.
 */
void ObjectList_ApplyCross(void* list, const phVec4* vec) {
    for (int i = 0; i < At<int32_t>(list, 4); i++) {
        void* object = phGuestPtr(At<uint32_t>(list, 0x28 + i * 4));
        const phVec4 d = phCross3(*vec, At<phVec4>(object, 0xC0));
        phBoundCapsule_ComputeAngleXZ(object, vec);
        At<phVec4>(object, 0xC0) = At<phVec4>(object, 0xC0) + d;
        const phVec4 change = phCross3(d, At<phVec4>(object, 0x130));
        phVec4& total = At<phVec4>(object, 0x140);
        total.x += change.x;
        total.y += change.y;
        total.z += change.z;
    }
}

/** Sum of the `lastIndex` + 1 floats from +0x30. @ 0x82172C08 | size: 0x90 (was SumFloatArray) */
float Object_SumFloats30(const void* object, int lastIndex) {
    float sum = 0.0f;
    for (int i = 0; i <= lastIndex; i++) {
        sum += At<float>(object, 0x30 + i * 4);
    }
    return sum;
}

// ── Cameras ─────────────────────────────────────────────────────────────────

extern void* g_pShell;             // @ 0x825EAB30
extern void* g_pMatchConfig;       // @ 0x8271A32C
extern uint32_t g_phFrameCounter;  // @ 0x825C4898
extern float g_cameraTableA7DC[];  // @ 0x8271A7DC, zero in the image
extern const float g_cameraTable81B4[];  // @ 0x825D81B4, starts {1, 0, 0.5}

extern int   phBoundCapsule_ResolvePlayerIndex(void* config);   // @ 0x821E7D90
extern void  phBoundCapsule_DispatchCollisionTest(void* self, void* p1, const void* viewEntry, void* p2, float nearLimit,
                                                  float f2, float f3, float aspect);               // @ 0x821481D8
extern "C" void nop_8240E6D0(const char* format, ...);

/**
 * @ 0x8216DB10 | size: 0x74 (was SetupCapsuleFromState)
 * Copies a camera's own values (+0xA4, +0xA8, +0xAC) and the aspect ratio
 * into the camera data at +0x98, if it has any.
 */
extern "C" void phBoundCapsule_DB10_g(void* camera) {
    const uint32_t data = At<uint32_t>(camera, 0x98);
    if (data == 0) {
        return;
    }
    void* cameraData = phGuestPtr(data);
    const float aspect = GetDisplayAspectRatio(static_cast<const displaySettings*>(g_pShell));
    At<float>(cameraData, 0x338) = At<float>(camera, 0xA4);
    At<float>(cameraData, 0x33C) = aspect;
    At<float>(cameraData, 0x340) = At<float>(camera, 0xA8);
    At<float>(cameraData, 0x344) = At<float>(camera, 0xAC);
    At<uint8_t>(cameraData, 0x360) = 1;
    static_cast<cameraViewport*>(cameraData)->UpdatePerspective();
}

/** Values for the player selected by the match configuration. @ 0x8216CF48 | size: 0x70 (was LookupTableValues) */
void Camera_LoadPlayerTableValues(void* object) {
    At<float>(object, 4) = g_cameraTableA7DC[phBoundCapsule_ResolvePlayerIndex(g_pMatchConfig)];
    At<float>(object, 8) = g_cameraTable81B4[phBoundCapsule_ResolvePlayerIndex(g_pMatchConfig)];
}

/** Names logged by the next function. @ 0x825C8A38 */
static const char* const kCameraNames[2] = {"CamMach", "CharView"};

/**
 * CameraMachine_SetActive @ 0x821665B8 | size: 0xBC (was SetActiveState)
 *
 * Makes camera `index` (pointers at +0x20) the active one: index at +0x1C,
 * linked both ways with the view at +0x28.
 */
void CameraMachine_SetActive(void* machine, int index) {
    void* view = phGuestPtr(At<uint32_t>(machine, 0x28));
    const uint32_t camera = At<uint32_t>(machine, 0x20 + index * 4);
    At<int32_t>(machine, 0x1C) = index;

    const uint32_t reference = At<uint32_t>(view, 0x34);
    if (camera != reference && At<uint32_t>(view, 0x2C) != reference) {
        At<uint16_t>(view, 0x10) = 4;
    }
    At<uint32_t>(view, 0x2C) = camera;
    At<uint32_t>(phGuestPtr(camera), 0x94) = At<uint32_t>(machine, 0x28);
    At<uint32_t>(phGuestPtr(camera), 0x98) = At<uint32_t>(view, 0x28);
    At<uint32_t>(view, 0x30) = 0;

    phBoundCapsule_DB10_g(phGuestPtr(At<uint32_t>(machine, 0x20 + At<int32_t>(machine, 0x1C) * 4)));

    At<uint32_t>(g_pMatchConfig, 0) = At<uint32_t>(phGuestPtr(At<uint32_t>(machine, 0x28)), 0x2C) + 0x10;
    nop_8240E6D0("camera change: %s", kCameraNames[At<int32_t>(machine, 0x1C)]);
}

/**
 * @ 0x82148608 | size: 0x9C (was DispatchCapsuleFromCamera)
 * Forwards to 0x821481D8 with the current 0x390-byte view entry of the camera
 * machine: its block at +0x40, +0x340 capped to 0.1, +0x344, +0x338 and the
 * aspect ratio.
 */
void Camera_ForwardCurrentView(void* self, void* p1, void* p2) {
    const uint32_t entries = At<uint32_t>(g_pCameraMgr, 0x18);
    const void* entry = phGuestPtr(entries + g_phFrameCounter * 0x390);
    const float aspect = static_cast<const cameraViewport*>(entry)->GetAspectRatio();
    const float value340 = At<float>(entry, 0x340);
    const float nearLimit = phSelect(0.1f - value340, value340, 0.1f);  // @ 0x8202CFE8, 0x82079FB8
    phBoundCapsule_DispatchCollisionTest(self, p1, static_cast<const uint8_t*>(entry) + 0x40, p2, nearLimit,
                                         At<float>(entry, 0x344), At<float>(entry, 0x338), aspect);
}

/** An axis aligned box. */
struct CenterSizeBox {
    phVec4 m_center;  // +0x00
    phVec4 m_size;    // +0x10  whole edge lengths
};

struct AxisRange {
    float low, high;
};

/** Smallest range that covers both. The branches on >= 0 decide what happens to NaN. */
static AxisRange MergeAxis(float centerA, float sizeA, float centerB, float sizeB) {
    const auto rangeOf = [](float center, float size) {
        const float a = center - size * 0.5f;
        const float b = center + size * 0.5f;
        return AxisRange{phSelect(a - b, b, a), phSelect(a - b, a, b)};
    };
    const AxisRange a = rangeOf(centerA, sizeA);
    const AxisRange b = rangeOf(centerB, sizeB);
    return {phSelect(a.low - b.low, b.low, a.low), phSelect(a.high - b.high, a.high, b.high)};
}

/**
 * phBoundCapsule_3F90_g @ 0x82143F90 | size: 0x1F0
 * Extends a box so that it covers another one. A box without a positive edge
 * is empty and takes over the other.
 */
void phBoundCapsule_SetCapsuleExtents(void* self, const phVec4* center, const phVec4* size) {
    CenterSizeBox* box = static_cast<CenterSizeBox*>(self);
    if (box->m_size.x <= 0.0f && box->m_size.y <= 0.0f && box->m_size.z <= 0.0f) {
        box->m_center = *center;
        box->m_size = *size;
        return;
    }

    const AxisRange x = MergeAxis(box->m_center.x, box->m_size.x, center->x, size->x);
    const AxisRange y = MergeAxis(box->m_center.y, box->m_size.y, center->y, size->y);
    const AxisRange z = MergeAxis(box->m_center.z, box->m_size.z, center->z, size->z);
    const float w = size->w * 0.5f;  // left over in the original, not meaningful

    box->m_size = {x.high - x.low, y.high - y.low, z.high - z.low, w - w};
    box->m_center = {box->m_size.x * 0.5f + x.low, box->m_size.y * 0.5f + y.low, box->m_size.z * 0.5f + z.low,
                     box->m_size.w * 0.5f + w};
}

/**
 * @ 0x82143F08 | size: 0x84 (was ValidateAndSetExtents)
 * Extends a box by one given as a matrix: its center is row 0 + row 2 and its
 * size is row 1. Does nothing if the size is zero.
 */
void Camera_ForwardMatrixRows(void* self, const phMat44* matrix) {
    if (phAnyNonZero3(matrix->row[1])) {
        const phVec4 sum = matrix->row[0] + matrix->row[2];
        phBoundCapsule_SetCapsuleExtents(self, &sum, &matrix->row[1]);
    }
}

// ── Packed integers ─────────────────────────────────────────────────────────
//
// Accessors with one common signature: `index` is the fourth argument. The
// packed values are big-endian whatever the host is.

/** @ 0x824AFCB0 | size: 0x10 (was phBoundCapsule_ReadInt16Array) */
int32_t Packed_Read16(const int16_t* base, void*, void*, uint32_t index) {
    return base[index];
}

/** @ 0x824AFCC0 | size: 0x14 (was phBoundCapsule_ReadPacked24) */
int32_t Packed_Read24(const uint8_t* base, void*, void*, uint32_t index) {
    const uint8_t* b = base + index * 3;
    return static_cast<int32_t>(static_cast<uint32_t>(b[0]) << 24 | b[1] << 16 | b[2] << 8) >> 8;
}

/**
 * @ 0x824AFCD8 | size: 0x28 (was phBoundCapsule_ReadPacked24Shifted)
 * A 20-bit value in the top of three bytes; the third byte is the most significant.
 */
int32_t Packed_Read20(const uint8_t* base, void*, void*, uint32_t index) {
    const uint8_t* b = base + index * 3;
    return static_cast<int32_t>(static_cast<uint32_t>(b[2]) << 24 | b[0] << 16 | b[1] << 8) >> 12;
}

/** @ 0x824AFD60 | size: 0xC (was phBoundCapsule_WriteInt16Array) */
void Packed_Write16(int32_t value, int16_t* base, void*, uint32_t index) {
    base[index] = static_cast<int16_t>(value);
}

/** @ 0x824AFD70 | size: 0x24 (was phBoundCapsule_WritePacked24) */
void Packed_Write24(int32_t value, uint8_t* base, void*, uint32_t index) {
    uint8_t* b = base + index * 3;
    b[0] = static_cast<uint8_t>(value >> 16);
    b[1] = static_cast<uint8_t>(value >> 8);
    b[2] = static_cast<uint8_t>(value);
}

/**
 * @ 0x824AFD98 | size: 0x28 (was phBoundCapsule_WritePacked24Shifted)
 * Writes the bytes most significant first, so Packed_Read20 does not read back
 * what this stores. Both match the original.
 */
void Packed_Write20(int32_t value, uint8_t* base, void*, uint32_t index) {
    const uint32_t shifted = static_cast<uint32_t>(value) << 4;
    uint8_t* b = base + index * 3;
    b[0] = static_cast<uint8_t>(shifted >> 24);
    b[1] = static_cast<uint8_t>(shifted >> 16);
    b[2] = static_cast<uint8_t>(shifted >> 8);
}

// ── Runtime library ─────────────────────────────────────────────────────────

extern "C" void* XMemAlloc(uint32_t size, uint32_t attributes);           // @ 0x820C01B8 (was rage_01B8)
extern "C" void XMemFree(void* memory, uint32_t attributes);             // @ 0x820C02D0 (was _locale_register), releases a tagged block
extern void  msgMsgSink_DispatchNested(void* sink);

static const uint32_t kRuntimeHeapTag = 0x648A0018;

/** @ 0x8256BAF0 | size: 0x14 (was phBoundCapsule_AllocArray) */
void* Runtime_AllocArray(uint32_t count, uint32_t elementSize) {
    return XMemAlloc(count * elementSize, kRuntimeHeapTag);
}

/** @ 0x8256BBB8 | size: 0xC (was phBoundCapsule_RegisterLocaleHook) */
void Runtime_Free(void* memory) {
    XMemFree(memory, kRuntimeHeapTag);
}

/** Six words set by Runtime_SetHook0 .. 5. @ 0x825EA900 .. 0x825EA914 */
static uint32_t s_runtimeHooks[6];

/** Each stores one word and returns 0. @ 0x8256FB70, FB80, FB90, FBA0, FBB0, FBC0 (were SetCallback0 .. 5) */
int32_t Runtime_SetHook0(uint32_t hook) { s_runtimeHooks[0] = hook; return 0; }
int32_t Runtime_SetHook1(uint32_t hook) { s_runtimeHooks[1] = hook; return 0; }
int32_t Runtime_SetHook2(uint32_t hook) { s_runtimeHooks[2] = hook; return 0; }
int32_t Runtime_SetHook3(uint32_t hook) { s_runtimeHooks[3] = hook; return 0; }
int32_t Runtime_SetHook4(uint32_t hook) { s_runtimeHooks[4] = hook; return 0; }
int32_t Runtime_SetHook5(uint32_t hook) { s_runtimeHooks[5] = hook; return 0; }

/** @ 0x82459C78 | size: 0x14 (was phBoundCapsule_ForwardToSink) */
void Object_ForwardToSink(void* object) {
    const uint32_t sink = At<uint32_t>(object, 0x18);
    if (sink != 0) {
        msgMsgSink_DispatchNested(phGuestPtr(sink));
    }
}

// ── 2D image transform ──────────────────────────────────────────────────────

extern void phBoundOTGrid_F7D0_h(rage::phBoundOTGrid* self, float tx, float ty);                          // @ 0x824FF7D0
extern void phBoundOTGrid_0568(rage::phBoundOTGrid* self, float tx, float ty, float g);                   // @ 0x82500568
extern void phBoundOTGrid_2130_h(rage::phBoundOTGrid* self, float scale, float tx, float ty);             // @ 0x82502130
extern void phBoundOTGrid_35F0_h(rage::phBoundOTGrid* self, float scale, float tx, float ty, float g);    // @ 0x825035F0
extern void phBoundOTGrid_4A68(rage::phBoundOTGrid* self, float scaleX, float tx, float scaleY, float ty);  // @ 0x82504A68
extern void phBoundOTGrid_5E80_h(rage::phBoundOTGrid* self, float scaleX, float tx, float scaleY, float ty,
                                 float g);                                                                // @ 0x82505E80
extern void phBoundCapsule_7BD0(rage::phBoundOTGrid* self, float a, float b, float tx, float d, float e, float ty,
                                float g);                                                                 // @ 0x82507BD0

/**
 * @ 0x82508098 | size: 0x1A0
 *
 * Not a grid function: it stores three pointers in and three out, then picks
 * a routine for the affine transform [a b tx; d e ty] with a factor g. There
 * are special cases for no shear, equal scales, unit scale and g == 1. Called
 * from 0x824CF5D4..0x8250DD60. Returns 0, or 7 if any pointer is null.
 *
 * Parameters as declared in ph_shapes.hpp: extentX = a, extentY = b,
 * extentZ = tx, minX = d, minY = e, minZ = ty, maxX = g; the last two are not
 * read. Which pointers are inputs is a guess from their order.
 */
int rage::phBoundOTGrid::SetupCollisionGrid(void* gridMinX, void* gridMinY, void* gridMinZ, float a, float b, float tx,
                                            void* gridMaxX, void* gridMaxY, void* gridMaxZ, float d, float e, float ty,
                                            float g, float, float) {
    if (gridMinX == nullptr || gridMinY == nullptr || gridMinZ == nullptr || gridMaxX == nullptr ||
        gridMaxY == nullptr || gridMaxZ == nullptr) {
        return 7;
    }
    void* const planes[6] = {gridMinX, gridMinY, gridMinZ, gridMaxX, gridMaxY, gridMaxZ};
    for (int i = 0; i < 6; i++) {
        At<uint32_t>(this, 0x3BBC + i * 4) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(planes[i]));
    }

    if (b != 0.0f || d != 0.0f) {
        phBoundCapsule_7BD0(this, a, b, tx, d, e, ty, g);
    } else if (a != e) {
        if (g == 1.0f) {
            phBoundOTGrid_4A68(this, a, tx, e, ty);
        } else {
            phBoundOTGrid_5E80_h(this, a, tx, e, ty, g);
        }
    } else if (a != 1.0f) {
        if (g == 1.0f) {
            phBoundOTGrid_2130_h(this, a, tx, ty);
        } else {
            phBoundOTGrid_35F0_h(this, a, tx, ty, g);
        }
    } else if (g == 1.0f) {
        phBoundOTGrid_F7D0_h(this, tx, ty);
    } else {
        phBoundOTGrid_0568(this, tx, ty, g);
    }
    return 0;
}
