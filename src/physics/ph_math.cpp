/**
 * ph_math.cpp — scalar, vector and matrix helpers.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Matrices are rows of four floats. The original works on them with VMX, and
 * several routines leave a by-product in the fourth lane of each row; that is
 * reproduced here because callers can read those lanes.
 *
 * The swfMath_* functions at the end are the natives behind the Flash player's
 * Math object. They came from the same source file and are not physics code.
 */

#include "ph_archetype_internal.hpp"
#include "ph_physics_internal.hpp"

// =============================================================================
// Scalar helpers
// =============================================================================

/**
 * ph_Sqrt @ 0x824301D0 | size: 0x8
 */
float ph_Sqrt(float x) {
    return sqrtf(x);
}

/**
 * ph_Atan2fSafe @ 0x820D0550 | size: 0x50
 *
 * atan2f that returns zero when both arguments are zero.
 */
float ph_Atan2fSafe(float y, float x) {
    if (x == 0.0f && y == 0.0f) {
        return 0.0f;
    }
    return atan2f(y, x);
}

/**
 * ph_ClampAndSin @ 0x820CB6A0 | size: 0x50
 *
 * Quarter-sine ease: 0 at or below 0, 1 at or above 1, sin(t * PI/2) between.
 */
float ph_ClampAndSin(float t) {
    const float kHalfPi = 1.5707964f; // @ 0x8202CFF0

    if (!(t > 0.0f)) {
        return 0.0f;
    }
    if (!(t < 1.0f)) {
        return 1.0f;
    }
    return sinf(t * kHalfPi);
}

/**
 * ph_GetCapsuleRadius @ 0x820CB598 | size: 0x58
 *
 * Returns the float at +0x1C, or 1 when either flag 0x02 or flag 0x10 of the
 * byte at +0x40 is set. The type of the object is not established.
 */
float ph_GetCapsuleRadius(void* object) {
    const uint8_t* bytes = static_cast<const uint8_t*>(object);
    const uint8_t flags = bytes[0x40];

    if (flags & (0x02 | 0x10)) {
        return 1.0f;
    }
    return *reinterpret_cast<const float*>(bytes + 0x1C);
}

/**
 * ph_SinCos @ 0x820D04F0 | size: 0x60
 *
 * Writes the cosine and then the sine of one angle.
 */
void ph_SinCos(float* outCos, float* outSin, float angle) {
    *outCos = cosf(angle);
    *outSin = sinf(angle);
}

/**
 * ph_Log2Float @ 0x82576EF0 | size: 0x60
 *
 * Fast log2 approximation: the unbiased exponent plus the mantissa fraction.
 * The sign is ignored and zero gives -127.
 */
float ph_Log2Float(float x) {
    uint32_t bits;
    memcpy(&bits, &x, sizeof(bits));

    const int32_t exponent = static_cast<int32_t>((bits >> 23) & 0xFF) - 127;
    const uint32_t mantissaBits = (bits & 0x007FFFFF) | 0x3F800000; // 1.0 <= mantissa < 2.0
    float mantissa;
    memcpy(&mantissa, &mantissaBits, sizeof(mantissa));

    return (mantissa * 0.5f - 1.0f) * 2.0f + static_cast<float>(exponent + 1);
}

// =============================================================================
// Vector helpers
// =============================================================================

/**
 * phVec4Zero @ 0x820C3AB0 | size: 0x10
 */
void phVec4Zero(void* vectorPtr) {
    float* vector = static_cast<float*>(vectorPtr);
    vector[0] = 0.0f;
    vector[1] = 0.0f;
    vector[2] = 0.0f;
    vector[3] = 0.0f;
}

/**
 * phVec3MagSquared @ 0x820C3AC0 | size: 0x18
 */
float phVec3MagSquared(const float* vector) {
    return vector[0] * vector[0] + vector[1] * vector[1] + vector[2] * vector[2];
}

/**
 * ph_MoveTowardTarget2D @ 0x820C9CF8 | size: 0xA0
 *
 * Moves a 2D position towards a target. The step along each axis is
 * delta * distance^0.75 * speed * timeStep, so far targets are approached
 * faster than linearly.
 */
void ph_MoveTowardTarget2D(void* position, const float* target, float speed, float timeStep) {
    float* pos = static_cast<float*>(position);
    const float deltaX = target[0] - pos[0];
    const float deltaY = target[1] - pos[1];
    const float distance = sqrtf(deltaX * deltaX + deltaY * deltaY);
    const float scale = powf(distance, 0.75f) * speed; // exponent @ 0x82079C40

    pos[0] += scale * deltaX * timeStep;
    pos[1] += scale * deltaY * timeStep;
}

// =============================================================================
// Float array helpers
// =============================================================================

/**
 * ph_DotProduct @ 0x825769A0 | size: 0x30
 */
float ph_DotProduct(const float* a, const float* b, int count) {
    float sum = 0.0f;
    for (int i = 0; i < count; i++) {
        sum += a[i] * b[i];
    }
    return sum;
}

/**
 * ph_SumSquares @ 0x825769D0 | size: 0x34
 *
 * output[i] = a[i]^2 + b[i]^2
 */
void ph_SumSquares(const float* a, const float* b, int count, float* output) {
    for (int i = 0; i < count; i++) {
        output[i] = a[i] * a[i] + b[i] * b[i];
    }
}

/**
 * ph_ArrayScale @ 0x82576A08 | size: 0x28
 *
 * output[i] = input[i] * scale
 */
void ph_ArrayScale(const float* input, int count, float scale, float* output) {
    for (int i = 0; i < count; i++) {
        output[i] = input[i] * scale;
    }
}

/**
 * ph_GeometricScale @ 0x82577FA8 | size: 0x38
 *
 * output[i] = input[i] * factor^i for i = 0..lastIndex, inclusive.
 */
void ph_GeometricScale(const float* input, float* output, int lastIndex, float factor) {
    float weight = 1.0f;
    for (int i = 0; i <= lastIndex; i++) {
        output[i] = input[i] * weight;
        weight *= factor;
    }
}

// =============================================================================
// Matrix helpers
// =============================================================================

/**
 * ph_BuildRotationMatrixX @ 0x820C3F10 | size: 0x84
 *
 * Writes a rotation about the X axis. The fourth float of each row is left
 * untouched, as it is in the Y and Z versions.
 */
void ph_BuildRotationMatrixX(void* outMatrix, float angle) {
    float* m = static_cast<float*>(outMatrix);
    const float cosAngle = cosf(angle);
    const float sinAngle = sinf(angle);

    m[0] = 1.0f;
    m[1] = 0.0f;
    m[2] = 0.0f;

    m[4] = 0.0f;
    m[5] = cosAngle;
    m[6] = sinAngle;

    m[8] = 0.0f;
    m[9] = -sinAngle;
    m[10] = cosAngle;
}

/**
 * ph_BuildRotationMatrixY @ 0x820C3F98 | size: 0x84
 */
void ph_BuildRotationMatrixY(void* outMatrix, float angle) {
    float* m = static_cast<float*>(outMatrix);
    const float cosAngle = cosf(angle);
    const float sinAngle = sinf(angle);

    m[0] = cosAngle;
    m[1] = 0.0f;
    m[2] = -sinAngle;

    m[4] = 0.0f;
    m[5] = 1.0f;
    m[6] = 0.0f;

    m[8] = sinAngle;
    m[9] = 0.0f;
    m[10] = cosAngle;
}

/**
 * ph_BuildRotationMatrixZ @ 0x820C4020 | size: 0x84
 */
void ph_BuildRotationMatrixZ(void* outMatrix, float angle) {
    float* m = static_cast<float*>(outMatrix);
    const float cosAngle = cosf(angle);
    const float sinAngle = sinf(angle);

    m[0] = cosAngle;
    m[1] = sinAngle;
    m[2] = 0.0f;

    m[4] = -sinAngle;
    m[5] = cosAngle;
    m[6] = 0.0f;

    m[8] = 0.0f;
    m[9] = 0.0f;
    m[10] = 1.0f;
}

// Writes `row` expressed in the axes held by the first three rows of `basis`.
// The fourth lane receives what outRow[0] held before the write.
static void WriteRowInBasis(float* outRow, const float* row, const float* basis) {
    const float previousX = outRow[0];
    const float x = row[0];
    const float y = row[1];
    const float z = row[2];

    outRow[0] = x * basis[0] + y * basis[1] + z * basis[2];
    outRow[1] = x * basis[4] + y * basis[5] + z * basis[6];
    outRow[2] = x * basis[8] + y * basis[9] + z * basis[10];
    outRow[3] = previousX;
}

/**
 * phMatrix33TransposeMultiply @ 0x82296D20 | size: 0x94
 *
 * out = a * transpose(b) for the 3x3 parts of two matrices.
 */
void phMatrix33TransposeMultiply(float* out, const float* a, const float* b) {
    for (int row = 0; row < 3; row++) {
        WriteRowInBasis(out + row * 4, a + row * 4, b);
    }
}

/**
 * phMatrix34TransposeMultiply @ 0x821181C8 | size: 0xB0
 *
 * Converts `matrix` in place from world space to the local space of `parent`,
 * whose first three rows must be orthonormal axes and whose fourth row is the
 * position.
 */
void phMatrix34TransposeMultiply(float* matrix, const float* parent) {
    const float offset[3] = {
        matrix[12] - parent[12],
        matrix[13] - parent[13],
        matrix[14] - parent[14],
    };

    for (int row = 0; row < 3; row++) {
        WriteRowInBasis(matrix + row * 4, matrix + row * 4, parent);
    }
    WriteRowInBasis(matrix + 12, offset, parent);
}

/**
 * phMatrix34_MultiplyTranspose @ 0x8211CC88 | size: 0xCC
 *
 * Out-of-place version of phMatrix34TransposeMultiply.
 */
void phMatrix34_MultiplyTranspose(float* out, const float* matrix, const float* parent) {
    const float offset[3] = {
        matrix[12] - parent[12],
        matrix[13] - parent[13],
        matrix[14] - parent[14],
    };

    for (int row = 0; row < 3; row++) {
        WriteRowInBasis(out + row * 4, matrix + row * 4, parent);
    }
    WriteRowInBasis(out + 12, offset, parent);
}

/**
 * phMatrix33_Multiply @ 0x820D4F88 | size: 0xB8
 *
 * out = a * b for the 3x3 parts. `out` may be one of the operands.
 */
void phMatrix33_Multiply(float* out, const float* a, const float* b) {
    float product[3][3];
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            product[row][column] = a[row * 4] * b[column] + a[row * 4 + 1] * b[4 + column] +
                                   a[row * 4 + 2] * b[8 + column];
        }
    }
    for (int row = 0; row < 3; row++) {
        float* outRow = out + row * 4;
        outRow[3] = outRow[0];
        outRow[0] = product[row][0];
        outRow[1] = product[row][1];
        outRow[2] = product[row][2];
    }
}

/**
 * phMatrix33_ScaleInFrame @ 0x82411A68 | size: 0x10C
 *
 * out = transpose(m) * diag(scale) * m: applies a scale given along the axes of
 * `matrix`, for example an inverse angular inertia.
 */
void phMatrix33_ScaleInFrame(const float* matrix, const float* scale, float* out) {
    float transposed[12];
    float scaled[12];
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            transposed[row * 4 + column] = matrix[column * 4 + row];
            scaled[row * 4 + column] = matrix[row * 4 + column] * scale[row];
        }
    }
    phMatrix33_Multiply(out, transposed, scaled);
}

/**
 * phVec3_LimitAspectRatio @ 0x824119A0 | size: 0xC4
 *
 * Raises components smaller than 1/20 of the largest one to that value.
 */
void phVec3_LimitAspectRatio(float* vector) {
    int largest;
    if (vector[0] >= vector[1]) {
        largest = vector[0] >= vector[2] ? 0 : 2;
    } else {
        largest = vector[1] >= vector[2] ? 1 : 2;
    }

    const float limit = vector[largest];
    for (int axis = 0; axis < 3; axis++) {
        if (axis != largest && vector[axis] * 20.0f < limit) {
            vector[axis] = limit * 0.05f;
        }
    }
}

/**
 * phVec3_InvertSafe @ 0x82296CA8 | size: 0x78
 *
 * out = 1 / vector per component, with FLT_MAX for a zero. The original takes the
 * vector in a VMX register. The w lane is not written.
 */
void phVec3_InvertSafe(float* out, const float* vector) {
    for (int axis = 0; axis < 3; axis++) {
        out[axis] = vector[axis] != 0.0f ? 1.0f / vector[axis] : 3.40282347e+38f;
    }
}

// =============================================================================
// Flash Math object natives
//
// Registered in the table at 0x820AB320. The first two arguments are unused by
// every native; `args` is the first call argument.
// =============================================================================

namespace {

enum swfValueType : uint32_t {
    kSwfValueString0 = 0, // types 0 and 1 are both parsed as text
    kSwfValueString1 = 1,
    kSwfValueBool = 2,
    kSwfValueInt = 3,
    kSwfValueFloat = 4,
};

} // namespace

struct swfValue {
    union {
        float asFloat;
        int32_t asInt;
        uint8_t asBool;
        uint32_t asPointer; // 32-bit address of the text
    };
    uint32_t type; // +0x04, swfValueType
};

/**
 * swfValue_ToFloat @ 0x823FA688 | size: 0xDC
 *
 * Converts a script value to a float. Unknown types give zero.
 */
float swfValue_ToFloat(const swfValue* value) {
    switch (value->type) {
    case kSwfValueString0:
    case kSwfValueString1:
        return static_cast<float>(atof(reinterpret_cast<const char*>(static_cast<uintptr_t>(value->asPointer))));
    case kSwfValueBool:
        return static_cast<float>(value->asBool);
    case kSwfValueInt:
        return static_cast<float>(value->asInt);
    case kSwfValueFloat:
        return value->asFloat;
    default:
        return 0.0f;
    }
}

static void SetFloat(swfValue* result, float value) {
    result->type = kSwfValueFloat;
    result->asFloat = value;
}

/** swfMath_Sin @ 0x823FD888 | size: 0x44 */
void swfMath_Sin(void*, void*, const swfValue* args, swfValue* result) {
    SetFloat(result, sinf(swfValue_ToFloat(args)));
}

/** swfMath_Cos @ 0x823FD8D0 | size: 0x44 */
void swfMath_Cos(void*, void*, const swfValue* args, swfValue* result) {
    SetFloat(result, cosf(swfValue_ToFloat(args)));
}

/** swfMath_Tan @ 0x823FD918 | size: 0x44 */
void swfMath_Tan(void*, void*, const swfValue* args, swfValue* result) {
    SetFloat(result, tanf(swfValue_ToFloat(args)));
}

/** swfMath_Atan @ 0x823FD960 | size: 0x44 */
void swfMath_Atan(void*, void*, const swfValue* args, swfValue* result) {
    SetFloat(result, atanf(swfValue_ToFloat(args)));
}

/** swfMath_Acos @ 0x823FD9A8 | size: 0x44 */
void swfMath_Acos(void*, void*, const swfValue* args, swfValue* result) {
    SetFloat(result, acosf(swfValue_ToFloat(args)));
}

/** swfMath_Asin @ 0x823FD9F0 | size: 0x44 */
void swfMath_Asin(void*, void*, const swfValue* args, swfValue* result) {
    SetFloat(result, asinf(swfValue_ToFloat(args)));
}

/** swfMath_Sqrt @ 0x823FDA38 | size: 0x44 */
void swfMath_Sqrt(void*, void*, const swfValue* args, swfValue* result) {
    SetFloat(result, sqrtf(swfValue_ToFloat(args)));
}

/** swfResult_SetIntZero @ 0x823FDAD8 | size: 0x14 */
void swfResult_SetIntZero(void*, void*, const swfValue*, swfValue* result) {
    result->type = kSwfValueInt;
    result->asInt = 0;
}

/** swfResult_SetFalse @ 0x823FDAF0 | size: 0x14 */
void swfResult_SetFalse(void*, void*, const swfValue*, swfValue* result) {
    result->type = kSwfValueBool;
    result->asBool = 0;
}
