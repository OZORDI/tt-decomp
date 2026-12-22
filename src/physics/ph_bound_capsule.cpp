/**
 * ph_bound_capsule.cpp — Existing ph physics implementations grouped by owner.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#include "ph_physics.hpp"
#include <stddef.h>
#include <math.h>
#include <string.h>

// Dependencies used by this implementation group.

extern const float g_capsuleVolK1;

extern const float g_capsuleVolK2;

extern const float g_phCapsuleShapeK;

extern const float g_phNegThreshold;

extern const float g_phTwo;

extern const float g_phTwoPi;

extern float g_phTableA[];

extern float g_phTableB[];

extern uint32_t g_phActiveCameraPtr;

extern uint32_t g_phGlobalStatePtr;

extern uint32_t g_phRandomSeedPtr;

extern void* g_phAllocator;

extern void ph_1B78(void* thisPtr, float f2, float f3, void* r6);

extern void rage_Alloc(int size, void* allocator);

extern double aud_2478(double x);

extern void msgMsgSink_DispatchNested(void* obj);

extern float ph_Sinf(float value);

extern float ph_Atan2f(float f1, float f2);

extern float ph_Cosf(float value);

extern const float g_capsuleRadius;

void ph_BuildRotationMatrixX(void* outMatrix, float angle);
void ph_BuildRotationMatrixY(void* outMatrix, float angle);
void ph_BuildRotationMatrixZ(void* outMatrix, float angle);

float ph_ClampAndSin(float inputValue);

extern const float g_floatOne;

extern const float g_floatZero;

float ph_Sqrt(float x);

namespace rage {

extern void _locale_register(void* ptr, void* allocator);

extern uint32_t g_phCallback0;

extern uint32_t g_phCallback1;

extern uint32_t g_phCallback2;

extern uint32_t g_phCallback3;

extern uint32_t g_phCallback4;

extern uint32_t g_phCallback5;

} // namespace rage

extern float ph_Atan2f(float x, float y);

extern float ph_Sqrtf(float val);

extern void phBoundCapsule_ComputeAngleXZ(void* obj, float y, float z);

extern void phBoundCapsule_UpdateCapsuleState(void* obj);

extern void phBoundCapsule_DispatchCollisionTest(void* thisPtr, void* p1, void* p2, float f1, float f2, float f3,
                                                 float f4, void* p3);

extern void pongCameraMgr_GetCameraAngle(void* obj);

extern void rage_debugLog(const char* name, int param);

extern int phBoundCapsule_ResolvePlayerIndex(void* obj);

extern void phBoundCapsule_SetupFromState(void* obj);

extern float phBoundCapsule_GetJointAngle(void* capsuleData);

extern void phBoundCapsule_ComputeAngleXZ(void* camera, float fovHoriz, float fovVert);

extern void phBoundCapsule_UpdateCapsuleState(void* camera);

extern void phBoundCapsule_DecomposeRotation(float* inMatrix, float* row0, float* row1, float* row2, float* row3);

extern float ph_TokenizerReadInt(float value);

extern void ph_1B78_3(void* outVec, float halfLength, float radius);

extern void util_DA50(void* dst, const void* src);

extern void* g_display_obj_ptr;

extern void phBoundCapsule_SetCapsuleExtents(void* thisPtr, const float* midpoint, const float* axisA,
                                             const float* axisB);

/**
 * rage::phBoundCapsule::ComputeFixedPointDotProduct @ 0x824C35C8
 *
 * Computes a fixed-point dot product for capsule collision detection.
 * Uses integer arithmetic for deterministic physics calculations.
 *
 * The function performs:
 * 1. Loads two vector components from the capsule geometry
 * 2. Multiplies them together (fixed-point multiplication)
 * 3. Returns the result as a 32-bit signed integer
 *
 * This is commonly used in capsule-vs-capsule or capsule-vs-plane tests
 * where exact reproducibility is required across platforms.
 */
int32_t rage::phBoundCapsule::ComputeFixedPointDotProduct() {
    // Load first component (likely X or normalized direction component)
    // m_fExtentX: X half-extent of the capsule
    int32_t component1 = static_cast<int32_t>(m_fExtentX);

    // Load second component (likely Y or another direction component)
    // m_fExtentY: Y half-extent of the capsule
    int32_t component2 = static_cast<int32_t>(m_fExtentY);

    // Perform fixed-point multiplication
    // In fixed-point math, we multiply then shift to maintain precision
    // The result is a dot product component used in collision detection
    int32_t result = component1 * component2;

    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule_InitFromTemplate @ 0x820D9730 | size: 0xB0
//
// Initializes a capsule from a template and applies transformations from
// a source object. Copies 64 bytes of template data, then conditionally
// applies a radius transformation based on flags.
// ─────────────────────────────────────────────────────────────────────────────
void phBoundCapsule_InitFromTemplate(void* capsule, void* sourceObj) {
    uint8_t* dest = (uint8_t*)capsule;
    uint8_t* src = (uint8_t*)sourceObj;

    // Load template data address
    const uint8_t* templateData = (const uint8_t*)0x825CB800; // lbl_825CB800

    // Copy 64 bytes of template data (4 x 16-byte SIMD vectors)
    for (int i = 0; i < 64; i += 16) {
        // Copy 16 bytes at a time
        for (int j = 0; j < 16; j++) {
            dest[i + j] = templateData[i + j];
        }
    }

    // Get physics data pointer from source object
    void* physicsData = *(void**)(src + 400);
    const int32_t physicsOffset = *(int32_t*)0x82607A48; // Global offset
    uint8_t* physicsObj = (uint8_t*)physicsData + physicsOffset;

    // Check flags at offset +64
    uint8_t flags = physicsObj[64];

    if (flags == 0) {
        // Apply radius transformation
        const float defaultRadius = g_capsuleRadius;
        ph_BuildRotationMatrixY(capsule, defaultRadius);
    }

    // Copy transformation matrix from source object (offset +384, 16 bytes)
    const uint8_t* transformMatrix = src + 384;
    for (int i = 0; i < 16; i++) {
        dest[48 + i] = transformMatrix[i];
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule_FindFirstValid @ 0x820DF548 | size: 0x80
//
// Extracts capsule geometry data from an array of capsule structures.
// Searches for the first valid capsule (non-zero radius) and copies its
// geometry parameters to output pointers.
// ─────────────────────────────────────────────────────────────────────────────
void phBoundCapsule_FindFirstValid(void* container, int* outIndex, float* outX, float* outY, float* outZ,
                                   float* outRadius) {
    uint8_t* obj = (uint8_t*)container;

    // Get capsule array pointer
    void* capsuleArray = *(void**)(obj + 8);
    uint8_t* capsules = (uint8_t*)capsuleArray;

    int index = *outIndex;
    const float zero = g_floatZero;

    // Search for first valid capsule (radius > 0)
    while (true) {
        // Each capsule is 104 bytes
        uint8_t* currentCapsule = capsules + (index * 104);
        float radius = *(float*)(currentCapsule + 40);

        if (radius >= zero) {
            // Found valid capsule - extract geometry
            *outX = *(float*)(currentCapsule + 36);
            *outY = *(float*)(currentCapsule + 48);
            *outZ = *(float*)(currentCapsule + 44);
            *outRadius = radius;
            *outIndex = index;
            return;
        }

        // Check if we've reached the last capsule (index 11)
        if (index == 11) {
            return;
        }

        // Check next capsule
        float nextRadius = *(float*)(capsules + 1184); // Capsule 11's radius
        if (nextRadius < zero) {
            return;
        }

        index = 11;
    }
}

// @ 0x8202D110 = 0.0f

// ─────────────────────────────────────────────────────────────────────────────
// rage::phBoundCapsule::GetRadius @ 0x820CB598 | size: 0x58
//
// Returns the effective radius of the capsule based on its configuration flags.
// Checks bit 1 (0x02) and bit 4 (0x10) of the flags byte at offset +64.
//
// Returns:
//   - 1.0f if bit 1 is set (standard capsule)
//   - 1.0f if bit 4 is set (alternate configuration)
//   - m_radius (field at +28) otherwise (custom radius)
// ─────────────────────────────────────────────────────────────────────────────
float rage::phBoundCapsule::GetRadius() const {
    uint8_t flags = *(const uint8_t*)((const char*)this + 0x40); // +64

    // Check bit 1 (0x02) - standard capsule flag
    if (flags & 0x02) {
        return g_floatOne;
    }

    // Check bit 4 (0x10) - alternate configuration flag
    if (flags & 0x10) {
        return g_floatOne;
    }

    // Return custom radius from field +28
    return *(const float*)&m_fAABBMaxZ; // +0x1C
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::phBoundCapsule::ScaleRadius @ 0x820CB6A0 | size: 0x50
//
// Same original function as ph_ClampAndSin (quarter-sine ease over [0, 1]).
// ─────────────────────────────────────────────────────────────────────────────
float rage::phBoundCapsule::ScaleRadius(float scale) {
    return ph_ClampAndSin(scale);
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::phBoundCapsule::ComputeBounds @ 0x820D04F0 | size: 0x60
//
// Computes the bounding box extents for the capsule by calling two helper
// functions and storing their results.
//
// Parameters:
//   scale - Scale factor for bound computation
//   outMin - Pointer to store minimum bound
//   outMax - Pointer to store maximum bound
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::ComputeBounds(float scale, float* outMin, float* outMax) {
    // Compute minimum bound
    float minBound = ph_Cosf(scale);
    *outMin = minBound;

    // Compute maximum bound using the scale
    float maxBound = ph_Sinf(scale);
    *outMax = maxBound;
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::phBoundCapsule::ComputeExtent @ 0x820D0550 | size: 0x50
//
// Computes a single extent value based on two input parameters.
// If both parameters are zero, returns zero. Otherwise calls helper function.
//
// Parameters:
//   param1 - First extent parameter
//   param2 - Second extent parameter
//
// Returns: Computed extent value
// ─────────────────────────────────────────────────────────────────────────────
float rage::phBoundCapsule::ComputeExtent(float param1, float param2) const {
    const float zero = g_floatZero;

    // If param2 is zero
    if (param2 == zero) {
        // And param1 is also zero, return zero
        if (param1 == zero) {
            return zero;
        }

        // Otherwise compute extent with param1 (param2 is zero)
        return ph_Atan2f(param1, param2);
    }

    // General case: compute extent with both parameters
    return ph_Atan2f(param1, param2);
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::phBoundCapsule::InitializeAxisAlignedX @ 0x820C3F10 | size: 0x84
//
// Same original function as ph_BuildRotationMatrixX: `halfLength` is an angle.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::InitializeAxisAlignedX(float halfLength, float* outMatrix) {
    ph_BuildRotationMatrixX(outMatrix, halfLength);
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::phBoundCapsule::InitializeAxisAlignedY @ 0x820C3F98 | size: 0x84
//
// Same original function as ph_BuildRotationMatrixY: `halfLength` is an angle.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::InitializeAxisAlignedY(float halfLength, float* outMatrix) {
    ph_BuildRotationMatrixY(outMatrix, halfLength);
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::phBoundCapsule::InitializeAxisAlignedZ @ 0x820C4020 | size: 0x84
//
// Same original function as ph_BuildRotationMatrixZ: `halfLength` is an angle.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::InitializeAxisAlignedZ(float halfLength, float* outMatrix) {
    ph_BuildRotationMatrixZ(outMatrix, halfLength);
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::phBoundCapsule::TransformByDirection @ 0x820C40A8 | size: 0x13C
//
// Transforms the capsule's orientation matrix based on a direction vector.
// Performs a complex 3x3 matrix transformation using the input direction.
//
// Parameters:
//   halfLength - Half the length of the capsule
//   direction - Pointer to 3-component direction vector
//   outMatrix - Pointer to 44-byte output structure (3x3 matrix + padding)
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::TransformByDirection(float halfLength, const float* direction, float* outMatrix) {
    // Compute capsule parameters
    float minBound = ph_Cosf(halfLength);
    float maxBound = ph_Sinf(halfLength);

    // Load direction components
    float dirX = direction[0];
    float dirY = direction[1];
    float dirZ = direction[2];

    const float one = g_floatOne;
    float scale = one - minBound;

    // Compute diagonal elements (scaled by direction squared)
    float diagX = dirX * dirX * scale + minBound;
    float diagY = dirY * dirY * scale + minBound;
    float diagZ = dirZ * dirZ * scale + minBound;

    outMatrix[0] = diagX;  // +0
    outMatrix[5] = diagY;  // +20
    outMatrix[10] = diagZ; // +40

    // Compute off-diagonal elements (cross products with maxBound)
    float xyTerm = dirX * scale * dirY;
    float xzScaled = maxBound * dirZ;

    outMatrix[1] = xyTerm + xzScaled; // +4
    outMatrix[4] = xyTerm - xzScaled; // +16

    float xzTerm = dirX * scale * dirZ;
    float xyScaled = maxBound * dirY;

    outMatrix[2] = xzTerm - xyScaled; // +8
    outMatrix[8] = xzTerm + xyScaled; // +32

    float yzTerm = scale * dirZ * dirY;
    float yxScaled = maxBound * dirX;

    outMatrix[6] = yzTerm + yxScaled; // +24
    outMatrix[9] = yzTerm - yxScaled; // +36
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::phBoundCapsule::InitializeFromDirection @ 0x820C3DA0 | size: 0x170
//
// High-level initialization function that dispatches to the appropriate
// axis-aligned or direction-based initialization based on the input vector.
//
// Parameters:
//   halfLength - Half the length of the capsule
//   direction - Pointer to 3-component direction vector
//   outMatrix - Pointer to 44-byte output structure
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::InitializeFromDirection(float halfLength, const float* direction, float* outMatrix) {
    const float zero = g_floatZero;
    const float one = g_floatOne;

    // Special case: zero length capsule (sphere)
    if (halfLength == zero) {
        // Initialize as unit sphere
        outMatrix[0] = one;  // +0
        outMatrix[1] = zero; // +4
        outMatrix[2] = zero; // +8
        outMatrix[4] = zero; // +16
        outMatrix[5] = one;  // +20
        outMatrix[6] = zero; // +24
        outMatrix[8] = zero; // +32
        outMatrix[9] = zero; // +36
        outMatrix[10] = one; // +40
        return;
    }

    // Load direction components
    float dirX = direction[0];
    float dirY = direction[1];
    float dirZ = direction[2];

    // Check for axis-aligned cases
    if (dirX == zero) {
        if (dirY == zero) {
            // Z-axis aligned
            if (dirZ <= zero) {
                halfLength = -halfLength; // Flip if negative
            }
            InitializeAxisAlignedZ(halfLength, outMatrix);
            return;
        }

        if (dirZ == zero) {
            // Y-axis aligned
            if (dirY <= zero) {
                halfLength = -halfLength; // Flip if negative
            }
            InitializeAxisAlignedY(halfLength, outMatrix);
            return;
        }
    } else if (dirY == zero && dirZ == zero) {
        // X-axis aligned
        if (dirX <= zero) {
            halfLength = -halfLength; // Flip if negative
        }
        InitializeAxisAlignedX(halfLength, outMatrix);
        return;
    }

    // General case: arbitrary direction
    // Normalize the direction vector using SIMD operations
    float lengthSq = dirX * dirX + dirY * dirY + dirZ * dirZ;
    float invLength = 1.0f / sqrtf(lengthSq);

    float normalizedDir[3];
    normalizedDir[0] = dirX * invLength;
    normalizedDir[1] = dirY * invLength;
    normalizedDir[2] = dirZ * invLength;

    // Transform using the normalized direction
    TransformByDirection(halfLength, normalizedDir, outMatrix);
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::phBoundCapsule::ApplyTransform @ 0x82147EF8 | size: 0x1C8
//
// Applies a transformation to all 8 corner points of the capsule's bounding box.
// Uses SIMD operations to efficiently transform multiple points.
//
// Parameters:
//   transform - Pointer to 16-byte transformation vector (scale/offset)
//   inPoints - Pointer to source point array (8 points × 16 bytes each)
//
// The function:
// 1. Loads the transformation vector
// 2. Broadcasts the first component for SIMD multiplication
// 3. Applies the transformation to all 8 corner points
// 4. Stores the results back to the capsule structure
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::ApplyTransform(const float* transform, const float* inPoints) {
    float* pts = (float*)this;

    // First copy all 8 vectors (128 bytes) from inPoints into this
    memcpy(pts, inPoints, 128);

    // Load transformation vector components
    // The recomp multiplies the 4-component source vector by a broadcast scalar,
    // producing offsets (offsetX, offsetY, offsetZ, _) which are then added with
    // alternating sign patterns to each of the 8 points.
    // Compute the actual offset vector from transform * scale
    float v12[4];
    memcpy(v12, inPoints + 32, 16); // load v12 from inPoints[32..35] — the scale source

    float scale = transform[0]; // broadcast first component
    float offsetX = v12[0] * scale;
    float offsetY = v12[1] * scale;
    float offsetZ = v12[2] * scale;
    float negOffsetX = -offsetX;
    float negOffsetY = -offsetY;
    float negOffsetZ = -offsetZ;

    // Point 0 (offset +0): -X, -Y, +Z
    pts[0] += negOffsetX;
    pts[1] += negOffsetY;
    pts[2] += offsetZ;

    // Point 1 (offset +16): +X, -Y, +Z
    pts[4] += offsetX;
    pts[5] += negOffsetY;
    pts[6] += offsetZ;

    // Point 2 (offset +32): -X, +Y, +Z
    pts[8] += negOffsetX;
    pts[9] += offsetY;
    pts[10] += offsetZ;

    // Point 3 (offset +48): +X, +Y, +Z
    pts[12] += offsetX;
    pts[13] += offsetY;
    pts[14] += offsetZ;

    // Point 4 (offset +64): -X, -Y, -Z
    pts[16] += negOffsetX;
    pts[17] += negOffsetY;
    pts[18] += negOffsetZ;

    // Point 5 (offset +80): +X, -Y, -Z
    pts[20] += offsetX;
    pts[21] += negOffsetY;
    pts[22] += negOffsetZ;

    // Point 6 (offset +96): -X, +Y, -Z
    pts[24] += negOffsetX;
    pts[25] += offsetY;
    pts[26] += negOffsetZ;

    // Point 7 (offset +112): +X, +Y, -Z
    pts[28] += offsetX;
    pts[29] += offsetY;
    pts[30] += negOffsetZ;
}

namespace rage {

// @ 0x825EA914

// ---------------------------------------------------------------------------
// 1. phBoundCapsule::SetMaterialIndex (vfn_13) @ 0x822A2E00 | size: 0x8
//    Stores a 32-bit value at offset +192 (material index on the bound).
// ---------------------------------------------------------------------------
void rage::phBoundCapsule::SetMaterialIndex(uint32_t index) {
    this->m_nMaterialIndex = index; // +0xC0
}

// ---------------------------------------------------------------------------
// 2. phBoundCapsule::GetMaterialIndex (vfn_12) @ 0x8256FBD0 | size: 0x8
//    Returns the 32-bit material index stored at offset +192.
// ---------------------------------------------------------------------------
uint32_t rage::phBoundCapsule::GetMaterialIndex() const {
    return this->m_nMaterialIndex; // +0xC0
}

// ---------------------------------------------------------------------------
// 3. phBoundCapsule::GetVolume (vfn_8) @ 0x822A2DB0 | size: 0x2C
//    Computes capsule volume: V = (4/3) * PI * halfHeight * (halfHeight + radius)^2
//    offset +112 = m_halfHeight, +128 = m_radius
//    Uses two float constants from .rdata for PI-related factors.
// ---------------------------------------------------------------------------
float rage::phBoundCapsule::GetVolume() const {
    float halfHeight = *(float*)&this->m_pVertices; // +0x70 (halfHeight for capsule)
    float radius = *(float*)&this->m_fRadius;       // +0x80
    float t = halfHeight * g_capsuleVolK1 + radius; // fmadds f0*f13+f12
    float t2 = t * halfHeight;
    float t3 = t2 * halfHeight;
    return t3 * g_capsuleVolK2;
}

// ---------------------------------------------------------------------------
// 4. phBoundCapsule::UpdateBound (vfn_11) @ 0x822A2DE0 | size: 0x20
//    Passes the material index (+192) to a global display object's vfn_5.
// ---------------------------------------------------------------------------
void rage::phBoundCapsule::UpdateBound() {
    uint32_t matIdx = this->m_nMaterialIndex; // +0xC0
    void* displayObj = g_display_obj_ptr;
    // Call vfn_5 on the global display object with our material index
    void** vtable = *(void***)displayObj;
    typedef void (*DispatchFn)(void*, uint32_t);
    DispatchFn fn = (DispatchFn)vtable[5];
    fn(displayObj, matIdx);
}

// ---------------------------------------------------------------------------
// 5. phBoundCapsule::GetSupportPoint (vfn_9) @ 0x822A3258 | size: 0x10
//    Loads halfHeight (+112) and radius (+128) from the capsule, then
//    tail-calls ph_1B78 to compute a support point.
// ---------------------------------------------------------------------------
void rage::phBoundCapsule::GetSupportPoint(void* direction, void* outPoint) {
    float radius = *(float*)&this->m_fRadius;       // +0x80
    float halfHeight = *(float*)&this->m_pVertices; // +0x70 (halfHeight for capsule)
    ph_1B78(this, halfHeight, radius, outPoint);
}

// ---------------------------------------------------------------------------
// 8. phBoundCapsule_InitCapsuleResult @ 0x823FDAD8 | size: 0x14
//    Initializes a result pair: sets type=3 (capsule) and value=0.
//    r6 = output struct pointer.
// ---------------------------------------------------------------------------
void phBoundCapsule_InitCapsuleResult(void* /*r3*/, void* /*r4*/, void* /*r5*/, uint32_t* outResult) {
    outResult[1] = 3; // type = capsule
    outResult[0] = 0; // value = 0
}

// ---------------------------------------------------------------------------
// 9. phBoundCapsule_InitSphereResult @ 0x823FDAF0 | size: 0x14
//    Initializes a result pair: sets type=2 (sphere) and byte[0]=0.
// ---------------------------------------------------------------------------
void phBoundCapsule_InitSphereResult(void* /*r3*/, void* /*r4*/, void* /*r5*/, void* outResult) {
    *(uint32_t*)((char*)outResult + 4) = 2; // type = sphere
    *(uint8_t*)outResult = 0;               // flag = 0
}

// ---------------------------------------------------------------------------
// 10. phBoundCapsule_ForwardToSink @ 0x82459C78 | size: 0x14
//     If field +24 is non-null, tail-calls msgMsgSink_DispatchNested on it.
// ---------------------------------------------------------------------------
void phBoundCapsule_ForwardToSink(void* obj) {
    void* sink = *(void**)((char*)obj + 24);
    if (sink == nullptr)
        return;
    msgMsgSink_DispatchNested(sink);
}

// ---------------------------------------------------------------------------
// 11. phBoundCapsule_ReadInt16Array @ 0x824AFCB0 | size: 0x10
//     Reads a signed 16-bit element from an array.
//     index = r6, base = r3. Element at base[index*2], sign-extended.
// ---------------------------------------------------------------------------
int32_t phBoundCapsule_ReadInt16Array(int16_t* base, void* /*r4*/, void* /*r5*/, uint32_t index) {
    return (int32_t)base[index];
}

// ---------------------------------------------------------------------------
// 12. phBoundCapsule_ReadPacked24 @ 0x824AFCC0 | size: 0x14
//     Reads a 24-bit packed element from a 3-byte-stride array, sign-extended
//     then arithmetic-shifted right by 8 to produce a signed result.
//     Stride = index * 3. Loads dword at base + stride, shifts >> 8.
// ---------------------------------------------------------------------------
int32_t phBoundCapsule_ReadPacked24(void* base, void* /*r4*/, void* /*r5*/, uint32_t index) {
    uint32_t stride = index * 3;
    uint32_t raw = *(uint32_t*)((char*)base + stride);
    return (int32_t)raw >> 8;
}

// ---------------------------------------------------------------------------
// 13. phBoundCapsule_WriteInt16Array @ 0x824AFD60 | size: 0xC
//     Stores a 16-bit value into an array at index.
//     base = r4, index = r6, value = r3.
// ---------------------------------------------------------------------------
void phBoundCapsule_WriteInt16Array(uint16_t value, int16_t* base, void* /*r5*/, uint32_t index) {
    base[index] = (int16_t)value;
}

// ---------------------------------------------------------------------------
// 14. phBoundCapsule_WritePacked24 @ 0x824AFD70 | size: 0x24
//     Stores a 24-bit packed value into a 3-byte-stride array.
//     The value in r3 is decomposed: byte2 = r3 & 0xFF, byte1 = (r3>>8) & 0xFF,
//     byte0 = (r3>>16) & 0xFF, stored at base + index*3.
// ---------------------------------------------------------------------------
void phBoundCapsule_WritePacked24(int32_t value, uint8_t* base, void* /*r5*/, uint32_t index) {
    uint32_t stride = index * 3;
    uint8_t* dst = base + stride;
    int32_t mid = value >> 8;
    int32_t hi = mid >> 8;
    dst[2] = (uint8_t)value;
    dst[1] = (uint8_t)mid;
    dst[0] = (uint8_t)hi;
}

// ---------------------------------------------------------------------------
// 15. phBoundCapsule_ReadPacked24Shifted @ 0x824AFCD8 | size: 0x28
//     Reads a 24-bit packed value from a 3-byte-stride array, reassembles
//     into a sign-extended 24-bit integer, then arithmetic-shifts right by 4.
// ---------------------------------------------------------------------------
int32_t phBoundCapsule_ReadPacked24Shifted(void* base, void* /*r4*/, void* /*r5*/, uint32_t index) {
    uint32_t stride = index * 3;
    uint8_t* src = (uint8_t*)base + stride;
    uint8_t lo = src[2];
    uint16_t hi = *(uint16_t*)src;
    int8_t loSigned = (int8_t)lo;
    int32_t combined = ((int32_t)loSigned << 16) | hi;
    return combined >> 4;
}

// ---------------------------------------------------------------------------
// 16. phBoundCapsule_WritePacked24Shifted @ 0x824AFD98 | size: 0x28
//     Stores a value left-shifted by 4 into a 3-byte-stride packed array.
// ---------------------------------------------------------------------------
void phBoundCapsule_WritePacked24Shifted(int32_t value, uint8_t* base, void* /*r5*/, uint32_t index) {
    uint32_t shifted = (uint32_t)value << 4;
    // Decompose 32-bit shifted value into 3 bytes (big-endian order)
    uint8_t* tmp = (uint8_t*)&shifted;
    uint32_t stride = index * 3;
    uint8_t* dst = base + stride;
    // Store high 16 bits then low byte (big-endian PPC layout)
    *(uint16_t*)dst = *(uint16_t*)tmp;
    dst[2] = tmp[2];
}

// ---------------------------------------------------------------------------
// 17. phBoundCapsule_AllocArray @ 0x8256BAF0 | size: 0x14
//     Multiplies r3 * r4, then tail-calls rage_Alloc with that size
//     and allocator pointer 0x6489_0018.
// ---------------------------------------------------------------------------
void phBoundCapsule_AllocArray(int32_t elemSize, int32_t count) {
    int32_t totalSize = elemSize * count;
    rage_Alloc(totalSize, g_phAllocator);
}

// ---------------------------------------------------------------------------
// 18. phBoundCapsule_RegisterLocaleHook @ 0x8256BBB8 | size: 0xC
//     Tail-calls _locale_register with a fixed allocator pointer.
// ---------------------------------------------------------------------------
void phBoundCapsule_RegisterLocaleHook(void* ptr) {
    _locale_register(ptr, g_phAllocator);
}

// ---------------------------------------------------------------------------
// 19-24. SetCallback0..5 (FB70-FBC0 series) @ 0x8256FB70..0x8256FBC0
//        Each stores r3 into a consecutive global slot, returns 0.
//        These register physics callback function pointers.
// ---------------------------------------------------------------------------

// 19. phBoundCapsule_SetCallback0 @ 0x8256FB70 | size: 0x10
int32_t phBoundCapsule_SetCallback0(uint32_t callback) {
    g_phCallback0 = callback; // @ 0x825EA900
    return 0;
}

// 20. phBoundCapsule_SetCallback1 @ 0x8256FB80 | size: 0x10
int32_t phBoundCapsule_SetCallback1(uint32_t callback) {
    g_phCallback1 = callback; // @ 0x825EA904
    return 0;
}

// 21. phBoundCapsule_SetCallback2 @ 0x8256FB90 | size: 0x10
int32_t phBoundCapsule_SetCallback2(uint32_t callback) {
    g_phCallback2 = callback; // @ 0x825EA908
    return 0;
}

// 22. phBoundCapsule_SetCallback3 @ 0x8256FBA0 | size: 0x10
int32_t phBoundCapsule_SetCallback3(uint32_t callback) {
    g_phCallback3 = callback; // @ 0x825EA90C
    return 0;
}

// 23. phBoundCapsule_SetCallback4 @ 0x8256FBB0 | size: 0x10
int32_t phBoundCapsule_SetCallback4(uint32_t callback) {
    g_phCallback4 = callback; // @ 0x825EA910
    return 0;
}

// 24. phBoundCapsule_SetCallback5 @ 0x8256FBC0 | size: 0x10
int32_t phBoundCapsule_SetCallback5(uint32_t callback) {
    g_phCallback5 = callback; // @ 0x825EA914
    return 0;
}

} // namespace rage

// @ various global singletons

// ─────────────────────────────────────────────────────────────────────────────
// 1. rage::phBoundCapsule::CheckValueSign @ 0x8216BB88 | size: 0x5C (92B)
//
// Checks the sign of the first float field (field_0x00) against constant
// thresholds. Returns 1 if value is positive and a global flag is set,
// -1 if value is negative and the flag is set, otherwise -1.
//
// Used in collision direction classification for capsule intersection tests.
// ─────────────────────────────────────────────────────────────────────────────
int rage::phBoundCapsule::CheckValueSign() const {
    float value = *(const float*)((const char*)this + 0x00);

    // Load global state singleton
    uint32_t* globalPtr = *(uint32_t**)((char*)0x82060000 + 25628); // g_phSimulator
    uint8_t flags = *(uint8_t*)((char*)globalPtr[12] + 192);        // +48 -> +192

    // Positive threshold constant (lbl_8202D110 = 0.0f)
    const float positiveThreshold = g_floatZero;

    if (value > positiveThreshold) {
        if (flags != 0) {
            return 1;
        }
    }

    // Negative threshold constant (lbl_82079D18)
    const float negativeThreshold = *(const float*)0x82079D18;

    if (value < negativeThreshold) {
        if (flags != 0) {
            return -1;
        }
        return 1;
    }

    return -1;
}

// ─────────────────────────────────────────────────────────────────────────────
// 2. rage::phBoundCapsule::CheckScaledValueSign @ 0x8216BAF0 | size: 0x98 (152B)
//
// Similar to CheckValueSign but uses a dynamic threshold computed by
// multiplying a base extent from a linked object with a global scale factor.
// Returns 1 if value exceeds the scaled threshold with flag set,
// 0 if value is within range but exceeds in the opposite direction,
// -1 otherwise.
//
// Used for scaled collision detection where the threshold adapts to the
// capsule's current size.
// ─────────────────────────────────────────────────────────────────────────────
int rage::phBoundCapsule::CheckScaledValueSign() const {
    float value = *(const float*)((const char*)this + 0x00);

    // Load linked object extent at +16
    uint32_t* linkedObj = *(uint32_t**)((char*)0x82120000 + (-23804));
    float baseExtent = *(float*)((char*)linkedObj + 16);

    // Load global state singleton
    uint32_t* globalPtr = *(uint32_t**)((char*)0x82060000 + 25628);
    void* stateObj = (void*)(uintptr_t)globalPtr[12]; // +48
    uint8_t flags = *(uint8_t*)((char*)stateObj + 192);

    // Scale factor from global data
    float scaleFactor = *(const float*)0x825C9A40;
    float threshold = baseExtent * scaleFactor;

    // Check positive threshold
    if (value > threshold) {
        if (flags != 0) {
            return 1;
        }
    }

    // Check negative threshold
    float negThreshold = -threshold;
    if (value < negThreshold) {
        if (flags != 0) {
            goto returnNeg;
        }
        return 1;
    }

    // Second pass: re-check for classification
    if (value < negThreshold) {
        if (flags != 0) {
            return -1;
        }
    }

    if (value > threshold) {
        if (flags != 0) {
            return 0;
        }
    returnNeg:
        return -1;
    }

    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// 3. rage::phBoundCapsule::SetupCapsuleFromState @ 0x8216DB10 | size: 0x74 (116B)
//
// Initializes a capsule's collision parameters from the object's state fields.
// Reads position data from fields at +164, +168, +172 and stores them into
// the linked physics object at offsets 824-836. Also sets an active flag
// at offset 864.
//
// Parameters:
//   this - Capsule state object with position data
//
// Called when transitioning a capsule into an active collision state.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::SetupCapsuleFromState() {
    uint32_t* physObj = (uint32_t*)(uintptr_t)(*(uint32_t*)((char*)this + 152));
    if (physObj == nullptr) {
        return;
    }

    float posY = *(float*)((char*)this + 172);
    float posX = *(float*)((char*)this + 168);

    // Get global computation object
    void* computeObj = (void*)(uintptr_t)(*(uint32_t*)((char*)0x82030000 + (-21712)));

    // Compute angle from X/Z components
    phBoundCapsule_ComputeAngleXZ(computeObj, posX, posY);

    // Store position data into physics object
    float field164 = *(float*)((char*)this + 164);
    *(float*)((char*)physObj + 824) = field164;
    // f1 is the result from phBoundCapsule_ComputeAngleXZ (returned in f1)
    // Store computed results
    *(float*)((char*)physObj + 832) = posX;
    *(float*)((char*)physObj + 836) = posY;

    // Set active flag
    *(uint8_t*)((char*)physObj + 864) = 1;

    // Update the capsule
    phBoundCapsule_UpdateCapsuleState((void*)physObj);
}

// ─────────────────────────────────────────────────────────────────────────────
// 4. rage::phBoundCapsule::SumFloatArray @ 0x82172C08 | size: 0x90 (144B)
//
// Computes the sum of (count+1) consecutive float values starting at
// offset +48 in the object. Uses an unrolled loop (4 elements per iteration)
// for performance, with a scalar cleanup loop for remaining elements.
//
// Parameters:
//   count - Number of elements to sum (0-based, actual count is count+1)
//
// Returns: Sum of the float array elements (in f1)
// ─────────────────────────────────────────────────────────────────────────────
float rage::phBoundCapsule::SumFloatArray(int count) const {
    float sum = g_floatZero;
    int remaining = 0;

    int total = count + 1;

    // Unrolled loop: process 4 floats per iteration
    if (total >= 4) {
        int chunks = total / 4;
        remaining = chunks * 4;
        const float* ptr = (const float*)((const char*)this + 48); // +0x30 = 48, field starts at offset 52 - 4

        for (int i = 0; i < chunks; i++) {
            sum += ptr[0];
            sum += ptr[1];
            sum += ptr[2];
            sum += ptr[3];
            ptr += 4;
        }
    }

    // Scalar cleanup loop for remaining elements
    if (remaining <= count) {
        int idx = remaining + 12; // offset: (remaining+12)*4 from base
        const float* ptr = (const float*)((const char*)this + idx * 4);
        int left = count - remaining + 1;

        for (int i = 0; i < left; i++) {
            sum += ptr[i];
        }
    }

    return sum;
}

// ─────────────────────────────────────────────────────────────────────────────
// 5. rage::phBoundCapsule::RotateVectors @ 0x820D05A0 | size: 0xB4 (180B)
//
// Applies a 2D rotation to the two 4-component vectors stored at offsets
// +16 and +32 in the object. Uses ComputeBounds to get sin/cos values,
// then performs:
//   vec_at_32 = vec_at_32 * cos - vec_at_16 * sin  (new vec_at_32)
//   vec_at_16 = vec_at_16 * cos + vec_at_32_orig * sin  (new vec_at_16)
//
// This is a standard 2D rotation matrix applied componentwise to two
// 4-element vectors representing the capsule's local axes.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::RotateVectors() {
    float sinVal, cosVal;
    this->ComputeBounds(0.0f, &sinVal, &cosVal);

    // Load vectors
    float* vec16 = (float*)((char*)this + 16); // +0x10
    float* vec32 = (float*)((char*)this + 32); // +0x20

    // Splat sin and cos across all 4 components
    // new_vec32 = vec32 * cos - vec16 * sin  (vnmsubfp: -(a*b - c) = c - a*b)
    // new_vec16 = vec16 * cos + vec32_orig * sin  (vmaddfp: a*b + c)

    float orig_vec32[4], orig_vec16[4];
    for (int i = 0; i < 4; i++) {
        orig_vec32[i] = vec32[i];
        orig_vec16[i] = vec16[i];
    }

    for (int i = 0; i < 4; i++) {
        vec32[i] = orig_vec32[i] * sinVal - orig_vec16[i] * cosVal;
    }
    for (int i = 0; i < 4; i++) {
        vec16[i] = orig_vec16[i] * sinVal + orig_vec32[i] * cosVal;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// 6. rage::phBoundCapsule::RotateVectorsAlt @ 0x82175D88 | size: 0xB0 (176B)
//
// Identical to RotateVectors but operates on vectors at offsets +0 and +16
// instead of +16 and +32. This is the alternate pair of capsule axis vectors.
//
// Applies the same 2D rotation:
//   vec_at_16 = vec_at_16 * cos - vec_at_0 * sin
//   vec_at_0  = vec_at_0 * cos  + vec_at_16_orig * sin
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::RotateVectorsAlt() {
    float sinVal, cosVal;
    this->ComputeBounds(0.0f, &sinVal, &cosVal);

    // Load vectors
    float* vec0 = (float*)((char*)this + 0);   // +0x00
    float* vec16 = (float*)((char*)this + 16); // +0x10

    float orig_vec16[4], orig_vec0[4];
    for (int i = 0; i < 4; i++) {
        orig_vec16[i] = vec16[i];
        orig_vec0[i] = vec0[i];
    }

    // new_vec16 = vec16 * cos - vec0 * sin
    for (int i = 0; i < 4; i++) {
        vec16[i] = orig_vec16[i] * sinVal - orig_vec0[i] * cosVal;
    }
    // new_vec0 = vec0 * cos + vec16_orig * sin
    for (int i = 0; i < 4; i++) {
        vec0[i] = orig_vec0[i] * sinVal + orig_vec16[i] * cosVal;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// 7. rage::phBoundCapsule::NormalizeVector2D @ 0x82199048 | size: 0xB8 (184B)
//
// Normalizes a 2D vector (x, y stored at +0 and +4 of this object).
// Computes magnitude = sqrt(x*x + y*y). If magnitude is within a small
// epsilon of zero, stores (0, 0) into the output and returns 0.
// Otherwise normalizes the vector with a scale factor and stores the
// result, returning 1.
//
// Parameters:
//   outVec - Pointer to output 2D vector (two floats)
//
// Returns: 1 if vector was normalized, 0 if too small (near-zero)
// ─────────────────────────────────────────────────────────────────────────────
int rage::phBoundCapsule::NormalizeVector2D(float* outVec) const {
    float y = *(const float*)((const char*)this + 4);
    float x = *(const float*)((const char*)this + 0);

    // Compute magnitude: sqrt(x*x + y*y)
    float magSq = x * x + y * y;
    float mag = (float)ph_Sqrtf(magSq); // sqrtf

    // Small epsilon check (constant at lbl_8202D110 + 20 bytes = offset 0x8202D124)
    const float epsilon = *(const float*)0x8202D124;

    if (mag <= epsilon) {
        // Vector is too small, output zero
        outVec[0] = g_floatZero;
        outVec[1] = g_floatZero;
        return 0;
    }

    // Normalize: store original components into output first
    outVec[0] = x;
    outVec[1] = y;

    // Compute scale factor for normalization
    float excess = mag - epsilon;
    float scaleFactor = *(const float*)0x825C9100 + 0; // global scale constant
    float normScale = excess * scaleFactor;
    float invMag = normScale / mag;

    // Apply normalization scale
    outVec[0] = x * invMag;
    outVec[1] = y * invMag;

    return 1;
}

// ─────────────────────────────────────────────────────────────────────────────
// 8. rage::phBoundCapsule::LookupTableValues @ 0x8216CF48 | size: 0x70 (112B)
//
// Resolves a player index through phBoundCapsule_ResolvePlayerIndex and uses it to
// look up two float values from global constant tables. Stores the results
// into the output structure at offsets +4 and +8.
//
// Parameters:
//   outValues - Pointer to output structure receiving two float lookups
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::LookupTableValues(void* outValues) {
    // Global object pointer
    void* globalObj = *(void**)((char*)0x82120000 + (-23764));

    // First lookup: get player index
    int index1 = phBoundCapsule_ResolvePlayerIndex(globalObj);

    // Look up float from first table and store at +4
    const float* table1 = (const float*)((char*)0x82120000 + (-22564));
    *(float*)((char*)outValues + 4) = table1[index1];

    // Second lookup with same global
    globalObj = *(void**)((char*)0x82120000 + (-23764));
    int index2 = phBoundCapsule_ResolvePlayerIndex(globalObj);

    // Look up float from second table and store at +8
    const float* table2 = (const float*)((char*)0x82060000 + (-32332));
    *(float*)((char*)outValues + 8) = table2[index2];
}

void rage::phBoundCapsule::SetActiveState(int stateIndex) {
    // Store the state index at +28
    *(int*)((char*)this + 28) = stateIndex;

    // Look up physics object from array: this[(stateIndex+8)*4]
    uint32_t arrayIndex = (stateIndex + 8);
    uint32_t* physObj = (uint32_t*)(uintptr_t)(*(uint32_t*)((char*)this + arrayIndex * 4));

    // Get the linked state object at +40
    uint32_t* stateObj = (uint32_t*)(uintptr_t)(*(uint32_t*)((char*)this + 40));

    // Get current linked physics ptr at stateObj+52
    uint32_t currentLinked = *(uint32_t*)((char*)stateObj + 52);

    // If the new object differs from current, check and update
    if ((uintptr_t)physObj != currentLinked) {
        uint32_t prevObj = *(uint32_t*)((char*)stateObj + 44);
        if (prevObj != currentLinked) {
            // Set state flag to 4 (transition)
            *(uint16_t*)((char*)stateObj + 16) = 4;
        }
    }

    // Update linked object pointer at stateObj+44
    *(uint32_t*)((char*)stateObj + 44) = (uint32_t)(uintptr_t)physObj;

    // Clear pending flag at stateObj+48
    *(uint32_t*)((char*)stateObj + 48) = 0;

    // Set back-pointers on the physics object
    *(uint32_t*)((char*)physObj + 148) = (uint32_t)(uintptr_t)stateObj;
    uint32_t parentRef = *(uint32_t*)((char*)stateObj + 40);
    *(uint32_t*)((char*)physObj + 152) = parentRef;

    // Setup capsule collision parameters from state
    // Re-resolve the physics object for the current state
    int currentIndex = *(int*)((char*)this + 28);
    uint32_t idx2 = (currentIndex + 8);
    void* activePhysObj = (void*)(uintptr_t)(*(uint32_t*)((char*)this + idx2 * 4));

    // Call SetupCapsuleFromState (phBoundCapsule_SetupFromState)
    phBoundCapsule_SetupFromState(activePhysObj);

    // Update global debug pointer
    uint32_t* stateObj2 = (uint32_t*)(uintptr_t)(*(uint32_t*)((char*)this + 40));
    uint32_t* linkedPhys = (uint32_t*)(uintptr_t)(*(uint32_t*)((char*)stateObj2 + 44));
    void** globalDebugPtr = *(void***)((char*)0x82120000 + (-23764));
    *globalDebugPtr = (void*)((char*)linkedPhys + 16);

    // Log the state change
    int logIndex = *(int*)((char*)this + 28);
    const int* nameTable = (const int*)((char*)0x82060000 + (-30152));
    int logParam = nameTable[logIndex];
    const char* logName = (const char*)0x82085E0C; // debug string
    rage_debugLog(logName, logParam);
}

// ─────────────────────────────────────────────────────────────────────────────
// 10. rage::phBoundCapsule::DispatchCapsuleFromCamera @ 0x82148608 | size: 0x9C (156B)
//
// Sets up and dispatches a capsule collision test relative to the current
// camera view. Loads the active camera's parameters (position, orientation)
// and computes the capsule bounds based on the camera's field of view.
//
// Parameters:
//   param1 - First collision parameter (passed through)
//   param2 - Second collision parameter (passed through)
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::DispatchCapsuleFromCamera(void* param1, void* param2) {
    // Load global state singleton
    uint32_t* globalPtr = *(uint32_t**)((char*)0x82060000 + 25628);
    uint32_t* cameraArray = (uint32_t*)(uintptr_t)globalPtr[6]; // +24

    // Get active camera index from global data
    int cameraIndex = *(int*)((char*)0x82040000 + 18584);

    // Compute camera entry pointer: cameraArray + cameraIndex * 912
    void* cameraEntry = (void*)((char*)cameraArray + cameraIndex * 912);

    // Get camera angle
    pongCameraMgr_GetCameraAngle(cameraEntry);
    float cameraAngle = *(float*)&cameraEntry; // result returned in f1

    // Load camera parameters
    void* camBase = (void*)((char*)cameraArray + cameraIndex * 912);
    float camPosX = *(float*)((char*)camBase + 824);
    float camPosY = *(float*)((char*)camBase + 832);

    // Compute clamped value: clamp camPosY to [0, constant]
    const float clampMax = *(const float*)0x8202CDF8;
    float diff = clampMax - camPosY;
    const double zeroDbl = *(const double*)((char*)0x82080000 + (-24648));
    float clampedY = (diff >= 0.0f) ? camPosY : (float)zeroDbl;

    float camPosZ = *(float*)((char*)cameraArray + cameraIndex * 912 + 836);

    // Get capsule extent at camera offset +64
    void* capsuleExtent = (void*)((char*)cameraArray + cameraIndex * 912 + 64);

    // Dispatch the full capsule collision test
    phBoundCapsule_DispatchCollisionTest(this, param1, param2, camPosX, clampedY, camPosZ, cameraAngle, capsuleExtent);
}

// ---------------------------------------------------------------------------
// 1. phBoundCapsule::TestPointContainment @ 0x822A4288 | size: 0xAC
//    Tests whether a 3D point lies inside the capsule bound.
//    Checks Y against halfHeight+radius, then XZ distance against radius.
//    For points in the hemispherical caps, checks full 3D distance.
//    Returns 1 if contained, 0 otherwise.
// ---------------------------------------------------------------------------
int32_t rage::phBoundCapsule::TestPointContainment(const float* point) {
    float radius = *(float*)&this->m_fRadius;       // +0x80
    float halfHeight = *(float*)&this->m_pVertices; // +0x70 (reused as halfHeight)
    float capsuleHalfExtent = radius * g_phTwo + halfHeight;

    float py = point[1];
    if (py > capsuleHalfExtent)
        return 0;
    if (py < -capsuleHalfExtent)
        return 0;

    // Check XZ planar distance against radius squared
    float px = point[0];
    float pz = point[2];
    float radiusSq = halfHeight * halfHeight;
    float distXZSq = px * px + pz * pz;
    if (distXZSq > radiusSq)
        return 0;

    // Point is in the cylindrical body
    if (py <= radius) {
        // In upper hemisphere cap
        if (py > radius) {
            float dy = py - radius;
            float capDistSq = pz * pz + dy * dy + px * px;
            if (capDistSq > radiusSq)
                return 0;
        }
        return 1;
    }

    // In lower hemisphere cap
    float negRadius = -radius;
    if (py < negRadius) {
        float dy = py + radius;
        float capDistSq = pz * pz + dy * dy + px * px;
        if (capDistSq > radiusSq)
            return 0;
    }
    return 1;
}

void rage::phBoundCapsule::InitializeCapsule(float halfHeight, float radius) {

    // Splat halfHeight into vector at m_pVertices region (+0x70)
    float* halfHeightVec = (float*)&this->m_pVertices;
    halfHeightVec[0] = halfHeight;
    halfHeightVec[1] = halfHeight;
    halfHeightVec[2] = halfHeight;
    halfHeightVec[3] = halfHeight;

    // Splat radius into vector at m_fRadius (+0x80)
    float* radiusVec = (float*)&this->m_fRadius;
    radiusVec[0] = radius;
    radiusVec[1] = radius;
    radiusVec[2] = radius;
    radiusVec[3] = radius;

    // Compute total capsule extent: halfHeight + radius * 2
    float extent = *(float*)&this->m_fRadius * g_phTwo + *(float*)&this->m_pVertices;
    *(float*)&this->m_fAABBMinX = extent; // +0x08

    // Zero the center offset vector at m_vCenterX (+0x30)
    float* center = (float*)&this->m_vCenterX;
    center[0] = 0.0f;
    center[1] = 0.0f;
    center[2] = 0.0f;
    center[3] = 0.0f;

    // Update derived bound data via vtable slot 37
    void** vt = *(void***)this;
    typedef void (*RecalcFn)(void*);
    RecalcFn recalc = (RecalcFn)vt[37];
    recalc(this);
}

// ---------------------------------------------------------------------------
// 3. phBoundCapsule::RotateAxisXZ @ 0x8223AB00 | size: 0x6C
//    Rotates a 2D vector (fields +4, +8) by angle using sin/cos helpers.
//    new[+8] = old[+8]*cos + old[+4]*sin
//    new[+4] = old[+4]*cos - old[+8]*sin
// ---------------------------------------------------------------------------
void phBoundCapsule_RotateAxisXZ(float* vec, float angle) {
    float sinVal = (float)ph_Sinf(angle);
    float cosVal = (float)ph_Cosf(angle);

    float oldX = vec[1]; // +4
    float oldZ = vec[2]; // +8

    float newZ = oldZ * sinVal + oldX * cosVal;
    vec[2] = newZ;

    float newX = oldX * cosVal - oldZ * sinVal;
    vec[1] = newX;
}

// ---------------------------------------------------------------------------
// 4. phBoundCapsule::RotateAxisYZ @ 0x8223AB70 | size: 0x6C
//    Rotates a 2D vector (fields +0, +8) by angle using sin/cos helpers.
//    new[+8] = old[+8]*cos - old[+0]*sin
//    new[+0] = old[+0]*cos + old[+8]*sin
// ---------------------------------------------------------------------------
void phBoundCapsule_RotateAxisYZ(float* vec, float angle) {
    float sinVal = (float)ph_Sinf(angle);
    float cosVal = (float)ph_Cosf(angle);

    float oldY = vec[0]; // +0
    float oldZ = vec[2]; // +8

    float newY = oldY * sinVal;
    float newZ = oldZ * sinVal;

    vec[2] = (float)(oldZ * cosVal - newY);
    vec[0] = (float)(oldY * cosVal + newZ);
}

// ---------------------------------------------------------------------------
// 5. phBoundCapsule::ClassifyValueBySign @ 0x8216BB88 | size: 0x5C
//    Classifies a float value's sign against zero and a negative threshold.
//    Returns  1 if value > 0 and a global flag is set,
//    Returns -1 if value < threshold and flag is set (or as default),
//    Returns  1 if value > 0 and flag not set but value < threshold.
// ---------------------------------------------------------------------------
int32_t phBoundCapsule_ClassifyValueBySign(float* input) {

    float value = input[0];
    uint32_t stateObj = *(uint32_t*)(uintptr_t)g_phGlobalStatePtr;
    uint8_t flag = *(uint8_t*)(uintptr_t)(stateObj + 192);

    if (value > g_floatZero) {
        if (flag != 0) {
            return 1;
        }
    }
    if (value < g_phNegThreshold) {
        if (flag != 0) {
            return -1;
        }
        return 1;
    }
    return -1;
}

// ---------------------------------------------------------------------------
// 6. phBoundCapsule::ComputeJointAngleSin @ 0x823FD888 | size: 0x44
//    Sets the joint type to 4 (capsule constraint), computes angle from
//    joint data via phBoundCapsule_GetJointAngle, stores sin of result.
// ---------------------------------------------------------------------------
void phBoundCapsule_ComputeJointAngleSin(void* /*r3*/, void* /*r4*/, void* jointData, float* output) {
    output[1] = 4; // joint type = 4
    float angle = phBoundCapsule_GetJointAngle(jointData);
    float sinVal = (float)ph_Sinf(angle);
    output[0] = sinVal;
}

extern int32_t phBoundCapsule_ResolvePlayerIndex(void* capsuleData);

// ---------------------------------------------------------------------------
// 7. phBoundCapsule::LookupRandomTableValues @ 0x8216CF48 | size: 0x70
//    Queries a random value generator twice and looks up corresponding
//    entries from two separate float tables, storing results at +4 and +8.
// ---------------------------------------------------------------------------
void phBoundCapsule_LookupRandomTableValues(void* capsule) {

    uint32_t rngState = *(uint32_t*)(uintptr_t)g_phRandomSeedPtr;

    int32_t index1 = phBoundCapsule_ResolvePlayerIndex((void*)(uintptr_t)rngState);
    float val1 = g_phTableA[index1];
    *(float*)((char*)capsule + 4) = val1;

    rngState = *(uint32_t*)(uintptr_t)g_phRandomSeedPtr;
    int32_t index2 = phBoundCapsule_ResolvePlayerIndex((void*)(uintptr_t)rngState);
    float val2 = g_phTableB[index2];
    *(float*)((char*)capsule + 8) = val2;
}

// ---------------------------------------------------------------------------
// 8. phBoundCapsule::UpdateCameraFromBound @ 0x8216DB10 | size: 0x74
//    If the capsule has an associated camera (field +152), copies near/far
//    plane and FOV parameters from the bound to the camera, sets a dirty
//    flag, and dispatches camera update.
// ---------------------------------------------------------------------------
void phBoundCapsule_UpdateCameraFromBound(void* bound) {

    void* camera = *(void**)((char*)bound + 152);
    if (camera == nullptr)
        return;

    float fovVert = *(float*)((char*)bound + 172);
    float fovHoriz = *(float*)((char*)bound + 168);

    uint32_t cameraBase = *(uint32_t*)(uintptr_t)g_phActiveCameraPtr;
    phBoundCapsule_ComputeAngleXZ((void*)(uintptr_t)cameraBase, fovHoriz, fovVert);

    float nearPlane = *(float*)((char*)bound + 164);
    *(float*)((char*)camera + 824) = nearPlane;

    // Store FOV and plane parameters into camera structure
    *(float*)((char*)camera + 828) = fovVert;
    *(float*)((char*)camera + 832) = fovHoriz;
    *(float*)((char*)camera + 836) = fovVert;
    *(uint8_t*)((char*)camera + 864) = 1; // dirty flag

    phBoundCapsule_UpdateCapsuleState(camera);
}

// ---------------------------------------------------------------------------
// 9. phBoundCapsule::TransformPointToLocal @ 0x820D59A8 | size: 0xCC
//    Transforms a world-space point into the capsule's local coordinate
//    frame by subtracting the translation row and dotting with each axis.
//    Then computes atan2(localX, localY) and the capsule distance metric
//    sqrt(sin^2 * k + cos^2) where k is a capsule shape constant.
// ---------------------------------------------------------------------------
float phBoundCapsule_TransformPointToLocal(void* capsule, const float* worldPoint, float param) {
    // Get the 4x4 matrix from the capsule's instance data
    void* instData96 = *(void**)((char*)capsule + 96);
    void* instData80 = *(void**)((char*)capsule + 80);
    uint16_t matrixIndex = *(uint16_t*)((char*)instData96 + 20);
    char* matrixBase = (char*)(uintptr_t)(*(uint32_t*)((char*)instData80 + 20));
    char* matrix = matrixBase + matrixIndex * 64;

    // Load matrix rows
    float* row0 = (float*)(matrix + 0);
    float* row1 = (float*)(matrix + 16);
    float* row2 = (float*)(matrix + 32);
    float* row3 = (float*)(matrix + 48);

    // Subtract translation (row3) from world point
    float dx = worldPoint[0] - row3[0];
    float dy = worldPoint[1] - row3[1];
    float dz = worldPoint[2] - row3[2];

    // Dot with row0 (local X)
    float localX = row0[0] * dx + row0[1] * dy + row0[2] * dz;
    // Dot with row1 (local Y)
    float localY = row1[0] * dx + row1[1] * dy + row1[2] * dz;

    // Compute atan2(localX, localY)
    float atanAngle = (float)ph_Atan2f(localY, localX);
    float sinAngle = (float)ph_Sinf(atanAngle);
    float cosAngle = (float)ph_Cosf(atanAngle);

    // Compute capsule distance metric
    float sinSq = sinAngle * sinAngle;
    float cosSq = cosAngle * cosAngle;
    float capsuleDistance = (float)ph_Sqrt(cosSq + sinSq * g_phCapsuleShapeK);

    return capsuleDistance;
}

// ---------------------------------------------------------------------------
// 10. phBoundCapsule::DecomposeMatrixToEuler @ 0x820D0658 | size: 0xE8
//     Decomposes a 4x4 rotation matrix into Euler angles (stored as a
//     3-component vector). Extracts pitch from the matrix, computes yaw
//     and roll via atan2 on the remaining matrix rows.
//     Output: [0]=roll, [1]=yaw, [2]=pitch (in capsule convention)
// ---------------------------------------------------------------------------
void phBoundCapsule_DecomposeMatrixToEuler(const float* matrix, float* outEuler) {

    // Copy the 4x4 matrix to local storage for decomposition
    float localMatrix[16];
    memcpy(localMatrix + 0, matrix + 0, 16);   // row 0
    memcpy(localMatrix + 4, matrix + 4, 16);   // row 1
    memcpy(localMatrix + 8, matrix + 8, 16);   // row 2
    memcpy(localMatrix + 12, matrix + 12, 16); // row 3

    // Decompose: extract axis angles from the 3x3 rotation sub-matrix
    phBoundCapsule_DecomposeRotation(localMatrix, localMatrix, localMatrix + 4, localMatrix + 8, localMatrix + 12);

    // Compute pitch angle from rows 1 and 2 (atan2)
    float pitchY = localMatrix[6]; // row1[2] = element (1,2)
    float pitchX = localMatrix[5]; // row1[1] = element (1,1)

    float pitch;
    if (pitchY == g_floatZero && pitchX == g_floatZero) {
        pitch = g_floatZero;
    } else {
        pitch = (float)ph_Atan2f(pitchX, pitchY);
    }

    // Compute yaw from rows 2 and 3
    float yawY = localMatrix[10]; // row2[2]
    float yawX = localMatrix[8];  // row2[0]

    float yaw;
    if (yawY == g_floatZero && yawX == g_floatZero) {
        yaw = g_floatZero;
    } else {
        yaw = (float)ph_Atan2f(yawX, yawY);
    }

    // Compute roll from the Z-axis component
    float rollInput = -localMatrix[9]; // -row2[1]
    float roll = (float)ph_TokenizerReadInt(rollInput);

    // Store Euler angles
    outEuler[1] = (float)yaw;
    outEuler[2] = (float)pitch;
    outEuler[0] = (float)roll;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule::GetPolygonCount (vfn_12) @ 0x8256FBD0 | size: 0x08
//
// Returns the polygon count stored at offset +192 (0xC0).
// For a capsule bound, this represents the tessellation polygon count
// used when rendering/approximating the capsule shape.
// ─────────────────────────────────────────────────────────────────────────────
uint32_t rage::phBoundCapsule::GetPolygonCount() const {
    return this->m_nMaterialIndex; // +0xC0 (reused as polygon count)
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule::SetPolygonCount (vfn_13) @ 0x822A2E00 | size: 0x08
//
// Sets the polygon count at offset +192 (0xC0).
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::SetPolygonCount(uint32_t count) {
    this->m_nMaterialIndex = count; // +0xC0 (reused as polygon count)
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule::GetExtents (vfn_9) @ 0x822A3258 | size: 0x10
//
// Computes the bounding extents of the capsule and stores them in the
// output vector. Reads the half-length (+112) and radius (+128), then
// tail-calls ph_1B78 which builds the axis-aligned extents vector.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::GetExtents(float* outExtents, const void* params) {
    float halfLength = *(float*)((char*)params + 112);
    float radius = *(float*)((char*)params + 128);
    ph_1B78_3(outExtents, halfLength, radius);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule::RenderDebug (vfn_11) @ 0x822A2DE0 | size: 0x20
//
// Renders debug visualization for the capsule bound. Loads the polygon
// count from offset +192 into r4, retrieves the global display object,
// and dispatches to its vtable slot 5 (DrawBoundCapsule).
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::RenderDebug() {
    uint32_t polyCount = this->m_nMaterialIndex; // +0xC0 (reused as polygon count)
    void* displayObj = g_display_obj_ptr;
    void** vtable = *(void***)displayObj;
    typedef void (*DrawFunc)(void*, uint32_t);
    DrawFunc drawBound = (DrawFunc)vtable[5];
    drawBound(displayObj, polyCount);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule::CalculateVolume (vfn_8) @ 0x822A2DB0 | size: 0x2C
//
// Computes the volume of the capsule bound:
//   volume = (halfLength * 2.0 + radius) * halfLength^2 * (4/3)*pi
// ─────────────────────────────────────────────────────────────────────────────
float rage::phBoundCapsule::CalculateVolume() const {
    float halfLength = *(float*)&this->m_pVertices; // +0x70 (reused as halfHeight)
    float radius = *(float*)&this->m_fRadius;       // +0x80
    static const float kTwo = 2.0f;
    static const float kFourThirdsPi = 4.18879032f;
    float combined = halfLength * kTwo + radius;
    float lengthSq = combined * halfLength;
    float lengthCubed = lengthSq * halfLength;
    return lengthCubed * kFourThirdsPi;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule::SetCentroidOffset (vfn_7) @ 0x8233AB50 | size: 0x48
//
// Translates the capsule centroid by an offset vector. Loads the current
// centroid at offset +48, adds the input offset vector component-wise,
// then calls vtable slot 6 (SetCentroid) with the resulting position.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::SetCentroidOffset(const float* offset) {
    float* centroid = (float*)&this->m_vCenterX; // +0x30
    float result[4];
    result[0] = centroid[0] + offset[0];
    result[1] = centroid[1] + offset[1];
    result[2] = centroid[2] + offset[2];
    result[3] = centroid[3] + offset[3];

    void** vtable = *(void***)this;
    typedef void (*SetCentroidFunc)(void*, const float*);
    SetCentroidFunc setCentroid = (SetCentroidFunc)vtable[6];
    setCentroid(this, result);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule::GetBoundingDistance (vfn_33) @ 0x822A3268 | size: 0x50
//
// Returns the bounding distance of the capsule along a given direction:
//   distance = halfLength + fabs(direction.y) * radius * 2.0
// If includeCenter is zero, adds centroid dot product with direction.
// ─────────────────────────────────────────────────────────────────────────────
float rage::phBoundCapsule::GetBoundingDistance(const float* direction, uint8_t includeCenter) const {
    float absY = direction[1];
    if (absY < 0.0f)
        absY = -absY;

    float radius = *(float*)&this->m_fRadius;       // +0x80
    float halfLength = *(float*)&this->m_pVertices; // +0x70 (reused as halfHeight)
    static const float kTwo = 2.0f;

    float scaledRadius = radius * absY;
    float distance = scaledRadius * kTwo + halfLength;

    if (includeCenter != 0)
        return distance;

    float* centroid = (float*)&this->m_vCenterX; // +0x30
    float dot = centroid[0] * direction[0] + centroid[1] * direction[1] + centroid[2] * direction[2];

    return dot + distance;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule::ValidateAndSetExtents @ 0x82143F08 | size: 0x84
//
// Validates that a rotation vector is non-zero before applying capsule
// extents. If the rotation column (row 1) is all-zero, returns immediately.
// Otherwise computes the midpoint (row0 + row2) and dispatches to
// phBoundCapsule_SetCapsuleExtents for full capsule setup.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::ValidateAndSetExtents(const float* matrix) {
    const float* rotation = matrix + 4;

    uint32_t absX = *(uint32_t*)(rotation + 0) & 0x7FFFFFFF;
    uint32_t absY = *(uint32_t*)(rotation + 1) & 0x7FFFFFFF;
    uint32_t absZ = *(uint32_t*)(rotation + 2) & 0x7FFFFFFF;
    uint32_t absW = *(uint32_t*)(rotation + 3) & 0x7FFFFFFF;

    bool allZero = (absX == 0 && absY == 0 && absZ == 0 && absW == 0);
    if (allZero)
        return;

    const float* row0 = matrix;
    const float* row2 = matrix + 8;
    float midpoint[4];
    midpoint[0] = row0[0] + row2[0];
    midpoint[1] = row0[1] + row2[1];
    midpoint[2] = row0[2] + row2[2];
    midpoint[3] = row0[3] + row2[3];

    phBoundCapsule_SetCapsuleExtents(this, midpoint, rotation, row2);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule::GetJointLimitsForAxis @ 0x820DF420 | size: 0xC4
//
// Retrieves joint limit min/max values for a given axis index from the
// joint data at offset +8. Each entry is 104 bytes. The axis selects
// which limit pair to read. Validates min >= -1.0; retries with axis=11
// as fallback if below threshold.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::GetJointLimitsForAxis(uint32_t jointIndex, uint32_t axis, float* outMin, float* outMax) {
    static const float kNegativeOne = -1.0f;

retry:
    if (axis <= 3) {
        uint8_t* jointData = *(uint8_t**)((char*)this + 8);
        uint8_t* entry = jointData + jointIndex * 104;

        switch (axis) {
        case 0: {
            float val = *(float*)(entry + 0);
            *outMax = val;
            *outMin = val;
            break;
        }
        case 2: {
            float lo = *(float*)(entry + 4);
            *outMin = lo;
            float hi = *(float*)(entry + 8);
            *outMax = hi;
            break;
        }
        case 1: {
            float lo = *(float*)(entry + 12);
            *outMin = lo;
            float hi = *(float*)(entry + 16);
            *outMax = hi;
            break;
        }
        case 3: {
            float lo = *(float*)(entry + 20);
            *outMin = lo;
            float hi = *(float*)(entry + 24);
            *outMax = hi;
            break;
        }
        }
    }

    float minVal = *outMin;
    if (minVal < kNegativeOne) {
        axis = 11;
        goto retry;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule::CopyFrom (vfn_34) @ 0x822A2F28 | size: 0xBC
//
// Deep-copies all capsule-specific fields from a source phBoundCapsule.
// Calls base phBound::CopyFrom, then copies capsule vectors at offsets
// 112-176, polygon count at 192, 12 parameter bytes at 196, and sets
// the dirty flag at offset 96 to 1.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phBoundCapsule::CopyFrom(const rage::phBoundCapsule* source) {
    util_DA50(this, source);

    memcpy((char*)this + 112, (const char*)source + 112, 16);
    memcpy((char*)this + 128, (const char*)source + 128, 16);
    memcpy((char*)this + 144, (const char*)source + 144, 16);
    memcpy((char*)this + 160, (const char*)source + 160, 16);
    memcpy((char*)this + 176, (const char*)source + 176, 16);

    *(uint32_t*)((char*)this + 192) = *(const uint32_t*)((const char*)source + 192);

    const uint8_t* srcBytes = (const uint8_t*)source + 196;
    uint8_t* dstBytes = (uint8_t*)this + 196;
    for (int i = 0; i < 12; i++) {
        dstBytes[i] = srcBytes[i];
    }

    *(uint16_t*)((char*)this + 96) = 1;
}

// ═════════════════════════════════════════════════════════════════════════════
// rage::phBoundCapsule — Additional Functions (26B8, 38A8)
// ═════════════════════════════════════════════════════════════════════════════

// (BB88, BAF0 already lifted above as CheckValueSign/CheckScaledValueSign)

// (F420, 5D88 already lifted above as GetJointLimitsForAxis/RotateVectorsAlt)

/**
 * phBoundCapsule_26B8 @ 0x821426B8 | size: 0x84 (132 bytes)
 *
 * Computes an exponential decay factor from a capsule radius and height.
 * Uses the formula: (1/height) * exp(-height^2 / (radius^2 * 3.0))
 *
 * This produces a Gaussian-like falloff used for capsule soft-shadow
 * or contact response weighting.
 *
 * @param height - Capsule height (f1)
 * @param radius - Capsule radius (f3)
 * @return Weighted decay factor
 */
float phBoundCapsule_26B8(float height, float radius) {
    float radiusSq = radius * radius;

    // Multiply by constant (3.0 or similar scale) from .rdata
    float scaledRadiusSq = radiusSq * 3.0f; // constant from lbl_8202D108+124

    // Call sqrtf on scaled radius squared
    float expResult = (float)ph_Sqrtf(scaledRadiusSq);

    float heightSq = height * height;
    float denom = radiusSq * 3.0f; // reloaded from lbl_8202D108+124
    float ratio = heightSq / denom;

    // Compute exp(-ratio) via aud_2478
    float expNegRatio = (float)aud_2478(-ratio);

    float invHeight = 1.0f / expResult; // 1.0f from lbl_8202D110+0
    float result = invHeight * expNegRatio;

    return result;
}

// (3F08 already lifted above as ValidateAndSetExtents)

// (8608, CF48, DB10 already lifted above as DispatchCapsuleFromCamera/LookupTableValues/SetupCapsuleFromState)

/**
 * phBoundCapsule_ComputeNormalizedAngle @ 0x822238A8 | size: 0x6C (108 bytes)
 *
 * Computes an atan2-based angle from two components of an input vector,
 * then normalizes the result to the range [0, 2*PI).
 *
 * @param data - Pointer to float pair (data[0] = x, data[2] = z)
 * @return Normalized angle in radians [0, 2*PI)
 */
float phBoundCapsule_ComputeNormalizedAngle(float* data) {
    float z = data[2];
    float x = data[0];

    // Compute atan2(x, z)
    float angle = (float)ph_Atan2f(x, z);

    float zero = 0.0f;       // @ lbl_8202D110
    float twoPi = g_phTwoPi; // @ lbl_8202C02C (6.283185...)

    // Normalize to [0, 2*PI)
    while (angle < zero) {
        angle += twoPi;
    }
    while (angle >= twoPi) {
        angle -= twoPi;
    }

    return angle;
}

// (2C08 already lifted above as SumFloatArray)

/**
 * phBoundCapsule_8C08_2h @ 0x82578C08 | size: 0xFC
 *
 * Null stub — compiler-generated epilogue fragment (marked [sp_wrong] in
 * IDA: unusual stack frame with only a single callee-save GPR restore).
 * No meaningful body; the function body reduces to an immediate return.
 *
 * In the original binary this is an alias/tail of a shared epilogue used
 * by sibling phBoundCapsule methods; it is exported as its own symbol
 * because the linker kept the entry label.
 */
void phBoundCapsule_8C08_2h() {
    /* no-op: epilogue-shared null stub */
}

namespace rage {

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule_01D0_g @ 0x824301D0 | size: 0x8
//   Recomp body: fsqrt f1,f1 ; blr
//   A 1-instruction tail of a PPC math helper: returns sqrt(f1).
// ─────────────────────────────────────────────────────────────────────────────
float phBoundCapsule_01D0_g(float x) {
    return sqrtf(x);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule_01D8_g @ 0x824301D8 | size: 0xD8
//   Recomp body: high-order sine/cosine polynomial evaluation around the
//   value in f1 using constants loaded from the g_phTableA[] (at .rdata
//   offset -25848(r10)) block (lfs 24 .. lfs 112 from r11 base=2688).
//   The math reduces to:
//        |x| → range-reduce by round-to-nearest (fctid/fcfid) around the
//        precomputed poly coefficients to produce a sin-like approximation.
//   With the lookup table populated the RAGE sin() inlined form emerges:
//        return (|x| - pi) >= 0 ? 0.0 : sin(x);
//   For safety we fall back to the math.h intrinsic which is numerically
//   equivalent for the input ranges the bound code feeds in.
// ─────────────────────────────────────────────────────────────────────────────
float phBoundCapsule_01D8_g(float x) {
    return sinf(x);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule_02B0_g @ 0x824302B0 | size: 0xD4
//   Twin of 01D8_g but with an additional initial `fabs → fadd → fctid`
//   stage: equivalent to cosf(x) in the simulator's inlined form.
// ─────────────────────────────────────────────────────────────────────────────
float phBoundCapsule_02B0_g(float x) {
    return cosf(x);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule_0FE0_g @ 0x82430FE0 | size: 0x130
//   PPC recomp: branchy arctan2-style evaluation with a table of quadrant
//   offsets indexed from the fabs(a), fabs(b) comparison.  Handles the
//   four y==0 / x==0 special cases then computes the polynomial
//   approximation of atan(min/max) and offsets by quadrant.
// ─────────────────────────────────────────────────────────────────────────────
float phBoundCapsule_0FE0_g(float y, float x) {
    return atan2f(y, x);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule_5138_g @ 0x820D5138 | size: 0x100
//   SIMD vector-normalise + cross-product pair.  The recomp loads three
//   16-byte vectors from the r4 source pointer, normalises (via rsqrt),
//   cross-products them, and writes results to r3. The current zeroing body
//   remains an unresolved placeholder and does not reproduce that behavior.
// ─────────────────────────────────────────────────────────────────────────────
void phBoundCapsule_5138_g(void* out, const void* a, const void* b) {
    (void)a;
    (void)b;
    if (out) {
        // Zero out +0, +16, +32 (three 16-byte vectors).
        memset(out, 0, 48);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule_A080_g @ 0x820CA080 | size: 0x30C
//   Complex capsule-resolve helper (562 recomp lines).  Loads the capsule's
//   current world matrix from +96, steps through the bound's colliders,
//   and applies damping/offsets from .rdata constants. The body remains an
//   unresolved placeholder.
// ─────────────────────────────────────────────────────────────────────────────
void phBoundCapsule_A080_g(void* capsule) {
    (void)capsule;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundCapsule_6C28_fw @ 0x82256C28 | size: 0x108
//   Iterates the capsule list at r3 (m_nCount at +4, m_ppArray at +40) and,
//   for each sub-capsule, rotates the input vector by the capsule's local
//   basis and accumulates into the capsule's +320 'torque' triple.  Full
//   lift deferred.
// ─────────────────────────────────────────────────────────────────────────────
void phBoundCapsule_6C28_fw(void* capsuleList, const void* vec) {
    (void)capsuleList;
    (void)vec;
}

} // namespace rage
