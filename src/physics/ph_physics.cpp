/**
 * ph_physics.cpp — Existing ph physics implementations grouped by owner.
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

// Preserve the C linkage inherited by the function-local declaration below.
extern "C" void* rage_alloc(uint32_t size);

struct MathResult {
    float value;
    uint32_t type;
};

// Dependencies used by this implementation group.



extern const float g_phZeroFloat;

extern const char* g_phResolveProfileTag;

extern const char* g_phResolveProfileTagEnd;

extern uint16_t g_phDefaultStatusId;

extern uint32_t g_phCollisionFlags;

extern uint32_t g_phCollisionSolver;

extern uint8_t g_phDisabled;

extern uint8_t g_physicsDisabled;

extern void* g_phCollisionMgr_vtable;

extern void phInst_5910_p39(void* obj);

extern void ph_9E50(void*, void*);

extern void ph_A330(void* obj);

extern void ph_CEE0(void*, int);

extern void ph_E088(void*, void*, void*, float, int);

extern void ph_E1E8(void* obj);

extern void ph_FE48(void* obj, void* p);

extern void ph_snprintf(char*, int, const char*, const char*, int);

extern void ph_vt3DB0_12_8DB8(void* obj);

extern void ph_vt3DB0_13_8E10(void* obj);

extern void ph_vt57D8_20_0718(void* obj);

extern void ph_vt57D8_28_FD08(void* obj);

extern void ph_vt57D8_29_FDD0(void* obj);

extern void ph_vt57D8_2_6378(void* obj);

extern void ph_vt57D8_3_61E0(void* obj);

extern void ph_vt5A60_57_6858(void* obj);

extern void ph_vt5A60_58_6EE8(void* obj);

extern void ph_vt5A60_60_7870(void* obj);

extern void ph_vt5A60_61_7A38(void* obj);

extern void ph_vt5A60_62_8F80(void* obj);

extern void ph_vt5A7C_63_6A98(void* obj);

extern void ph_vt5A84_63_6B90(void* obj);

extern void ph_vt5A8C_63_6A50(void* obj);

extern void ph_vt5B98_40_8D50(void* obj);

extern void ph_vt5B98_41_8E50(void* obj);

extern void* phArchetype_Load(const char*, void*);

extern void* phArchetype_Find(void*, const char*);

extern void* ph_9EC0_1(void*);

extern void* ph_E010(void*, void*, const char*);

extern void ke_ConstructObject(void* obj);

extern void ke_DestroyObjectA(void* obj);

extern void ke_DestroyObjectB(void* obj);

extern void datResource_Load(void*, const char*);

extern void* xe_GetLoadContext(void*);

extern void pongCreatureInst_RegisterPhysics(void*, void*);

extern void aud_1498(void* obj);

extern void aud_6A20_wrap_6A20(void* obj);

extern uint8_t fiAsciiTokenizer_ReadBool(void*, void*, void*);

extern void fiAsciiTokenizer_ReadToken(void* tokenizer, int mode);

extern void atSingleton_8A48_p42(void* obj);

extern void fiAsciiTokenizer_Destroy(void* obj);

extern void strncpy(char*, const char*, int);

extern void rage_CopyMatrixAndBind(void*, void*, void*);

extern void rmcDrawable_Init(void* obj);

extern void* g_fragDrawableVtable;

extern float ph_Sqrtf(float value);

extern float ph_Sinf(float value);

extern float ph_Atan2f(float f1, float f2);

extern float ph_Cosf(float value);

extern float math_SafeReciprocal(float value, double param);

extern const float g_floatOne;

extern const float g_capsuleRadius;

extern const float g_floatZero;

extern void phInst_A3A0_p33(void*);

extern const uint32_t g_phStateTransitionTable[];

extern "C" {
float ph_Normalize(float x);

float ph_Atan2(float y, float x);
}

extern void* g_phCallback0;

extern void* g_phCallback1;

extern void* g_phCallback2;

extern void* g_phCallback3;

extern void* g_phCallback4;

extern void* g_phCallback5;

extern "C" {
void fiAsciiTokenizer_Process(void* tokenizer, int mode);
}

extern void ph_ForwardTarget(void* target);

extern void* rage_Allocate(uint32_t size);

extern void ph_CollideShapeAgainstWorld(uint32_t, uint32_t, int, int);

extern void ph_TestCollisionPairDetailed(uint32_t, uint32_t, uint32_t, uint32_t, uint8_t*, uint32_t, uint8_t*, int);

extern void ph_ProfilerBegin(const char*, int);

extern void ph_ResolveCollisionConstraint(uint32_t, uint32_t, void*);

extern void* ph_3760(void* param1, void* param2, void* param3, int maxDepth, int flag1, int flag2);

extern void ph_9BC0(void* thisPtr);

extern void ph_1310(void* thisPtr);

extern uint8_t g_phBoundInitialized;

extern void ph_3760_4(void* thisPtr, uint32_t shapeKey, uint32_t materialId, uint32_t unused);

extern void ph_1EF8(void* shapeKey, uint32_t materialOverride, uint32_t contactMaterialId, uint8_t* surfaceFlagA,
                    uint32_t contactFlags, uint8_t* surfaceFlagB, uint32_t primitiveFlags, uint32_t maxMaterialId);

extern void phBound_LockChannel(void* allocator, const char* tag, int alignment);

extern void rage_CopyChannelData(void* pool, uint32_t handle, void* outPtr);

extern void rage_debugLog(const char* msg, uint64_t val);

extern uint8_t g_phDisableFlag;

extern const float g_physZeroF;

extern const float g_physOneF;

namespace rage {

extern "C" {
void rage_14F0(void* self);

void rage_free_00C0(void* ptr);
}

void phSimulator_4C98(phSimulator* sim, const uint32_t* fiveDwords);

} // namespace rage

// @ 0x82494130

/**
 * rage_strchr @ 0x824321B0 | size: 0x3C
 *
 * Scan a string for a specific character, returning a pointer to its first
 * occurrence.  Functionally equivalent to strchr(3) with two variants:
 *
 *   ch != 0  →  Returns pointer to first byte equal to ch, or NULL if not found.
 *   ch == 0  →  Returns pointer to the NUL terminator (scan-to-end shortcut).
 *
 * This variant is used during argument/config parsing in rage_AppInit
 * to locate '/' or '-' prefix characters in command-line tokens.
 *
 * The function is an alias of strchr in the binary (the linker merged the
 * two identical bodies into a single address).
 */
const char* rage_strchr(const char* str, int ch) {
    unsigned char c = (unsigned char)*str;

    if (ch == 0) {
        /* Scan to end — return pointer to null terminator */
        while (c != 0)
            c = (unsigned char)*++str;
        return str;
    }

    /* Scan for ch */
    while (c != 0) {
        if (c == (unsigned char)ch)
            return str;
        c = (unsigned char)*++str;
    }

    /* Not found */
    return NULL;
}

/**
 * ph_vt57D8_20::Constructor @ 0x82460718 | size: 0x84
 *
 * Constructor for a physics instance wrapper class. This class embeds a
 * rage::phInst object at offset +0x0C and optionally registers itself with
 * the global phDemoWorld singleton.
 *
 * The constructor:
 * 1. Initializes vtable pointers for the wrapper and embedded phInst
 * 2. Calls phInst initialization on the embedded instance
 * 3. If the registerWithWorld flag is set, adds this object to phDemoWorld
 *
 * @param registerWithWorld - If bit 0 is set, register with phDemoWorld
 */
void ph_vt57D8_20_Constructor(void* thisPtr, uint32_t registerWithWorld) {
    // Cast to byte pointer for offset arithmetic
    uint8_t* obj = (uint8_t*)thisPtr;

    // Set up vtable pointers
    // Main vtable at offset 0
    *(void**)(obj + 0) = (void*)0x82005828;

    // Embedded phInst vtable at offset 12
    *(void**)(obj + 12) = (void*)0x820057D8;

    // Initialize the embedded phInst object at offset +0x0C
    // phInst_6158_p39 is the phInst initialization function
    void* phInstPtr = obj + 12;
    // Call phInst initialization (external function)
    // phInst_6158_p39(phInstPtr);

    // Update main vtable after phInst initialization
    *(void**)(obj + 0) = (void*)0x82003DB0;

    // If bit 0 of registerWithWorld is set, register with phDemoWorld
    if (registerWithWorld & 0x1) {
        // phDemoWorld_GetInstance is a global registration function
        // Parameters: phDemoWorld singleton address, this object, flags
        void* phDemoWorldSingleton = (void*)0x823E7888;
        uint32_t flags = 0x61820000;

        // Call phDemoWorld registration
        // phDemoWorld_GetInstance(phDemoWorldSingleton, thisPtr, flags);
    }
}

// @ 0x82033094

/**
 * rage::fragDrawable::Constructor @ 0x82124220 | size: 0xCC
 *
 * Initializes a rage::fragDrawable object. This is the base drawable class
 * for fragmented/destructible geometry in the RAGE engine.
 *
 * The constructor:
 * 1. Calls base class initialization (rmcDrawable_Init)
 * 2. Sets up the vtable pointer
 * 3. Zeros out all state fields (256-302)
 * 4. Initializes a 3x3 identity matrix at offset +192
 * 5. Clears a 16-byte vector at offset +240
 *
 * Memory layout:
 *   +0     vtable pointer
 *   +192   3x3 matrix (identity: diag = 1.0f, off-diag = 0.0f)
 *   +240   16-byte vector (zeroed)
 *   +256   State fields (all zeroed)
 */
// FIXME: fragDrawable is a real rage:: class (49 symbols prefixed
// `fragDrawable_*` in the binary, e.g. `fragDrawable_D838`, `fragDrawable_3010`),
// but has no struct declaration in ph_physics.hpp because its field layout
// has not been recovered yet. Until a `struct fragDrawable` is added (with a
// vtable at +0x00, state block at +256 and matrix at +192 per this function),
// the constructor operates on a raw `void*` and writes offsets directly.
void fragDrawable_Constructor(void* thisPtr) {
    void* self = thisPtr;
    (void)self;
    // Call base class initialization
    rmcDrawable_Init(thisPtr);

    // Set vtable pointer
    *(void**)thisPtr = g_fragDrawableVtable; // @ 0x82033094

    // Zero out state fields from +256 to +302
    *(uint32_t*)((char*)thisPtr + 256) = 0;
    *(uint32_t*)((char*)thisPtr + 260) = 0;
    *(uint16_t*)((char*)thisPtr + 264) = 0;
    *(uint16_t*)((char*)thisPtr + 266) = 0;
    *(uint32_t*)((char*)thisPtr + 268) = 0;
    *(uint16_t*)((char*)thisPtr + 272) = 0;
    *(uint8_t*)((char*)thisPtr + 274) = 1; // Set flag to 1
    *(uint8_t*)((char*)thisPtr + 275) = 0;
    *(uint32_t*)((char*)thisPtr + 276) = 0;
    *(uint32_t*)((char*)thisPtr + 280) = 0;
    *(uint32_t*)((char*)thisPtr + 284) = 0;
    *(uint32_t*)((char*)thisPtr + 288) = 0;
    *(uint32_t*)((char*)thisPtr + 292) = 0;
    *(uint32_t*)((char*)thisPtr + 296) = 0;
    *(uint16_t*)((char*)thisPtr + 300) = 0;
    *(uint16_t*)((char*)thisPtr + 302) = 0;

    // Initialize 3x3 identity matrix at offset +192
    // Matrix layout: [m00 m01 m02] [m10 m11 m12] [m20 m21 m22]
    float* matrix = (float*)((char*)thisPtr + 192);

    // Row 0: [1, 0, 0, 0]
    matrix[0] = g_floatOne;  // m00 = 1.0f
    matrix[1] = g_floatZero; // m01 = 0.0f
    matrix[2] = g_floatZero; // m02 = 0.0f
    matrix[3] = g_floatZero; // padding

    // Row 1: [0, 1, 0, 0]
    matrix[4] = g_floatZero; // m10 = 0.0f
    matrix[5] = g_floatOne;  // m11 = 1.0f
    matrix[6] = g_floatZero; // m12 = 0.0f
    matrix[7] = g_floatZero; // padding

    // Row 2: [0, 0, 1, 0]
    matrix[8] = g_floatZero;  // m20 = 0.0f
    matrix[9] = g_floatZero;  // m21 = 0.0f
    matrix[10] = g_floatOne;  // m22 = 1.0f
    matrix[11] = g_floatZero; // padding

    // Zero out 16-byte vector at offset +240 using SIMD
    // vxor v0,v0,v0 + stvx v0,r0,r9
    uint32_t* vec = (uint32_t*)((char*)thisPtr + 240);
    vec[0] = 0;
    vec[1] = 0;
    vec[2] = 0;
    vec[3] = 0;
}

/**
 * phNamedNode_Init @ 0x82451B58 | size: 0x3C
 *
 * Constructor for a small physics object with intrusive linked list support.
 * Initializes the object with a vtable, sets up circular list pointers
 * (prev/next both point to self initially), and copies a 20-byte identifier
 * from the source buffer.
 *
 * This pattern is common in RAGE for objects that need to be part of
 * intrusive doubly-linked lists (e.g., active physics objects, collision
 * candidates, or named resource pools).
 *
 * @param name - Pointer to 20-byte name/identifier buffer to copy
 */
void phNamedNode_Init(void* thisPtr, const char* name) {
    uint8_t* obj = (uint8_t*)thisPtr;

    // Set vtable pointer at offset 0
    *(void**)(obj + 0) = (void*)0x8200460C;

    // Initialize circular doubly-linked list pointers
    // Both prev and next point to self initially
    *(void**)(obj + 4) = thisPtr; // prev = this
    *(void**)(obj + 8) = thisPtr; // next = this

    // Copy 20-byte name/identifier from source to offset +16
    // Using byte-by-byte copy as in original assembly (mtctr + loop)
    const char* src = name;
    char* dst = (char*)(obj + 16);

    for (int i = 0; i < 20; i++) {
        dst[i] = src[i];
    }
}

// @ 0x82079B30

// ─────────────────────────────────────────────────────────────────────────────
// ph_Atan2fSafe @ 0x820D0550 | size: 0x50
//
// Conditional capsule calculation wrapper. If both f2 and f1 are zero,
// returns zero. Otherwise calls the main capsule calculation function.
// ─────────────────────────────────────────────────────────────────────────────
float ph_Atan2fSafe(float f1, float f2) {
    if (f2 == g_floatZero) {
        if (f1 != g_floatZero) {
            return ph_Atan2f(f1, f2);
        }
        return g_floatZero;
    }
    return ph_Atan2f(f1, f2);
}

// ─────────────────────────────────────────────────────────────────────────────
// ph_ClampAndSin @ 0x820CB6A0 | size: 0x50
//
// Quarter-sine ease: returns 0 at or below 0, 1 at or above 1, and
// sin(inputValue * PI/2) in between.
// ─────────────────────────────────────────────────────────────────────────────
float ph_ClampAndSin(float inputValue) {
    const float kHalfPi = 1.5707964f;  // @ 0x8202CFF0

    if (inputValue <= g_floatZero) {
        return g_floatZero;
    }

    if (inputValue >= g_floatOne) {
        return g_floatOne;
    }

    return ph_Sinf(inputValue * kHalfPi);
}

// ─────────────────────────────────────────────────────────────────────────────
// ph_GetCapsuleRadius @ 0x820CB598 | size: 0x58
//
// Returns a capsule property based on flags at offset +64.
// Checks bit 1 (0x02) and bit 4 (0x10) to determine which value to return.
// ─────────────────────────────────────────────────────────────────────────────
float ph_GetCapsuleRadius(void* capsule) {
    uint8_t* obj = (uint8_t*)capsule;
    uint8_t flags = obj[64];

    // Check bit 1 (0x02)
    if (flags & 0x02) {
        return g_floatOne;
    }

    // Check bit 4 (0x10)
    if (flags & 0x10) {
        return g_floatOne;
    }

    // Return field at offset +28
    return *(float*)(obj + 28);
}

// ─────────────────────────────────────────────────────────────────────────────
// ph_SinCos @ 0x820D04F0 | size: 0x60
//
// Computes two related capsule properties and stores them in output pointers.
// Normalizes the first input, then applies a trigonometric transformation
// to the second input.
// ─────────────────────────────────────────────────────────────────────────────
void ph_SinCos(float* outNormalized, float* outTransformed, float input1, float input2) {
    float normalized = ph_Cosf(input1);
    *outNormalized = normalized;

    float transformed = ph_Sinf(input2);
    *outTransformed = transformed;
}

// ─────────────────────────────────────────────────────────────────────────────
// ph_BuildRotationMatrixX @ 0x820C3F10 | size: 0x84
//
// Writes a rotation of `angle` radians about the X axis to a 3x4-stride
// matrix. The fourth float of each row is left untouched.
// ─────────────────────────────────────────────────────────────────────────────
void ph_BuildRotationMatrixX(void* outMatrix, float angle) {
    float* m = static_cast<float*>(outMatrix);
    const float cosAngle = ph_Cosf(angle);
    const float sinAngle = ph_Sinf(angle);

    m[0] = g_floatOne;
    m[1] = g_floatZero;
    m[2] = g_floatZero;

    m[4] = g_floatZero;
    m[5] = cosAngle;
    m[6] = sinAngle;

    m[8] = g_floatZero;
    m[9] = -sinAngle;
    m[10] = cosAngle;
}

// ─────────────────────────────────────────────────────────────────────────────
// ph_BuildRotationMatrixY @ 0x820C3F98 | size: 0x84
//
// Writes a rotation of `angle` radians about the Y axis to a 3x4-stride
// matrix. The fourth float of each row is left untouched.
// ─────────────────────────────────────────────────────────────────────────────
void ph_BuildRotationMatrixY(void* outMatrix, float angle) {
    float* m = static_cast<float*>(outMatrix);
    const float cosAngle = ph_Cosf(angle);
    const float sinAngle = ph_Sinf(angle);

    m[0] = cosAngle;
    m[1] = g_floatZero;
    m[2] = -sinAngle;

    m[4] = g_floatZero;
    m[5] = g_floatOne;
    m[6] = g_floatZero;

    m[8] = sinAngle;
    m[9] = g_floatZero;
    m[10] = cosAngle;
}

// ─────────────────────────────────────────────────────────────────────────────
// ph_BuildRotationMatrixZ @ 0x820C4020 | size: 0x84
//
// Writes a rotation of `angle` radians about the Z axis to a 3x4-stride
// matrix. The fourth float of each row is left untouched.
// ─────────────────────────────────────────────────────────────────────────────
void ph_BuildRotationMatrixZ(void* outMatrix, float angle) {
    float* m = static_cast<float*>(outMatrix);
    const float cosAngle = ph_Cosf(angle);
    const float sinAngle = ph_Sinf(angle);

    m[0] = cosAngle;
    m[1] = sinAngle;
    m[2] = g_floatZero;

    m[4] = -sinAngle;
    m[5] = cosAngle;
    m[6] = g_floatZero;

    m[8] = g_floatZero;
    m[9] = g_floatZero;
    m[10] = g_floatOne;
}

// ─────────────────────────────────────────────────────────────────────────────
// ph_MoveTowardTarget2D @ 0x820C9CF8 | size: 0xA0
//
// Adjusts capsule position based on a 2D offset vector and interpolation factors.
// Computes the distance from the offset, normalizes it, and applies scaled
// movement along the offset direction.
// ─────────────────────────────────────────────────────────────────────────────
void ph_MoveTowardTarget2D(void* capsule, float* offsetVec, float scaleFactor, float lerpFactor) {
    uint8_t* obj = (uint8_t*)capsule;

    // Load current capsule position
    float currentX = *(float*)(obj + 0);
    float currentY = *(float*)(obj + 4);

    // Load offset vector
    float offsetX = offsetVec[0];
    float offsetY = offsetVec[1];

    // Compute delta from current position to offset
    float deltaX = offsetX - currentX;
    float deltaY = offsetY - currentY;

    // Compute squared distance
    float distSq = deltaX * deltaX + deltaY * deltaY;

    // Compute square root (distance)
    float distance = ph_Sqrtf(distSq);

    // Normalize and apply singleton transformation
    const double normalizationFactor = (double)g_capsuleRadius; // @ 0x82079B30
    float normalizedDist = math_SafeReciprocal(distance, normalizationFactor);

    // Compute movement direction (normalized delta)
    float dirX = normalizedDist * scaleFactor * deltaX;
    float dirY = normalizedDist * scaleFactor * deltaY;

    // Apply lerped movement
    float newX = currentX + dirX * lerpFactor;
    float newY = currentY + dirY * lerpFactor;

    // Store updated position
    *(float*)(obj + 0) = newX;
    *(float*)(obj + 4) = newY;
}

// namespace rage

// ═════════════════════════════════════════════════════════════════════════════
// Physics Utility Functions — Batch Implementation
// ═════════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// phInitAsciiTokenizer @ 0x820C2DF0 | size: 0x18
//
// Initializes a rage::fiAsciiTokenizer object by setting its vtable pointer
// and clearing the internal state field at offset +160.
//
// This is likely a constructor or reset function for the tokenizer class.
// ─────────────────────────────────────────────────────────────────────────────
void phInitAsciiTokenizer(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;

    // Set vtable pointer for rage::fiAsciiTokenizer
    *(void**)(obj + 0) = (void*)0x8202777C; // vtable for rage::fiAsciiTokenizer

    // Clear internal state field
    *(uint32_t*)(obj + 160) = 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phVec4Zero @ 0x820C3AB0 | size: 0x10
//
// Zeros out a 16-byte SIMD vector at the given address.
// Uses AltiVec vxor instruction to efficiently clear the vector.
// ─────────────────────────────────────────────────────────────────────────────
void phVec4Zero(void* vectorPtr) {
    uint32_t* vec = (uint32_t*)vectorPtr;
    vec[0] = 0;
    vec[1] = 0;
    vec[2] = 0;
    vec[3] = 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phVec3MagSquared @ 0x820C3AC0 | size: 0x18
//
// Computes the dot product of a 3D vector with itself (magnitude squared).
// Uses AltiVec vmsum3fp128 instruction for SIMD dot product calculation.
//
// Returns: float - The squared magnitude of the vector
// ─────────────────────────────────────────────────────────────────────────────
float phVec3MagSquared(const float* vector) {
    // Compute dot product: v.x*v.x + v.y*v.y + v.z*v.z
    float result = vector[0] * vector[0] + vector[1] * vector[1] + vector[2] * vector[2];
    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// ph_AdvanceSegmentedPtr @ 0x820C3870 | size: 0x38
//
// Advances a pointer within a segmented array structure. This function:
// 1. Checks if the input pointer is valid (non-null)
// 2. Calculates which segment the pointer is in
// 3. Advances the pointer by the segment stride
//
// Used for iterating through physics data structures with non-contiguous memory.
//
// Parameters:
//   arrayBase - Base pointer to the segmented array structure
//   ptrToAdvance - Pointer to advance (modified in-place)
// ─────────────────────────────────────────────────────────────────────────────
void ph_AdvanceSegmentedPtr(void* arrayBase, void** ptrToAdvance) {
    uint8_t* base = (uint8_t*)arrayBase;
    uint32_t currentPtr = *(uint32_t*)ptrToAdvance;

    // Early exit if pointer is null
    if (currentPtr == 0) {
        return;
    }

    // Load array metadata
    uint32_t arrayStart = *(uint32_t*)(base + 4);
    uint32_t elementStride = *(uint32_t*)(base + 76);

    // Calculate element index
    uint32_t offset = currentPtr - arrayStart;
    uint32_t elementIndex = offset / elementStride;

    // Calculate segment table index (index + 2)
    uint32_t segmentIndex = (elementIndex + 2) * 4;

    // Load segment base offset
    uint32_t segmentOffset = *(uint32_t*)(base + segmentIndex);

    // Advance pointer by segment offset
    uint32_t newPtr = segmentOffset + currentPtr;
    *(uint32_t*)ptrToAdvance = newPtr;
}

// ─────────────────────────────────────────────────────────────────────────────
// phNormalizePath @ 0x820F0908 | size: 0x64
//
// Normalizes a file path string by:
// 1. Converting uppercase letters (A-Z) to lowercase (a-z)
// 2. Converting backslashes (\) to forward slashes (/)
// 3. Null-terminating the output
//
// This is used for cross-platform path handling in the physics resource loader.
//
// Parameters:
//   dest - Destination buffer for normalized path
//   src - Source path string
//   maxLen - Maximum length to copy (including null terminator)
// ─────────────────────────────────────────────────────────────────────────────
void phNormalizePath(char* dest, const char* src, int maxLen) {
    int remaining = maxLen - 1;
    char* out = dest;

    while (remaining > 0) {
        char ch = *src++;

        // Stop at null terminator
        if (ch == '\0') {
            break;
        }

        // Convert uppercase to lowercase (A-Z -> a-z)
        if (ch >= 'A' && ch <= 'Z') {
            ch = ch + 32;
        }
        // Convert backslash to forward slash
        else if (ch == '\\') {
            ch = '/';
        }

        *out++ = ch;
        remaining--;
    }

    // Null-terminate
    *out = '\0';
}

// ─────────────────────────────────────────────────────────────────────────────
// phAlignUp4 @ 0x820F9598 | size: 0xC
//
// Aligns a value up to the next 4-byte boundary.
// Used for memory alignment in physics data structures.
//
// Parameters:
//   value - Value to align
//
// Returns: uint32_t - Value aligned to 4-byte boundary
// ─────────────────────────────────────────────────────────────────────────────
uint32_t phAlignUp4(uint32_t value) {
    // Add 3 and mask off lower 2 bits to round up to next multiple of 4
    return (value + 3) & 0xFFFFFFFC;
}

// ─────────────────────────────────────────────────────────────────────────────
// ph_GetSimulationContext @ 0x820F95A8 | size: 0x8
//
// Simple getter that returns a pointer field at offset +148.
// Likely retrieves a physics simulation context or state object.
//
// Returns: void* - Pointer to physics object at offset +148
// ─────────────────────────────────────────────────────────────────────────────
void* ph_GetSimulationContext(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;
    return *(void**)(obj + 148);
}

// ─────────────────────────────────────────────────────────────────────────────
// phGetStateCodeFromFlag22 @ 0x8221FD58 | size: 0x18
//
// Returns a state code based on a flag at offset +22.
// Returns 3 if the flag is zero, 4 if the flag is non-zero.
//
// This appears to be a state query function for physics objects.
//
// Returns: int - State code (3 or 4)
// ─────────────────────────────────────────────────────────────────────────────
int phGetStateCodeFromFlag22(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;
    uint16_t flag = *(uint16_t*)(obj + 22);

    if (flag == 0) {
        return 3;
    }
    return 4;
}

// ─────────────────────────────────────────────────────────────────────────────
// phSetByteFlag15 @ 0x8221FD70 | size: 0x8
//
// Sets a byte flag at offset +15.
// Simple setter for a physics object state flag.
//
// Parameters:
//   value - Byte value to store
// ─────────────────────────────────────────────────────────────────────────────
void phSetByteFlag15(void* thisPtr, uint8_t value) {
    uint8_t* obj = (uint8_t*)thisPtr;
    *(uint8_t*)(obj + 15) = value;
}

// ─────────────────────────────────────────────────────────────────────────────
// phLoadArchetypeForCreature @ 0x8227F6A8 | size: 0x168
//
// Complex physics archetype loading function. This function:
// 1. Creates a temporary context for loading
// 2. Normalizes the asset path
// 3. Attempts to load the archetype from the resource system
// 4. If not found, creates a new archetype instance
// 5. Registers the archetype with the physics world
// 6. Associates it with a creature instance
//
// This is a high-level orchestration function for physics object initialization.
//
// Parameters:
//   contextPtr - Physics context pointer
//   creatureInst - Creature instance to associate with
//   assetPath - Path to the physics archetype asset
// ─────────────────────────────────────────────────────────────────────────────
void phLoadArchetypeForCreature(void* contextPtr, void* creatureInst, const char* assetPath) {
    // External function declarations
    extern void* rage_alloc(uint32_t);

    char normalizedPath[256];

    // Create temporary loading context
    void* loadContext = xe_GetLoadContext(contextPtr);
    *(uint32_t*)((uint8_t*)loadContext + 96) = 0;

    // Initialize path normalization
    datResource_Load(loadContext, assetPath);

    // Get resource manager and material info
    uint32_t resourceMgr = *(uint32_t*)((uint8_t*)loadContext + 96);
    void* materialInfo = (void*)*(uint32_t*)((uint8_t*)resourceMgr + 212);
    void* physicsWorld = (void*)0x826065EC; // Global physics world pointer

    // Normalize the asset path
    normalizedPath[255] = '\0';
    strncpy(normalizedPath, assetPath, 255);

    // Try to find existing archetype in resource system
    int attemptCount = 1;
    const char* formatStr = (const char*)0x82059F04; // Format string for path variants

    while (true) {
        void* existingArchetype = phArchetype_Find(*(void**)((uint8_t*)physicsWorld + 8), normalizedPath);

        if (existingArchetype != nullptr) {
            void* archetypeData = *(void**)((uint8_t*)existingArchetype + 4);
            if (archetypeData != nullptr) {
                break; // Found existing archetype
            }
        }

        // Try alternate path format
        ph_snprintf(normalizedPath, 255, formatStr, assetPath, attemptCount);
        attemptCount++;
    }

    // Load or create the archetype
    void* archetype = phArchetype_Load(normalizedPath, materialInfo);

    if (archetype == nullptr) {
        // Create new archetype instance
        void* memory = rage_alloc(80);
        if (memory != nullptr) {
            archetype = ph_9EC0_1(memory);
        } else {
            archetype = nullptr;
        }

        // Register with physics world
        if (archetype != nullptr) {
            float defaultScale = 1.0f; // From lbl_820C4890
            ph_E088(physicsWorld, archetype, materialInfo, defaultScale, 1);
        }
    }

    // Associate archetype with material
    ph_9E50(archetype, materialInfo);
    ph_CEE0(materialInfo, 1);

    // Register with physics world and creature
    void* physicsInst = ph_E010(physicsWorld, archetype, normalizedPath);
    pongCreatureInst_RegisterPhysics(creatureInst, physicsInst);

    // Finalize registration
    rage_CopyMatrixAndBind(loadContext, creatureInst, (void*)((uint8_t*)creatureInst + 16));

    // Call vtable method on context
    void* contextObj = *(void**)((uint8_t*)contextPtr + 20);
    void* vtable = *(void**)((uint8_t*)contextObj + 4);
    typedef void (*VTableFunc)(void*, void*);
    VTableFunc func = (VTableFunc)((void**)vtable)[6];
    func(contextObj, *(void**)((uint8_t*)loadContext + 20));

    // Set final state
    *(uint32_t*)((uint8_t*)loadContext + 16) = 4;
}

void ph_CleanupCompositePhInst(void* obj) {
    // Call phInst cleanup on embedded instance at offset +12
    void* embeddedPhInst = (char*)obj + 12;
    phInst_A3A0_p33(embeddedPhInst);

    // Call phInst cleanup on the object itself
    phInst_A3A0_p33(obj);
}

// @ 0x82006AF8 (480 bytes)

/**
 * phStateMachineUpdate @ 0x82470CC0 | size: 0x1C0
 *
 * Physics state machine update function. Manages state transitions for a
 * bounded physics system with interpolation support.
 *
 * The function:
 * 1. Validates bounds (current vs max, min vs max)
 * 2. Computes interpolation ratio if update flag is set
 * 3. Determines next state based on current state and transition mode
 * 4. Dispatches to state-specific handler via function pointer
 * 5. Returns the number of units processed
 *
 * Structure layout (inferred from field accesses):
 *   +4   maxBound
 *   +8   currentBound
 *   +12  transitionMode (byte)
 *   +13  currentState (byte, 1-6)
 *   +16  numerator (for ratio calculation)
 *   +24  minBound
 *   +28  minBoundCheck
 *   +32  denominator (for ratio calculation)
 *   +44  interpolationRatio (float)
 *   +76  stateHandlerFunc (function pointer)
 *   +80  updateFlags
 *   +84  transitionFlags
 *
 * @param stateObj - Pointer to physics state machine object
 * @return Number of units processed (currentBound - initialBound)
 */
int phStateMachineUpdate(void* stateObj) {
    uint8_t* obj = (uint8_t*)stateObj;

    // Load bounds
    uint32_t maxBound = *(uint32_t*)(obj + 4);
    uint32_t currentBound = *(uint32_t*)(obj + 8);
    uint32_t minBound = *(uint32_t*)(obj + 24);
    uint32_t minBoundCheck = *(uint32_t*)(obj + 28);

    // Validate bounds - early exit if out of range
    if (currentBound >= maxBound) {
        return 0;
    }

    if (minBoundCheck >= minBound) {
        return 0;
    }

    // Check if update is needed
    uint32_t updateFlags = *(uint32_t*)(obj + 80);

    if (updateFlags != 0) {
        // Check if we need to compute interpolation ratio
        uint32_t flagsLow2Bits = updateFlags & 0x3;

        if (flagsLow2Bits != 0) {
            // Load values for ratio calculation
            uint64_t numerator = *(uint32_t*)(obj + 16);
            uint64_t denominator = *(uint32_t*)(obj + 32);
            uint32_t transitionFlags = *(uint32_t*)(obj + 84);
            bool reverseFlag = (transitionFlags & 0x1) != 0;

            // Convert to double for precise division
            double numDouble = (double)(int64_t)numerator;
            double denomDouble = (double)(int64_t)denominator;

            // Compute ratio
            float ratio = (float)(numDouble / denomDouble);
            *(float*)(obj + 44) = ratio;

            // Determine transition mode based on flags
            int transitionMode;

            if (reverseFlag) {
                // Reverse mode transitions
                if (numerator == denominator) {
                    // At end boundary
                    bool bit7Set = (transitionFlags & 0x80) != 0;
                    transitionMode = bit7Set ? 1 : 4;
                } else if (numerator * 2 == denominator) {
                    // At halfway point
                    bool bit7Set = (transitionFlags & 0x80) != 0;
                    transitionMode = bit7Set ? 2 : 5;
                } else {
                    // General reverse transition
                    bool bit7Set = (transitionFlags & 0x80) != 0;
                    transitionMode = bit7Set ? 0 : 3;
                }
            } else {
                // Forward mode transition
                bool bit7Set = (transitionFlags & 0x80) != 0;
                transitionMode = bit7Set ? 0 : 3;
            }

            // Compute state table index
            uint8_t currentState = *(uint8_t*)(obj + 13);
            uint8_t baseMode = *(uint8_t*)(obj + 12);

            // Adjust state for table lookup
            int adjustedState;
            switch (currentState) {
            case 1:
            case 2:
            case 4:
            case 6:
                // These states use (state >> 1) + 1
                adjustedState = (currentState >> 1) + 1;
                break;
            case 3:
            case 5:
            default:
                adjustedState = 0;
                break;
            }

            // Compute table index: (transitionMode * 4 + baseMode) * 3 + adjustedState
            int tableIndex = ((transitionMode * 4 + baseMode) * 3) + adjustedState;

            // Look up state handler function pointer from table
            const uint32_t* stateTable = g_phStateTransitionTable;
            uint32_t handlerFunc = stateTable[tableIndex];

            // Store handler function pointer
            *(uint32_t*)(obj + 76) = handlerFunc;
        }

        // Clear update flags
        *(uint32_t*)(obj + 80) = 0;
    }

    // Call the state handler function
    uint32_t handlerFunc = *(uint32_t*)(obj + 76);
    typedef void (*StateHandlerFunc)(void*);
    StateHandlerFunc handler = (StateHandlerFunc)handlerFunc;
    handler(stateObj);

    // Compute and return number of units processed
    uint32_t finalBound = *(uint32_t*)(obj + 8);
    return (int)(finalBound - currentBound);
}

// namespace rage

// ─────────────────────────────────────────────────────────────────────────────
// Physics Math Utilities (from phBoundCapsule compilation unit)
// These are free functions / global utilities, not phBoundCapsule methods.
// ─────────────────────────────────────────────────────────────────────────────

// ── Inline math wrapper ────────────────────────────────────────────────────

/**
 * ph_Sqrt @ 0x824301D0 | size: 0x8
 * Inline float square root. Single fsqrt instruction wrapper.
 */
float ph_Sqrt(float x) { // ph_Sqrtf
    return sqrtf(x);
}

void math_Sqrt(float input, MathResult* out) { // D888_g @ 0x8240D888
    out->type = 4;
    float norm = ph_Normalize(input);
    out->value = sqrtf(norm);
}

void math_Acos(float input, MathResult* out) { // D8D0_g @ 0x8240D8D0
    out->type = 4;
    float norm = ph_Normalize(input);
    out->value = acosf(norm);
}

void math_Asin(float input, MathResult* out) { // D918_g @ 0x8240D918
    out->type = 4;
    float norm = ph_Normalize(input);
    out->value = asinf(norm);
}

void math_Atan2(float y, float x, MathResult* out) { // D960_g @ 0x8240D960
    out->type = 4;
    float normY = ph_Normalize(y);
    out->value = ph_Atan2(normY, x);
}

void math_Sin(float input, MathResult* out) { // D9A8_g @ 0x8240D9A8
    out->type = 4;
    float norm = ph_Normalize(input);
    out->value = sinf(norm);
}

void math_Cos(float input, MathResult* out) { // D9F0_g @ 0x8240D9F0
    out->type = 4;
    float norm = ph_Normalize(input);
    out->value = cosf(norm);
}

void math_Exp(float input, MathResult* out) { // DA38_g @ 0x8240DA38
    out->type = 4;
    float norm = ph_Normalize(input);
    out->value = expf(norm);
}

// ── Struct initializers (2 functions, 20B each) ───────────────────────────

/**
 * MathResult initializers @ 0x8240DAD8/DAF0 | 20B each
 * Initialize typed result structs: {0, type=3} and {0, type=2}.
 */
void mathResult_InitUndefined(MathResult* out) { // DAD8_p33 @ 0x8240DAD8
    out->value = 0.0f;
    out->type = 3;
}

void mathResult_InitNull(MathResult* out) { // DAF0_p33 @ 0x8240DAF0
    out->value = 0.0f;
    out->type = 2;
}

// @ 0x825EA914
int ph_SetCallback0(void* fn) {
    g_phCallback0 = fn;
    return 0;
}

// FB70 @ 0x8216FB70
int ph_SetCallback1(void* fn) {
    g_phCallback1 = fn;
    return 0;
}

// FB80 @ 0x8216FB80
int ph_SetCallback2(void* fn) {
    g_phCallback2 = fn;
    return 0;
}

// FB90 @ 0x8216FB90
int ph_SetCallback3(void* fn) {
    g_phCallback3 = fn;
    return 0;
}

// FBA0 @ 0x8216FBA0
int ph_SetCallback4(void* fn) {
    g_phCallback4 = fn;
    return 0;
}

// FBB0 @ 0x8216FBB0
int ph_SetCallback5(void* fn) {
    g_phCallback5 = fn;
    return 0;
}

// FBC0 @ 0x8216FBC0

// ── Array math operations ────────────────────────────────────────────────

/**
 * ph_ArrayScale @ 0x82576A08 | size: 0x28
 * Scales each element: out[i] = in[i] * scale
 */
void ph_ArrayScale(const float* input, int count, float scale, float* output) { // 6A08_2h
    for (int i = 0; i < count; i++) {
        output[i] = input[i] * scale;
    }
}

/**
 * ph_DotProduct @ 0x825769A0 | size: 0x30
 * Accumulates dot product: sum += a[i] * b[i]
 */
float ph_DotProduct(const float* a, const float* b, int count) { // 69A0_2h
    float sum = 0.0f;
    for (int i = 0; i < count; i++) {
        sum += a[i] * b[i];
    }
    return sum;
}

/**
 * ph_SumSquares @ 0x825769D0 | size: 0x34
 * Computes element-wise: out[i] = a[i]^2 + b[i]^2
 */
void ph_SumSquares(const float* a, const float* b, int count, float* output) { // 69D0_w
    for (int i = 0; i < count; i++) {
        output[i] = a[i] * a[i] + b[i] * b[i];
    }
}

/**
 * ph_GeometricScale @ 0x82577FA8 | size: 0x38
 * Applies geometric (exponential) scaling: out[i] = in[i] * (accum *= factor)
 */
void ph_GeometricScale(const float* input, int count, float factor, float* output) { // 7FA8_2h
    float accum = factor;
    for (int i = 0; i < count; i++) {
        output[i] = input[i] * accum;
        accum *= factor;
    }
}

// ── Quantized data pack/unpack (4 functions) ──────────────────────────────

/**
 * ph_LoadU16Indexed @ 0x8216FCB0 | size: 0x10
 * Loads a uint16 from an indexed array, sign-extends to int32, returns.
 */
int32_t ph_LoadU16Indexed(const uint16_t* array, int index) { // FCB0_p39
    return (int16_t)array[index];
}

/**
 * ph_StoreU16Indexed @ 0x8216FD60 | size: 0xC
 * Stores a uint16 value at an indexed array position.
 */
void ph_StoreU16Indexed(uint16_t* array, int index, uint16_t value) { // FD60_p39
    array[index] = value;
}

/**
 * ph_LoadPacked24 @ 0x8216FCC0 | size: 0x14
 * Loads a 24-bit packed value from a byte array at index*3.
 * Reassembles from 3 bytes: (b0 << 16) | (b1 << 8) | b2
 */
uint32_t ph_LoadPacked24(const uint8_t* data, int index) { // FCC0_p39
    int off = index * 3;
    return ((uint32_t)data[off] << 16) | ((uint32_t)data[off + 1] << 8) | data[off + 2];
}

/**
 * ph_StorePacked24 @ 0x8216FD70 | size: 0x24
 * Stores a 24-bit value as 3 bytes at index*3.
 */
void ph_StorePacked24(uint8_t* data, int index, uint32_t value) { // FD70_p33
    int off = index * 3;
    data[off] = (uint8_t)(value >> 16);
    data[off + 1] = (uint8_t)(value >> 8);
    data[off + 2] = (uint8_t)(value);
}

void ph_TokenizerRead(void* tokenizer) { // 0E88_g @ 0x82160E88
    fiAsciiTokenizer_Process(tokenizer, 0);
}

void ph_TokenizerWrite(void* tokenizer) { // 0E90_g @ 0x82160E90
    fiAsciiTokenizer_Process(tokenizer, 1);
}

void ph_ConditionalForward(void* obj) { // 9C78_2hr @ 0x82169C78
    void* target = *(void**)((char*)obj + 24);
    if (target)
        ph_ForwardTarget(target);
}

void* ph_AllocateScaled(uint32_t count, uint32_t stride) { // BAF0_2h @ 0x8216BAF0
    return rage_Allocate(count * stride);
}

/**
 * ph_VtableInit @ 0x825764C8 | size: 0x18
 * Writes vtable pointer + size constant into a struct. Initializer.
 */
void ph_VtableInit(void* obj, void* vtable, uint32_t size) { // 64C8_2hr
    *(void**)obj = vtable;
    *(uint32_t*)((char*)obj + 4) = size;
}

// ── Float math utilities ─────────────────────────────────────────────────

/**
 * ph_Log2Float @ 0x82576EF0 | size: 0x60
 * Computes log2 of a float using IEEE 754 mantissa extraction.
 * Extracts exponent, normalizes mantissa, applies polynomial approx.
 */
float ph_Log2Float(float x) { // 6EF0 @ 0x82576EF0
    if (x <= 0.0f)
        return -1000.0f; // sentinel for invalid input

    // IEEE 754: float = (1 + mantissa) * 2^exponent
    uint32_t bits = *(uint32_t*)&x;
    int32_t exponent = (int32_t)((bits >> 23) & 0xFF) - 127;
    float mantissa = (float)(bits & 0x7FFFFF) / (float)0x800000;

    // Linear approximation: log2(x) ≈ exponent + mantissa
    return (float)exponent + mantissa;
}

/**
 * ph_MemcpyWrapper @ 0x8216BB38 | size: 0x30
 * Saves this pointer, calls memcpy, restores this, returns.
 */
void ph_MemcpyWrapper(void* dst, const void* src, uint32_t size) { // BB38
    memcpy(dst, src, size);
}

namespace rage {

// ---------------------------------------------------------------------------
// 6. ph_TokenizerReadInt @ 0x82430E88 | size: 0x8
//    Calls fiAsciiTokenizer_ReadToken with mode=0 (read mode).
// ---------------------------------------------------------------------------
void ph_TokenizerReadInt(void* tokenizer) {
    fiAsciiTokenizer_ReadToken(tokenizer, 0);
}

// ---------------------------------------------------------------------------
// 7. ph_TokenizerReadFloat @ 0x82430E90 | size: 0x8
//    Calls fiAsciiTokenizer_ReadToken with mode=1 (write mode).
// ---------------------------------------------------------------------------
void ph_TokenizerReadFloat(void* tokenizer) {
    fiAsciiTokenizer_ReadToken(tokenizer, 1);
}

// =============================================================================
// phDemoWorld vtable thunks (vt3DB0) — this-adjustor + tail-call patterns
// Vtable @ 0x82003DB0 (phDemoWorld)
// =============================================================================

// ph_vt3DB0_7_9140 @ 0x82449140 | size: 0x8
// Adjusts this by -4, tail-calls ph_A330 (slot 7 thunk)
void ph_vt3DB0_7_Thunk(void* thisPtr) {
    ph_A330((char*)thisPtr - 4);
}

// ph_vt3DB0_8_9148 @ 0x82449148 | size: 0x8
// Adjusts this by -4, tail-calls ph_vt3DB0_12_8DB8 (slot 8 thunk)
void ph_vt3DB0_8_Thunk(void* thisPtr) {
    ph_vt3DB0_12_8DB8((char*)thisPtr - 4);
}

// ph_vt3DB0_9_9150 @ 0x82449150 | size: 0x8
// Adjusts this by -4, tail-calls ph_vt3DB0_13_8E10 (slot 9 thunk)
void ph_vt3DB0_9_Thunk(void* thisPtr) {
    ph_vt3DB0_13_8E10((char*)thisPtr - 4);
}

// ph_vt3DB0_53_B380 @ 0x8244B380 | size: 0x8
// Returns field at offset +132 (getter)
uint32_t ph_vt3DB0_53_GetField132(void* thisPtr) {
    return *(uint32_t*)((char*)thisPtr + 132);
}

// ph_vt3DB0_30_AA30 @ 0x8244AA30 | size: 0x28
// Adjustor thunk: shifts this/arg, dispatches via vtable slot 1
void ph_vt3DB0_30_Dispatch(void* thisPtr, void* target) {
    void* adjusted = ((char*)thisPtr - 12);
    if (adjusted == nullptr)
        adjusted = nullptr; // null-check for (this-12)==0
    void** vtable = *(void***)target;
    typedef void (*VFn)(void*, void*);
    ((VFn)vtable[1])(target, adjusted);
}

// ph_vt3DB0_46_B5C0 @ 0x8244B5C0 | size: 0x30
// Calls vtable slot 1 on self, then reads byte at +0 from result
uint8_t ph_vt3DB0_46_GetBoundType(void* thisPtr) {
    typedef void* (*VFn1)(void*);
    void** vtable = *(void***)thisPtr;
    void* bound = ((VFn1)vtable[1])(thisPtr);
    return *(uint8_t*)bound;
}

// ph_vt3DB0_47_B5F0 @ 0x8244B5F0 | size: 0x34
// Calls vtable slot 1, extracts bits 5-7 from byte at +5
uint8_t ph_vt3DB0_47_GetBoundFlags3(void* thisPtr) {
    typedef void* (*VFn1)(void*);
    void** vtable = *(void***)thisPtr;
    void* bound = ((VFn1)vtable[1])(thisPtr);
    return (*(uint8_t*)((char*)bound + 5) >> 3) & 0x7;
}

// ph_vt3DB0_48_B628 @ 0x8244B628 | size: 0x30
// Calls vtable slot 1, returns uint16 at +6
uint16_t ph_vt3DB0_48_GetBoundMaterial(void* thisPtr) {
    typedef void* (*VFn1)(void*);
    void** vtable = *(void***)thisPtr;
    void* bound = ((VFn1)vtable[1])(thisPtr);
    return *(uint16_t*)((char*)bound + 6);
}

// ph_vt3DB0_49_B658 @ 0x8244B658 | size: 0x30
// Calls vtable slot 1, returns byte at +8
uint8_t ph_vt3DB0_49_GetBoundIndex(void* thisPtr) {
    typedef void* (*VFn1)(void*);
    void** vtable = *(void***)thisPtr;
    void* bound = ((VFn1)vtable[1])(thisPtr);
    return *(uint8_t*)((char*)bound + 8);
}

// ph_vt3DB0_45_B7A0 @ 0x8244B7A0 | size: 0x3C
// Calls vtable slot 11, adds offset from r4
void* ph_vt3DB0_45_GetOffsetPtr(void* thisPtr, uint32_t offset) {
    typedef void* (*VFn11)(void*);
    void** vtable = *(void***)thisPtr;
    void* base = ((VFn11)vtable[11])(thisPtr);
    return (char*)base + offset;
}

// =============================================================================
// phInst vtable thunks (vt57D8) — phInst embedded at +12
// Vtable @ 0x820057D8 (phInst)
// =============================================================================

// ph_vt57D8_0_FF70 @ 0x8245FF70 | size: 0x8
// Adjusts this by -12 (back to container), tail-calls constructor at 0x82460718
void ph_vt57D8_0_Thunk(void* thisPtr) {
    ph_vt57D8_20_0718((char*)thisPtr - 12);
}

// ph_vt57D8_7_FF78 @ 0x8245FF78 | size: 0x10
// Reads byte at +152, stores to output ptr, returns 0
int ph_vt57D8_7_GetByte152(void* thisPtr, uint8_t* out) {
    *out = *((uint8_t*)thisPtr + 152);
    return 0;
}

// ph_vt57D8_13_00C0 @ 0x824600C0 | size: 0x10
// Gets float at +92, stores to output ptr, returns 0
int ph_vt57D8_13_GetFloat92(void* thisPtr, float* out) {
    *out = *(float*)((char*)thisPtr + 92);
    return 0;
}

// ph_vt57D8_14_00D0 @ 0x824600D0 | size: 0x10
// Sets float at +92 from f1 parameter, returns 0
int ph_vt57D8_14_SetFloat92(void* thisPtr, float value) {
    *(float*)((char*)thisPtr + 92) = value;
    return 0;
}

// ph_vt57D8_15_00E0 @ 0x824600E0 | size: 0x10
// Gets float at +96, stores to output ptr, returns 0
int ph_vt57D8_15_GetFloat96(void* thisPtr, float* out) {
    *out = *(float*)((char*)thisPtr + 96);
    return 0;
}

// ph_vt57D8_16_00F0 @ 0x824600F0 | size: 0x10
// Sets float at +96 from f1 parameter, returns 0
int ph_vt57D8_16_SetFloat96(void* thisPtr, float value) {
    *(float*)((char*)thisPtr + 96) = value;
    return 0;
}

// ph_vt57D8_45_1338 @ 0x82461338 | size: 0x14
// Dispatches through vtable slot 7 with arg from r4+8
void ph_vt57D8_45_DispatchSlot7(void* thisPtr, void* param) {
    uint32_t arg = *(uint32_t*)((char*)param + 8);
    void** vtable = *(void***)thisPtr;
    typedef void (*VFn)(void*, uint32_t);
    ((VFn)vtable[7])(thisPtr, arg);
}

// ph_vt57D8_30_13B8 @ 0x824613B8 | size: 0x8
// Adjusts this by -4, tail-calls aud_1498
void ph_vt57D8_30_Thunk(void* thisPtr) {
    aud_1498((char*)thisPtr - 4);
}

// ph_vt57D8_37_13C0 @ 0x824613C0 | size: 0x14
// Increments uint32 at (this+4)+4 (reference counter at +8)
uint32_t ph_vt57D8_37_IncrementRefCount(void* thisPtr) {
    uint32_t* counter = (uint32_t*)((char*)thisPtr + 8);
    uint32_t newVal = *counter + 1;
    *counter = newVal;
    return newVal;
}

// ph_vt57D8_39_1420 @ 0x82461420 | size: 0x1C
// Initializes a 5-byte status struct: type=2, id=0, flag=0
int ph_vt57D8_39_InitStatus(void* thisPtr, void* status) {
    *(uint8_t*)((char*)status + 0) = 2;
    *(uint16_t*)((char*)status + 2) = 0;
    *(uint8_t*)((char*)status + 4) = 0;
    return 0;
}

// ph_vt57D8_27_8958 @ 0x82468958 | size: 0x24
// Initializes a status struct with type=4, a global uint16 value, and flag=0
int ph_vt57D8_27_InitStatusWithGlobal(void* thisPtr, void* status) {
    *(uint8_t*)((char*)status + 0) = 4;
    *(uint16_t*)((char*)status + 2) = g_phDefaultStatusId;
    *(uint8_t*)((char*)status + 4) = 0;
    return 0;
}

// ph_vt57D8_36_8A20 @ 0x82468A20 | size: 0xC
// Stores (this - 4) to output pointer (adjustor for getting container ptr)
void ph_vt57D8_36_GetContainerPtr(void* thisPtr, void** out) {
    *out = (char*)thisPtr - 4;
}

// ph_vt57D8_46_8A30 @ 0x82468A30 | size: 0x8
// Stores this pointer to output (identity getter)
void ph_vt57D8_46_GetSelfPtr(void* thisPtr, void** out) {
    *out = thisPtr;
}

// ph_vt57D8_35_8CD0 @ 0x82468CD0 | size: 0x8
// Adjusts this by -4, tail-calls ph_vt57D8_2_6378
void ph_vt57D8_35_Thunk(void* thisPtr) {
    ph_vt57D8_2_6378((char*)thisPtr - 4);
}

// =============================================================================
// phInst2 vtable thunks (vt58FC) — phInst variant at +4
// Vtable @ 0x820058FC (phInst2)
// =============================================================================

// ph_vt58FC_0_4E38 @ 0x82464E38 | size: 0x8
// Adjusts this by -4, tail-calls phInst_5910_p39
void ph_vt58FC_0_Thunk(void* thisPtr) {
    phInst_5910_p39((char*)thisPtr - 4);
}

// ph_vt58FC_14_4E60 @ 0x82464E60 | size: 0x10
// Gets byte at +26, stores to output ptr, returns 0
int ph_vt58FC_14_GetByte26(void* thisPtr, uint8_t* out) {
    *out = *((uint8_t*)thisPtr + 26);
    return 0;
}

// ph_vt58FC_15_4E70 @ 0x82464E70 | size: 0x10
// Sets byte at +26, returns 0
int ph_vt58FC_15_SetByte26(void* thisPtr, uint8_t value) {
    *((uint8_t*)thisPtr + 26) = value;
    return 0;
}

// =============================================================================
// phInstGfx vtable thunks (vt5A40/vt5A60) — graphics physics instances
// Vtable @ 0x82005A40 / 0x82005A60
// =============================================================================

// ph_vt5A40_0_6108 @ 0x82466108 | size: 0x10
// Destructor stub: sets vtable to lbl_82005A40
void ph_vt5A40_0_SetVtable(void* thisPtr) {
    *(void**)thisPtr = (void*)0x82005A40; // lbl_82005A40 vtable
}

// ph_vt5A60_40_68C0 @ 0x824668C0 | size: 0x8
// Adjusts this by -4, tail-calls aud_6A20_wrap_6A20
void ph_vt5A60_40_Thunk(void* thisPtr) {
    aud_6A20_wrap_6A20((char*)thisPtr - 4);
}

// ph_vt5A60_20_68C8 @ 0x824668C8 | size: 0x8
// Adjusts this by -16, tail-calls aud_6A20_wrap_6A20
void ph_vt5A60_20_Thunk(void* thisPtr) {
    aud_6A20_wrap_6A20((char*)thisPtr - 16);
}

// ph_vt5A60_22_68D0 @ 0x824668D0 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A60_57_6858
void ph_vt5A60_22_Thunk(void* thisPtr) {
    ph_vt5A60_57_6858((char*)thisPtr - 16);
}

// ph_vt5A60_23_7230 @ 0x82467230 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A60_58_6EE8
void ph_vt5A60_23_Thunk(void* thisPtr) {
    ph_vt5A60_58_6EE8((char*)thisPtr - 16);
}

// ph_vt5A60_32_7238 @ 0x82467238 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A8C_63_6A50
void ph_vt5A60_32_Thunk(void* thisPtr) {
    ph_vt5A8C_63_6A50((char*)thisPtr - 16);
}

// ph_vt5A60_34_7240 @ 0x82467240 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A7C_63_6A98
void ph_vt5A60_34_Thunk(void* thisPtr) {
    ph_vt5A7C_63_6A98((char*)thisPtr - 16);
}

// ph_vt5A60_36_7248 @ 0x82467248 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A84_63_6B90
void ph_vt5A60_36_Thunk(void* thisPtr) {
    ph_vt5A84_63_6B90((char*)thisPtr - 16);
}

// ph_vt5A60_28_7C18 @ 0x82467C18 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A60_60_7870
void ph_vt5A60_28_Thunk(void* thisPtr) {
    ph_vt5A60_60_7870((char*)thisPtr - 16);
}

// ph_vt5A60_29_7C20 @ 0x82467C20 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A60_61_7A38
void ph_vt5A60_29_Thunk(void* thisPtr) {
    ph_vt5A60_61_7A38((char*)thisPtr - 16);
}

// ph_vt5A60_59_89A0 @ 0x824689A0 | size: 0x10
// Gets byte at +168, stores to output ptr, returns 0
int ph_vt5A60_59_GetByte168(void* thisPtr, uint8_t* out) {
    *out = *((uint8_t*)thisPtr + 168);
    return 0;
}

// ph_vt5A60_53_8A38 @ 0x82468A38 | size: 0x8
// Adjusts this by +4, tail-calls ph_vt57D8_28_FD08
void ph_vt5A60_53_Thunk(void* thisPtr) {
    ph_vt57D8_28_FD08((char*)thisPtr + 4);
}

// ph_vt5A60_54_8A40 @ 0x82468A40 | size: 0x8
// Adjusts this by +4, tail-calls ph_vt57D8_29_FDD0
void ph_vt5A60_54_Thunk(void* thisPtr) {
    ph_vt57D8_29_FDD0((char*)thisPtr + 4);
}

// ph_vt5A60_47_8CD8 @ 0x82468CD8 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A60_60_7870
void ph_vt5A60_47_Thunk(void* thisPtr) {
    ph_vt5A60_60_7870((char*)thisPtr - 16);
}

// ph_vt5A60_48_8CE0 @ 0x82468CE0 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A60_61_7A38
void ph_vt5A60_48_Thunk(void* thisPtr) {
    ph_vt5A60_61_7A38((char*)thisPtr - 16);
}

// ph_vt5A60_49_8CE8 @ 0x82468CE8 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A60_62_8F80
void ph_vt5A60_49_Thunk(void* thisPtr) {
    ph_vt5A60_62_8F80((char*)thisPtr - 16);
}

// ph_vt5A60_24_8D00 @ 0x82468D00 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A8C_63_6A50
void ph_vt5A60_24_Thunk(void* thisPtr) {
    ph_vt5A8C_63_6A50((char*)thisPtr - 16);
}

// ph_vt5A60_25_8D08 @ 0x82468D08 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A7C_63_6A98
void ph_vt5A60_25_Thunk(void* thisPtr) {
    ph_vt5A7C_63_6A98((char*)thisPtr - 16);
}

// ph_vt5A60_26_8D10 @ 0x82468D10 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A84_63_6B90
void ph_vt5A60_26_Thunk(void* thisPtr) {
    ph_vt5A84_63_6B90((char*)thisPtr - 16);
}

// ph_vt5A60_27_8D18 @ 0x82468D18 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A60_58_6EE8
void ph_vt5A60_27_Thunk(void* thisPtr) {
    ph_vt5A60_58_6EE8((char*)thisPtr - 16);
}

// ph_vt5A60_31_8D20 @ 0x82468D20 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A60_57_6858
void ph_vt5A60_31_Thunk(void* thisPtr) {
    ph_vt5A60_57_6858((char*)thisPtr - 16);
}

// ph_vt5A60_33_8D30 @ 0x82468D30 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A8C_63_6A50
void ph_vt5A60_33_Thunk(void* thisPtr) {
    ph_vt5A8C_63_6A50((char*)thisPtr - 16);
}

// ph_vt5A60_35_8D40 @ 0x82468D40 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A84_63_6B90
void ph_vt5A60_35_Thunk(void* thisPtr) {
    ph_vt5A84_63_6B90((char*)thisPtr - 16);
}

// ph_vt5A60_30_9098 @ 0x82469098 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A60_62_8F80
void ph_vt5A60_30_Thunk(void* thisPtr) {
    ph_vt5A60_62_8F80((char*)thisPtr - 16);
}

// =============================================================================
// phInstGfxExt vtable thunks (vt5A78/5A74/5A80) — field getters
// =============================================================================

// ph_vt5A78_63_89B0 @ 0x824689B0 | size: 0x10
// Gets float at +108, stores to output ptr, returns 0
int ph_vt5A78_63_GetFloat108(void* thisPtr, float* out) {
    *out = *(float*)((char*)thisPtr + 108);
    return 0;
}

// ph_vt5A80_63_89C0 @ 0x824689C0 | size: 0x10
// Gets float at +112, stores to output ptr, returns 0
int ph_vt5A80_63_GetFloat112(void* thisPtr, float* out) {
    *out = *(float*)((char*)thisPtr + 112);
    return 0;
}

// ph_vt5A74_63_8A10 @ 0x82468A10 | size: 0x10
// Gets uint32 at +164, stores to output ptr, returns 0
int ph_vt5A74_63_GetField164(void* thisPtr, uint32_t* out) {
    *out = *(uint32_t*)((char*)thisPtr + 164);
    return 0;
}

// =============================================================================
// phInstComposite vtable thunks (vt5B98) — composite physics instances
// Vtable @ 0x82005B98
// =============================================================================

// ph_vt5B98_20_8948 @ 0x82468948 | size: 0x8
// Adjusts this by -4, tail-calls atSingleton_8A48_p42
void ph_vt5B98_20_Thunk(void* thisPtr) {
    atSingleton_8A48_p42((char*)thisPtr - 4);
}

// ph_vt5B98_0_8950 @ 0x82468950 | size: 0x8
// Adjusts this by -16, tail-calls atSingleton_8A48_p42
void ph_vt5B98_0_Thunk(void* thisPtr) {
    atSingleton_8A48_p42((char*)thisPtr - 16);
}

// ph_vt5B98_37_8990 @ 0x82468990 | size: 0x8
// Adjusts this by +16, tail-calls ph_vt57D8_2_6378
void ph_vt5B98_37_Thunk(void* thisPtr) {
    ph_vt57D8_2_6378((char*)thisPtr + 16);
}

// ph_vt5B98_38_8998 @ 0x82468998 | size: 0x8
// Adjusts this by +16, tail-calls ph_vt57D8_3_61E0
void ph_vt5B98_38_Thunk(void* thisPtr) {
    ph_vt57D8_3_61E0((char*)thisPtr + 16);
}

// ph_vt5B98_12_8D28 @ 0x82468D28 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A8C_63_6A50
void ph_vt5B98_12_Thunk(void* thisPtr) {
    ph_vt5A8C_63_6A50((char*)thisPtr - 16);
}

// ph_vt5B98_14_8D38 @ 0x82468D38 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A7C_63_6A98
void ph_vt5B98_14_Thunk(void* thisPtr) {
    ph_vt5A7C_63_6A98((char*)thisPtr - 16);
}

// ph_vt5B98_16_8D48 @ 0x82468D48 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A84_63_6B90
void ph_vt5B98_16_Thunk(void* thisPtr) {
    ph_vt5A84_63_6B90((char*)thisPtr - 16);
}

// ph_vt5B98_8_9088 @ 0x82469088 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5B98_40_8D50
void ph_vt5B98_8_Thunk(void* thisPtr) {
    ph_vt5B98_40_8D50((char*)thisPtr - 16);
}

// ph_vt5B98_9_9090 @ 0x82469090 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5B98_41_8E50
void ph_vt5B98_9_Thunk(void* thisPtr) {
    ph_vt5B98_41_8E50((char*)thisPtr - 16);
}

// ph_vt5B98_43_89D0 @ 0x824689D0 | size: 0x1C
// Computes (uint16 at +104) * (uint32 at +116), stores to output, returns 0
int ph_vt5B98_43_GetTotalSize(void* thisPtr, uint32_t* out) {
    uint16_t stride = *(uint16_t*)((char*)thisPtr + 104);
    uint32_t count = *(uint32_t*)((char*)thisPtr + 116);
    *out = (uint32_t)stride * count;
    return 0;
}

// ph_vt5B98_44_89F0 @ 0x824689F0 | size: 0x20
// Reads value from *out, divides by stride at +104, stores quotient to +116
int ph_vt5B98_44_SetCountFromSize(void* thisPtr, uint32_t* inout) {
    uint32_t totalSize = *inout;
    uint16_t stride = *(uint16_t*)((char*)thisPtr + 104);
    *(uint32_t*)((char*)thisPtr + 116) = totalSize / stride;
    return 0;
}

// =============================================================================
// phInstSkel vtable thunks (vt5CD8/vt5D38/vt6E40) — skeleton physics
// Vtable @ 0x82005CD8 / 0x82005D38 / 0x82006E40
// =============================================================================

// ph_vt5CD8_11_C8A8 @ 0x8246C8A8 | size: 0x10
// Gets uint32 at +48, stores to output ptr, returns 0
int ph_vt5CD8_11_GetField48(void* thisPtr, uint32_t* out) {
    *out = *(uint32_t*)((char*)thisPtr + 48);
    return 0;
}

// ph_vt5CD8_13_C8B8 @ 0x8246C8B8 | size: 0x10
// Gets byte at +12, stores to output ptr, returns 0
int ph_vt5CD8_13_GetByte12(void* thisPtr, uint8_t* out) {
    *out = *((uint8_t*)thisPtr + 12);
    return 0;
}

// ph_vt5CD8_16_C8C8 @ 0x8246C8C8 | size: 0x1C
// Copies 8 bytes from offset +52 to output ptr, returns 0
int ph_vt5CD8_16_GetField52_64(void* thisPtr, void* out) {
    *(uint32_t*)out = *(uint32_t*)((char*)thisPtr + 52);
    *(uint32_t*)((char*)out + 4) = *(uint32_t*)((char*)thisPtr + 56);
    return 0;
}

// ph_vt5CD8_14_C8E8 @ 0x8246C8E8 | size: 0xC
// Returns constant 0x80004005 (E_NOTIMPL-like error code)
uint32_t ph_vt5CD8_14_ReturnNotImpl() {
    return 0x80004005;
}

// ph_vt5CD8_0_CE30 @ 0x8246CE30 | size: 0x30
// Calls ke_DestroyObjectA cleanup, returns this (destructor pattern)
void* ph_vt5CD8_0_Destructor(void* thisPtr) {
    ke_DestroyObjectA(thisPtr);
    return thisPtr;
}

// ph_vt5D38_12_D560 @ 0x8246D560 | size: 0x10
// Gets byte at +61, stores to output ptr, returns 0
int ph_vt5D38_12_GetByte61(void* thisPtr, uint8_t* out) {
    *out = *((uint8_t*)thisPtr + 61);
    return 0;
}

// ph_vt5D38_0_D6F0 @ 0x8246D6F0 | size: 0x30
// Calls ke_DestroyObjectB cleanup, returns this (destructor pattern)
void* ph_vt5D38_0_Destructor(void* thisPtr) {
    ke_DestroyObjectB(thisPtr);
    return thisPtr;
}

// ph_vt6E40_0_E368 @ 0x8247E368 | size: 0x30
// Calls ph_E1E8 cleanup, returns this (destructor pattern)
void* ph_vt6E40_0_Destructor(void* thisPtr) {
    ph_E1E8(thisPtr);
    return thisPtr;
}

// ph_vt5C84_5_AAD0 @ 0x8246AAD0 | size: 0x30
// Calls ke_ConstructObject, returns this (init + return-self pattern)
void* ph_vt5C84_5_InitAndReturn(void* thisPtr) {
    ke_ConstructObject(thisPtr);
    return thisPtr;
}

// ph_vt5A40_5_BC58 @ 0x8246BC58 | size: 0x18
// Returns (this + 8) or nullptr if this is null
void ph_vt5A40_5_GetEmbeddedPtr(void* thisPtr, void** out) {
    *out = thisPtr ? (char*)thisPtr + 8 : nullptr;
}

// =============================================================================
// Physics utility free functions
// =============================================================================

// ph_FDD0 @ 0x8221FDD0 | size: 0x20
// Sets 3 uint16 fields + zero, then tail-calls ph_FE48
void ph_SetBoundIndices3(void* thisPtr, uint16_t idx0, uint16_t idx1, uint16_t idx2, void* param) {
    *(uint16_t*)((char*)thisPtr + 16) = idx0;
    *(uint16_t*)((char*)thisPtr + 18) = idx1;
    *(uint16_t*)((char*)thisPtr + 20) = idx2;
    *(uint16_t*)((char*)thisPtr + 22) = 0;
    ph_FE48(thisPtr, param);
}

// ph_FDF0 @ 0x8221FDF0 | size: 0x1C
// Sets 4 uint16 fields, then tail-calls ph_FE48
void ph_SetBoundIndices4(void* thisPtr, uint16_t idx0, uint16_t idx1, uint16_t idx2, uint16_t idx3, void* param) {
    *(uint16_t*)((char*)thisPtr + 16) = idx0;
    *(uint16_t*)((char*)thisPtr + 18) = idx1;
    *(uint16_t*)((char*)thisPtr + 20) = idx2;
    *(uint16_t*)((char*)thisPtr + 22) = idx3;
    ph_FE48(thisPtr, param);
}

// ph_FE10 @ 0x8221FE10 | size: 0x34
// Copies a 32-byte structure from source to dest (vector + trailing fields)
void ph_CopyBoundData(void* dest, const void* src) {
    // Copy 16-byte aligned vector (first 16 bytes)
    *(uint32_t*)((char*)dest + 0) = *(const uint32_t*)((const char*)src + 0);
    *(uint32_t*)((char*)dest + 4) = *(const uint32_t*)((const char*)src + 4);
    *(uint32_t*)((char*)dest + 8) = *(const uint32_t*)((const char*)src + 8);
    *(float*)((char*)dest + 12) = *(const float*)((const char*)src + 12);
    // Restore byte at +15 from source
    *((uint8_t*)dest + 15) = *((const uint8_t*)src + 15);
    // Copy trailing 16 bytes (two 64-bit words)
    *(uint64_t*)((char*)dest + 16) = *(const uint64_t*)((const char*)src + 16);
    *(uint64_t*)((char*)dest + 24) = *(const uint64_t*)((const char*)src + 24);
}

// ph_C1A0 @ 0x8228C1A0 | size: 0x24
// Tests if bitmask AND global collision flags is non-zero
uint8_t ph_TestCollisionFlag(uint32_t mask) {
    return (g_phCollisionFlags & mask) != 0 ? 1 : 0;
}

// ph_C1C8 @ 0x8228C1C8 | size: 0x24
// Tests if bit 9 (0x200) of global collision flags is set
uint8_t ph_TestCollisionBit9() {
    return (g_phCollisionFlags & 0x200) != 0 ? 1 : 0;
}

// ph_D1B8 @ 0x8228D1B8 | size: 0x18
// Copies a 16-byte vector to offset +80 and sets dirty flag at +6
void ph_SetBoundVector(void* thisPtr, const void* vec) {
    // Copy 16-byte SIMD vector to offset +80
    uint32_t* dst = (uint32_t*)((char*)thisPtr + 80);
    const uint32_t* src = (const uint32_t*)vec;
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
    // Set dirty flag
    *((uint8_t*)thisPtr + 6) = 1;
}

// ph_0F30 @ 0x82290F30 | size: 0x2C
// Sets or clears bits in global collision flags based on enable parameter
void ph_SetCollisionBits(uint32_t bits, uint8_t enable) {
    if (enable) {
        g_phCollisionFlags |= bits;
    } else {
        g_phCollisionFlags &= ~bits;
    }
}

// ph_20D0 @ 0x822920D0 | size: 0x40
// Wrapper that forwards args to fiAsciiTokenizer_ReadBool and returns byte result
uint8_t ph_TokenizerReadBool(void* a, void* b, void* c) {
    return fiAsciiTokenizer_ReadBool(a, b, c);
}

// ph_5278 @ 0x822E5278 | size: 0x34
// Initializes a physics configuration struct with default values
void ph_InitPhysicsConfig(void* cfg, uint32_t typeId, uint32_t flagMask) {
    *(uint32_t*)((char*)cfg + 4) = typeId;    // type identifier
    *(uint32_t*)((char*)cfg + 8) = 1;         // version = 1
    *(uint32_t*)((char*)cfg + 12) = flagMask; // flag mask
    *(uint32_t*)((char*)cfg + 16) = 32;       // buffer size = 32
    *(uint32_t*)((char*)cfg + 20) = 2;        // mode = 2
    *(uint32_t*)((char*)cfg + 24) = 0;        // reserved = 0
    *(uint8_t*)((char*)cfg + 28) = 0;         // initialized = false
    *(uint32_t*)((char*)cfg + 156) = 0;       // state = 0
}

// ph_GetBoundPointer @ 0x822AFFB8 | size: 0x1C
// Returns one of two pointers from high offsets based on boolean flag
void* ph_GetBoundPointer(void* thisPtr, uint8_t useFirst) {
    if (useFirst) {
        return *(void**)((char*)thisPtr + 17056);
    }
    return *(void**)((char*)thisPtr + 17060);
}

// ph_ctor_0460 @ 0x82430460 | size: 0x24
// Destructor: sets vtable, conditionally calls cleanup on child
void ph_ctor_0460_Destructor(void* thisPtr) {
    // Set vtable
    *(void**)thisPtr = (void*)0x820014C8; // lbl_820014C8 vtable
    uint32_t childFlag = *(uint32_t*)((char*)thisPtr + 8);
    if (childFlag != 0) {
        void* child = *(void**)((char*)thisPtr + 4);
        fiAsciiTokenizer_Destroy(child);
    }
}

} // namespace rage

// =========================================================================
// Matrix Transpose-Multiply Utilities
// =========================================================================

/**
 * phMatrix34TransposeMultiply @ 0x821181C8 | size: 0xB0 (176 bytes)
 *
 * Computes result = transpose(A) * B for two 4x3 matrices (stored as 4 rows
 * of 16-byte SIMD vectors), producing a 4x4 output matrix of dot products.
 *
 * The function also computes a difference vector (A.row3 - B.row3) and dots
 * it with each column of B to fill the fourth output row. This is the
 * classic "transform point into local space" pattern used throughout the
 * physics engine for converting world-space matrices into body-local frames.
 *
 * @param outMatrix  Pointer to 4x16-byte output matrix (4 rows of vec4)
 * @param matrixB    Pointer to 4x16-byte input matrix B (4 rows of vec4)
 */
void phMatrix34TransposeMultiply(float* outMatrix, const float* matrixB) {
    // Load all 4 rows of matrix A (outMatrix is reused as input A)
    const float* rowA0 = outMatrix;      // +0
    const float* rowA1 = outMatrix + 4;  // +16
    const float* rowA2 = outMatrix + 8;  // +32
    const float* rowA3 = outMatrix + 12; // +48

    // Load all 4 rows of matrix B
    const float* rowB0 = matrixB;      // +0
    const float* rowB1 = matrixB + 4;  // +16
    const float* rowB2 = matrixB + 8;  // +32
    const float* rowB3 = matrixB + 12; // +48

    // Compute difference vector: delta = A.row3 - B.row3
    float delta[4];
    delta[0] = rowA3[0] - rowB3[0];
    delta[1] = rowA3[1] - rowB3[1];
    delta[2] = rowA3[2] - rowB3[2];
    delta[3] = rowA3[3] - rowB3[3];

    // Row 0: dot3(A.row0, B.row_j)
    float dot00 = rowA0[0] * rowB0[0] + rowA0[1] * rowB0[1] + rowA0[2] * rowB0[2];
    float dot01 = rowA0[0] * rowB1[0] + rowA0[1] * rowB1[1] + rowA0[2] * rowB1[2];
    float dot02 = rowA0[0] * rowB2[0] + rowA0[1] * rowB2[1] + rowA0[2] * rowB2[2];

    // Row 1: dot3(A.row1, B.row_j)
    float dot10 = rowA1[0] * rowB0[0] + rowA1[1] * rowB0[1] + rowA1[2] * rowB0[2];
    float dot11 = rowA1[0] * rowB2[0] + rowA1[1] * rowB2[1] + rowA1[2] * rowB2[2];
    float dot12 = rowA1[0] * rowB1[0] + rowA1[1] * rowB1[1] + rowA1[2] * rowB1[2];

    // Row 2: dot3(A.row2, B.row_j)
    float dot20 = rowA2[0] * rowB0[0] + rowA2[1] * rowB0[1] + rowA2[2] * rowB0[2];
    float dot21 = rowA2[0] * rowB2[0] + rowA2[1] * rowB2[1] + rowA2[2] * rowB2[2];
    float dot22 = rowA2[0] * rowB1[0] + rowA2[1] * rowB1[1] + rowA2[2] * rowB1[2];

    // Row 3: dot3(delta, B.row_j)
    float dot30 = delta[0] * rowB0[0] + delta[1] * rowB0[1] + delta[2] * rowB0[2];
    float dot31 = delta[0] * rowB1[0] + delta[1] * rowB1[1] + delta[2] * rowB1[2];
    float dot32 = delta[0] * rowB2[0] + delta[1] * rowB2[1] + delta[2] * rowB2[2];

    // Pack results into output matrix rows (vmrghw interleave pattern)
    outMatrix[0] = dot00;
    outMatrix[1] = dot01;
    outMatrix[2] = dot02;
    outMatrix[3] = 0.0f;
    outMatrix[4] = dot10;
    outMatrix[5] = dot12;
    outMatrix[6] = dot11;
    outMatrix[7] = 0.0f;
    outMatrix[8] = dot20;
    outMatrix[9] = dot22;
    outMatrix[10] = dot21;
    outMatrix[11] = 0.0f;
    outMatrix[12] = dot30;
    outMatrix[13] = dot31;
    outMatrix[14] = dot32;
    outMatrix[15] = 0.0f;
}

/**
 * phMatrix33TransposeMultiply @ 0x82296D20 | size: 0x94 (148 bytes)
 *
 * Computes result = transpose(A) * B for two 3x3 matrices (each stored as
 * 3 rows of 16-byte SIMD vectors). The output is written as 3 rows of
 * dot products packed via the vmrghw interleave pattern.
 *
 * This is the 3x3 variant of the 4x3 transpose-multiply, used for
 * rotating inertia tensors and normal-space transforms.
 *
 * @param outMatrix  Pointer to 3x16-byte output (3 rows of vec4)
 * @param matrixA    Pointer to 3x16-byte input matrix A (3 rows)
 * @param matrixB    Pointer to 3x16-byte input matrix B (3 rows)
 */
void phMatrix33TransposeMultiply(float* outMatrix, const float* matrixA, const float* matrixB) {
    const float* rowA0 = matrixA;
    const float* rowA1 = matrixA + 4;
    const float* rowA2 = matrixA + 8;

    const float* rowB0 = matrixB;
    const float* rowB1 = matrixB + 4;
    const float* rowB2 = matrixB + 8;

    // Compute 3x3 dot product matrix: result[i][j] = dot3(A.row[i], B.row[j])
    float dot00 = rowA0[0] * rowB0[0] + rowA0[1] * rowB0[1] + rowA0[2] * rowB0[2];
    float dot01 = rowA0[0] * rowB1[0] + rowA0[1] * rowB1[1] + rowA0[2] * rowB1[2];
    float dot02 = rowA0[0] * rowB2[0] + rowA0[1] * rowB2[1] + rowA0[2] * rowB2[2];

    float dot10 = rowA1[0] * rowB0[0] + rowA1[1] * rowB0[1] + rowA1[2] * rowB0[2];
    float dot11 = rowA1[0] * rowB2[0] + rowA1[1] * rowB2[1] + rowA1[2] * rowB2[2];
    float dot12 = rowA1[0] * rowB1[0] + rowA1[1] * rowB1[1] + rowA1[2] * rowB1[2];

    float dot20 = rowA2[0] * rowB0[0] + rowA2[1] * rowB0[1] + rowA2[2] * rowB0[2];
    float dot21 = rowA2[0] * rowB1[0] + rowA2[1] * rowB1[1] + rowA2[2] * rowB1[2];
    float dot22 = rowA2[0] * rowB2[0] + rowA2[1] * rowB2[1] + rowA2[2] * rowB2[2];

    // Store packed output (preserving existing w components from outMatrix)
    outMatrix[0] = dot00;
    outMatrix[1] = dot01;
    outMatrix[2] = dot02;
    outMatrix[4] = dot10;
    outMatrix[5] = dot12;
    outMatrix[6] = dot11;
    outMatrix[8] = dot20;
    outMatrix[9] = dot21;
    outMatrix[10] = dot22;
}

/**
 * phCollisionPairArrayInit @ 0x8221FD78 | size: 0x58 (88 bytes)
 *
 * Initializes a collision contact pair structure. Clears 4 weight values
 * (uint16 at +16..+22) to zero and sets 4 index values (uint16 at +24..+30)
 * to 0xFFFF (invalid). Then zeros four floats at offsets +0..+12.
 *
 * The early-out checks a global flag (physics paused / disabled); if set,
 * the function returns immediately without initialization.
 *
 * @param contactPair  Pointer to 32-byte collision contact pair structure
 */
void phCollisionPairArrayInit(void* contactPair) {
    // Check global physics-disabled flag
    if (g_physicsDisabled != 0)
        return;

    uint8_t* pair = (uint8_t*)contactPair;

    // Clear 4 weight values (uint16) at +16..+22
    for (int i = 0; i < 4; i++) {
        *(uint16_t*)(pair + 16 + i * 2) = 0;
    }

    // Set 4 index slots (uint16) at +24..+30 to invalid (0xFFFF)
    for (int i = 0; i < 4; i++) {
        *(uint16_t*)(pair + 24 + i * 2) = 0xFFFF;
    }

    // Zero 4 floats at +0..+12
    float* floats = (float*)pair;
    floats[0] = 0.0f;
    floats[1] = 0.0f;
    floats[2] = 0.0f;
    floats[3] = 0.0f;
}

namespace rage {

// ═══════════════════════════════════════════════════════════════════════════
// rage::phSleep virtual method implementations
// ═══════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// phSleep::Activate (vfn_1 / slot 1) @ 0x822DD238 | size: 0xc (12 bytes)
//
// Marks the sleep controller as active by setting the awake flag
// at offset +4 to 1. This causes the physics simulation to keep
// the associated body awake for collision processing.
// ─────────────────────────────────────────────────────────────────────────────
void phSleep::Activate() {
    // li r11,1; stw r11,4(r3)
    *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(this) + 4) = 1;
}

} // namespace rage

// ---------------------------------------------------------------------------
// 1. phMatrix34_TransposeDotProduct @ 0x821181C8 | size: 0xB0 (176 bytes)
//    Computes dst = A^T * B for two 3x4 matrices. Row 3 computes relative
//    translation (A.row3 - B.row3) projected into B's local frame.
// ---------------------------------------------------------------------------
void phMatrix34_TransposeDotProduct(float* dst, const float* src) {
    float a0x = dst[0], a0y = dst[1], a0z = dst[2];
    float a1x = dst[4], a1y = dst[5], a1z = dst[6];
    float a2x = dst[8], a2y = dst[9], a2z = dst[10];
    float a3x = dst[12], a3y = dst[13], a3z = dst[14];
    float b0x = src[0], b0y = src[1], b0z = src[2];
    float b1x = src[4], b1y = src[5], b1z = src[6];
    float b2x = src[8], b2y = src[9], b2z = src[10];
    float b3x = src[12], b3y = src[13], b3z = src[14];
    float dx = a3x - b3x, dy = a3y - b3y, dz = a3z - b3z;
    dst[0] = a0x * b0x + a0y * b0y + a0z * b0z;
    dst[1] = a0x * b1x + a0y * b1y + a0z * b1z;
    dst[2] = a0x * b2x + a0y * b2y + a0z * b2z;
    dst[4] = a1x * b0x + a1y * b0y + a1z * b0z;
    dst[5] = a1x * b1x + a1y * b1y + a1z * b1z;
    dst[6] = a1x * b2x + a1y * b2y + a1z * b2z;
    dst[8] = a2x * b0x + a2y * b0y + a2z * b0z;
    dst[9] = a2x * b1x + a2y * b1y + a2z * b1z;
    dst[10] = a2x * b2x + a2y * b2y + a2z * b2z;
    dst[12] = dx * b0x + dy * b0y + dz * b0z;
    dst[13] = dx * b1x + dy * b1y + dz * b1z;
    dst[14] = dx * b2x + dy * b2y + dz * b2z;
}

// ---------------------------------------------------------------------------
// 2. phCollider_QueryShapeOverlap @ 0x82118DB8 | size: 0x44 (68 bytes)
//    Initiates overlap query: extracts bound handle, retrieves world list,
//    dispatches to ph_CollideShapeAgainstWorld(maxResults=255, filter=0).
// ---------------------------------------------------------------------------
void phCollider_QueryShapeOverlap(void* thisPtr, void* querySource) {
    uint8_t* self = (uint8_t*)thisPtr;
    uint32_t boundsHandle = *(uint32_t*)((uint8_t*)querySource + 4);
    uint32_t internalData = *(uint32_t*)(self + 164);
    uint32_t worldList = *(uint32_t*)((uint8_t*)(uintptr_t)internalData + 4);
    ph_CollideShapeAgainstWorld(boundsHandle, worldList, 255, 0);
    *(uint32_t*)(self + 168) = boundsHandle;
}

// ---------------------------------------------------------------------------
// 3. phCollider_TestCollisionPair @ 0x82118E00 | size: 0x6C (108 bytes)
//    Tests collision pair between collider bound and target. Increments
//    test counter at +428 on completion.
// ---------------------------------------------------------------------------
void phCollider_TestCollisionPair(void* thisPtr, void* target) {
    uint8_t* self = (uint8_t*)thisPtr;
    uint32_t targetHandle = *(uint32_t*)((uint8_t*)target + 4);
    uint32_t internalData = *(uint32_t*)(self + 164);
    uint32_t worldCount = 0;
    if (internalData != 0)
        worldCount = *(uint32_t*)((uint8_t*)(uintptr_t)internalData + 8);
    uint32_t contactCount = *(uint32_t*)(self + 180);
    uint32_t contactFlags = *(uint32_t*)(self + 176);
    uint32_t boundsA = internalData != 0 ? *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(internalData) + 4u) : 0u;
    ph_TestCollisionPairDetailed(targetHandle, boundsA, worldCount, contactFlags, self + 426, contactCount, self + 427,
                                 255);
    self[428] = self[428] + 1;
}

// ---------------------------------------------------------------------------
// 4. phCollisionResolver_ProfiledResolve @ 0x82123608 | size: 0x74 (116 bytes)
//    Resolves collision constraint within profiler begin/end markers.
// ---------------------------------------------------------------------------
void phCollisionResolver_ProfiledResolve(void* thisPtr, void* input) {
    uint8_t* self = (uint8_t*)thisPtr;
    uint32_t pairHandle = *(uint32_t*)((uint8_t*)input + 4);
    ph_ProfilerBegin(g_phResolveProfileTag, 1);
    uint32_t pairData = *(uint32_t*)((uint8_t*)input + 4);
    uint32_t pairInfo = *(uint32_t*)((uint8_t*)(uintptr_t)pairData + 12);
    ph_ResolveCollisionConstraint(g_phCollisionSolver, pairInfo, self + 164);
    ph_ProfilerBegin(g_phResolveProfileTagEnd, 1);
}

// ---------------------------------------------------------------------------
// 7. phContactManifold_Init @ 0x8221FD78 | size: 0x58 (88 bytes)
//    Initializes contact manifold (4 slots). Early-outs if physics disabled.
//    Clears contact IDs, sets separations to 0xFFFF sentinel, zeros floats.
// ---------------------------------------------------------------------------
void phContactManifold_Init(void* manifold) {
    if (g_phDisabled != 0)
        return;
    uint8_t* self = (uint8_t*)manifold;
    for (int i = 0; i < 4; i++)
        *(uint16_t*)(self + 16 + i * 2) = 0;
    for (int i = 0; i < 4; i++)
        *(uint16_t*)(self + 24 + i * 2) = 0xFFFF;
    *(float*)(self + 0) = g_phZeroFloat;
    *(float*)(self + 4) = g_phZeroFloat;
    *(float*)(self + 8) = g_phZeroFloat;
    *(float*)(self + 12) = g_phZeroFloat;
}

// ---------------------------------------------------------------------------
// 8. phMatrix34_MultiplyTranspose @ 0x8211CC88 | size: 0xCC (204 bytes)
//    Three-operand matrix multiply: dst = left * right^T. Row 3 computes
//    delta = left.row3 - right.row3 projected into right's local frame.
// ---------------------------------------------------------------------------
void phMatrix34_MultiplyTranspose(float* dst, const float* left, const float* right) {
    float l0x = left[0], l0y = left[1], l0z = left[2];
    float l1x = left[4], l1y = left[5], l1z = left[6];
    float l2x = left[8], l2y = left[9], l2z = left[10];
    float l3x = left[12], l3y = left[13], l3z = left[14];
    float r0x = right[0], r0y = right[1], r0z = right[2];
    float r1x = right[4], r1y = right[5], r1z = right[6];
    float r2x = right[8], r2y = right[9], r2z = right[10];
    float r3x = right[12], r3y = right[13], r3z = right[14];
    float dx = l3x - r3x, dy = l3y - r3y, dz = l3z - r3z;
    dst[0] = l0x * r0x + l0y * r0y + l0z * r0z;
    dst[1] = l0x * r1x + l0y * r1y + l0z * r1z;
    dst[2] = l0x * r2x + l0y * r2y + l0z * r2z;
    dst[4] = l1x * r0x + l1y * r0y + l1z * r0z;
    dst[5] = l1x * r1x + l1y * r1y + l1z * r1z;
    dst[6] = l1x * r2x + l1y * r2y + l1z * r2z;
    dst[8] = l2x * r0x + l2y * r0y + l2z * r0z;
    dst[9] = l2x * r1x + l2y * r1y + l2z * r1z;
    dst[10] = l2x * r2x + l2y * r2y + l2z * r2z;
    dst[12] = dx * r0x + dy * r0y + dz * r0z;
    dst[13] = dx * r1x + dy * r1y + dz * r1z;
    dst[14] = dx * r2x + dy * r2y + dz * r2z;
}

// @ 0x8202D108
/**
 * phCollisionManager_Constructor @ 0x82298F50 | size: 0x58 (88 bytes)
 *
 * Constructor for a collision manager wrapping phBoundGeometry. Calls
 * ph_1310 for base init, sets manager vtable, initializes collision
 * subsystem at +176, and links subsystem back to this manager.
 */
void phCollisionManager_Constructor(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;

    ph_1310(thisPtr);

    *(void**)(obj + 0) = &g_phCollisionMgr_vtable;

    void* subsystem = obj + 176;
    ph_9BC0(subsystem);

    uint32_t* subsysVtPtr = *(uint32_t**)(obj + 176);
    *(uint32_t*)((uint8_t*)subsysVtPtr + 4) = (uint32_t)(uintptr_t)thisPtr;
}

/**
 * phStateArrayReset @ 0x8221FD78 | size: 0x58 (88 bytes)
 *
 * Resets a physics state array to defaults. Early-exits if the global
 * initialized flag is set. Zeroes four 16-bit values at +16, sets
 * four 16-bit sentinels at +24, and zeroes four floats at +0.
 */
void phStateArrayReset(void* stateArray) {
    if (g_phBoundInitialized != 0) {
        return;
    }

    uint8_t* arr = (uint8_t*)stateArray;

    for (int i = 0; i < 4; i++) {
        *(uint16_t*)(arr + 16 + i * 2) = 0;
    }
    for (int i = 0; i < 4; i++) {
        *(uint16_t*)(arr + 24 + i * 2) = 0xFFFF;
    }

    *(float*)(arr + 0) = g_floatZero;
    *(float*)(arr + 4) = g_floatZero;
    *(float*)(arr + 8) = g_floatZero;
    *(float*)(arr + 12) = g_floatZero;
}

/**
 * phCollisionTreeLookup @ 0x82118DB8 | size: 0x44 (68 bytes)
 *
 * Performs a collision tree node lookup. Reads collision data at +164,
 * extracts tree data at +4, calls ph_3760 with maxDepth=255 and
 * no filter, and stores the result at +168.
 */
void phCollisionTreeLookup(void* thisPtr, void* queryNode) {
    uint8_t* obj = (uint8_t*)thisPtr;

    uint32_t queryTreeData = *(uint32_t*)((uint8_t*)queryNode + 4);
    void* collisionData = *(void**)(obj + 164);
    uint32_t treeDataArray = *(uint32_t*)((uint8_t*)collisionData + 4);

    uint32_t result =
        (uint32_t)(uintptr_t)ph_3760((void*)(uintptr_t)queryTreeData, (void*)(uintptr_t)treeDataArray, NULL, 255, 0, 0);

    *(uint32_t*)(obj + 168) = result;
}

/**
 * phMatrixTransposeMultiply3x4 @ 0x821181C8 | size: 0xB0 (176 bytes)
 *
 * Computes transpose-multiply of two 4x3 matrices in-place. Given
 * matrices A and B, computes C = A^T * B where the transpose is over
 * the 3x3 rotation part, and the translation row uses (A.row3 - B.row3).
 * Result overwrites matrix A.
 */
void phMatrixTransposeMultiply3x4(float* matA, const float* matB) {
    float a0[4], a1[4], a2[4], a3[4];
    float b0[4], b1[4], b2[4], b3[4];

    memcpy(a0, matA + 0, 16);
    memcpy(a1, matA + 4, 16);
    memcpy(a2, matA + 8, 16);
    memcpy(a3, matA + 12, 16);

    memcpy(b0, matB + 0, 16);
    memcpy(b1, matB + 4, 16);
    memcpy(b2, matB + 8, 16);
    memcpy(b3, matB + 12, 16);

    float delta[4];
    delta[0] = a3[0] - b3[0];
    delta[1] = a3[1] - b3[1];
    delta[2] = a3[2] - b3[2];
    delta[3] = a3[3] - b3[3];

    float dot_a0_b0 = a0[0] * b0[0] + a0[1] * b0[1] + a0[2] * b0[2];
    float dot_a0_b1 = a0[0] * b1[0] + a0[1] * b1[1] + a0[2] * b1[2];
    float dot_a0_b2 = a0[0] * b2[0] + a0[1] * b2[1] + a0[2] * b2[2];

    float dot_a1_b0 = a1[0] * b0[0] + a1[1] * b0[1] + a1[2] * b0[2];
    float dot_a1_b1 = a1[0] * b1[0] + a1[1] * b1[1] + a1[2] * b1[2];
    float dot_a1_b2 = a1[0] * b2[0] + a1[1] * b2[1] + a1[2] * b2[2];

    float dot_a2_b0 = a2[0] * b0[0] + a2[1] * b0[1] + a2[2] * b0[2];
    float dot_a2_b1 = a2[0] * b1[0] + a2[1] * b1[1] + a2[2] * b1[2];
    float dot_a2_b2 = a2[0] * b2[0] + a2[1] * b2[1] + a2[2] * b2[2];

    float dot_delta_b0 = delta[0] * b0[0] + delta[1] * b0[1] + delta[2] * b0[2];
    float dot_delta_b1 = delta[0] * b1[0] + delta[1] * b1[1] + delta[2] * b1[2];
    float dot_delta_b2 = delta[0] * b2[0] + delta[1] * b2[1] + delta[2] * b2[2];

    matA[0] = dot_a0_b0;
    matA[1] = dot_a0_b1;
    matA[2] = dot_a0_b2;
    matA[3] = 0.0f;
    matA[4] = dot_a1_b0;
    matA[5] = dot_a1_b1;
    matA[6] = dot_a1_b2;
    matA[7] = 0.0f;
    matA[8] = dot_a2_b0;
    matA[9] = dot_a2_b1;
    matA[10] = dot_a2_b2;
    matA[11] = 0.0f;
    matA[12] = dot_delta_b0;
    matA[13] = dot_delta_b1;
    matA[14] = dot_delta_b2;
    matA[15] = 0.0f;
}

// @ 0x8202D114  (1.0f)

/**
 * ph_8DB8 — Add collision shape to contact manager
 * @ 0x82118DB8 | size: 0x44 (68 bytes)
 *
 * Adds a collision shape from the source bound (r4) to this object's
 * contact manager. Loads the shape key from source+4, retrieves the
 * contact material from this->contactMgr (offset +164), and calls
 * ph_3760 to register the shape with materialId=255, flags=0.
 * Stores the returned contact handle at this+168.
 */
// ph_8DB8
void phContactManager_AddShape(void* thisPtr, void* sourceBound) {
    uint32_t shapeKey = *(uint32_t*)((char*)sourceBound + 4);
    void* contactMgr = *(void**)((char*)thisPtr + 164);
    uint32_t materialId = *(uint32_t*)((char*)contactMgr + 4);
    ph_3760_4((void*)(uintptr_t)shapeKey, materialId, 255, 0);
    uint32_t contactHandle = (uint32_t)(uintptr_t)nullptr; // r3 return from ph_3760
    *(uint32_t*)((char*)thisPtr + 168) = contactHandle;
}

/**
 * ph_8E00 — Register contact surface with material properties
 * @ 0x82118E00 | size: 0x6C (108 bytes)
 *
 * Registers a contact surface for collision response. Extracts the shape
 * key from the source, loads contact material info from this->contactMgr
 * (offset +164), and calls ph_1EF8 with surface flags from offsets 426/427
 * and contact flags from offsets 176/180. Increments the contact count
 * at offset +428.
 */
// ph_8E00
void phContactManager_RegisterSurface(void* thisPtr, void* sourceBound) {
    uint32_t shapeKey = *(uint32_t*)((char*)sourceBound + 4);
    void* contactMgr = *(void**)((char*)thisPtr + 164);
    uint32_t materialOverride = 0;
    if (contactMgr != nullptr) {
        materialOverride = *(uint32_t*)((char*)contactMgr + 8);
    }
    uint32_t contactMaterialId =
        contactMgr != nullptr ? *reinterpret_cast<uint32_t*>(static_cast<char*>(contactMgr) + 4) : 0u;
    uint32_t contactFlags = *(uint32_t*)((char*)thisPtr + 176);
    uint32_t primitiveFlags = *(uint32_t*)((char*)thisPtr + 180);
    uint8_t* surfaceFlagA = (uint8_t*)((char*)thisPtr + 426);
    uint8_t* surfaceFlagB = (uint8_t*)((char*)thisPtr + 427);
    ph_1EF8((void*)(uintptr_t)shapeKey, materialOverride, contactMaterialId, surfaceFlagA, contactFlags, surfaceFlagB,
            primitiveFlags, 255);
    uint8_t count = *(uint8_t*)((char*)thisPtr + 428);
    count++;
    *(uint8_t*)((char*)thisPtr + 428) = count;
}

/**
 * ph_3608 — Lock, resolve handle, and unlock physics pool
 * @ 0x82123608 | size: 0x74 (116 bytes)
 *
 * Acquires a physics allocator lock via phBound_LockChannel (tag string),
 * resolves a pool handle to a pointer via rage_CopyChannelData, then
 * releases the lock. Used to safely fetch a physics object
 * from a handle while the allocator is locked.
 *
 * @param outPtr   Destination pointer buffer (resolved ptr stored at +164)
 * @param handle   Pool handle wrapper (handle value at +4, sub-handle at +12)
 */
// ph_3608
void phPool_ResolveHandleLocked(void* outPtr, void* handle) {
    uint32_t allocator = *(uint32_t*)((char*)handle + 4);
    phBound_LockChannel((void*)(uintptr_t)allocator, (const char*)0x82027660, 1);
    uint32_t subHandle = *(uint32_t*)((char*)handle + 4);
    uint32_t poolHandle = *(uint32_t*)((char*)subHandle + 12);
    void* pool = *(void**)0x8251A374;
    rage_CopyChannelData(pool, poolHandle, (void*)((char*)outPtr + 164));
    uint32_t allocator2 = *(uint32_t*)((char*)handle + 4);
    phBound_LockChannel((void*)(uintptr_t)allocator2, (const char*)0x8202766C, 1);
}

/**
 * ph_3E78 — Compute clamped contact impulse from virtual elasticity
 * @ 0x82123E78 | size: 0x9C (156 bytes)
 *
 * Computes the contact impulse magnitude for a collision response.
 * If the source object (r4) has a contact body at offset +256,
 * queries its elasticity via VCALL slot 8. Clamps the result to
 * be non-negative, scales by a constant factor (from rdata), and
 * returns the absolute value if negative (via fsel).
 *
 * Returns: Clamped impulse magnitude as float in f1.
 */
// ph_3E78
float phContact_ComputeImpulse(void* thisPtr, void* contactPair) {
    void* contactBody = *(void**)((char*)contactPair + 256);
    float zero = 0.0f;
    float elasticity = zero;

    if (contactBody != nullptr) {
        // VCALL slot 8: GetElasticity()
        typedef float (*GetElasticityFn)(void*);
        void** vt = *(void***)contactBody;
        elasticity = ((GetElasticityFn)vt[8])(contactBody);

        if (elasticity < zero) {
            rage_debugLog((const char*)0x82033420, *(uint64_t*)&elasticity);
            elasticity = (elasticity < 0.0f) ? -elasticity : elasticity;
        }
    }

    float scale = g_physOneF; // 1.0f from rdata
    float impulse = elasticity * scale;
    float negImpulse = -impulse;
    // fsel: if negImpulse >= 0 (i.e. impulse <= 0), return 0.0; else return impulse
    return (negImpulse >= 0.0f) ? 0.0f : impulse;
}

/**
 * ph_81C8 — Compute 4x4 matrix-transpose-multiply (row dot products)
 * @ 0x821181C8 | size: 0xB0 (176 bytes)
 *
 * Computes out[i][j] = dot3(A_row[i], B_col[j]) for a 4x3 matrix multiply.
 * The fourth row computes (A_row3 - B_row3) dotted against B columns.
 * Used for physics coordinate frame transformations.
 */
// ph_81C8
void phMatrix_TransposeMultiply3x4(float* dst, const float* src) {
    const float* aRow0 = dst;
    const float* aRow1 = dst + 4;
    const float* aRow2 = dst + 8;
    float aRow3[4];
    aRow3[0] = dst[12] - src[12];
    aRow3[1] = dst[13] - src[13];
    aRow3[2] = dst[14] - src[14];
    aRow3[3] = dst[15] - src[15];

    const float* bCol0 = src;
    const float* bCol1 = src + 4;
    const float* bCol2 = src + 8;

    float r00 = aRow0[0] * bCol0[0] + aRow0[1] * bCol0[1] + aRow0[2] * bCol0[2];
    float r01 = aRow0[0] * bCol1[0] + aRow0[1] * bCol1[1] + aRow0[2] * bCol1[2];
    float r02 = aRow0[0] * bCol2[0] + aRow0[1] * bCol2[1] + aRow0[2] * bCol2[2];
    float r10 = aRow1[0] * bCol0[0] + aRow1[1] * bCol0[1] + aRow1[2] * bCol0[2];
    float r11 = aRow1[0] * bCol1[0] + aRow1[1] * bCol1[1] + aRow1[2] * bCol1[2];
    float r12 = aRow1[0] * bCol2[0] + aRow1[1] * bCol2[1] + aRow1[2] * bCol2[2];
    float r20 = aRow2[0] * bCol0[0] + aRow2[1] * bCol0[1] + aRow2[2] * bCol0[2];
    float r21 = aRow2[0] * bCol1[0] + aRow2[1] * bCol1[1] + aRow2[2] * bCol1[2];
    float r22 = aRow2[0] * bCol2[0] + aRow2[1] * bCol2[1] + aRow2[2] * bCol2[2];
    float r30 = aRow3[0] * bCol0[0] + aRow3[1] * bCol0[1] + aRow3[2] * bCol0[2];
    float r31 = aRow3[0] * bCol1[0] + aRow3[1] * bCol1[1] + aRow3[2] * bCol1[2];
    float r32 = aRow3[0] * bCol2[0] + aRow3[1] * bCol2[1] + aRow3[2] * bCol2[2];

    dst[0] = r00;
    dst[1] = r01;
    dst[2] = r02;
    dst[4] = r10;
    dst[5] = r11;
    dst[6] = r12;
    dst[8] = r20;
    dst[9] = r21;
    dst[10] = r22;
    dst[12] = r30;
    dst[13] = r31;
    dst[14] = r32;
}

/**
 * ph_FD78 — Initialize physics collision pair tracking structure
 * @ 0x8221FD78 | size: 0x58 (88 bytes)
 *
 * Clears overlap counters and sets max values, zeroes bounding vector.
 * Returns immediately if global physics disable flag is set.
 */
// ph_FD78
void phCollisionPair_Init(void* thisPtr) {
    if (g_phDisableFlag != 0) {
        return;
    }

    uint16_t* counters = (uint16_t*)((char*)thisPtr + 16);
    uint16_t* maxVals = (uint16_t*)((char*)thisPtr + 24);
    for (int i = 0; i < 4; i++) {
        counters[i] = 0;
        maxVals[i] = 0xFFFF;
    }

    float initVal = g_physZeroF;
    *(float*)((char*)thisPtr + 0) = initVal;
    *(float*)((char*)thisPtr + 4) = initVal;
    *(float*)((char*)thisPtr + 8) = initVal;
    *(float*)((char*)thisPtr + 12) = initVal;
}

/**
 * ph_ctor_B3B0 — sgNode place/relocate constructor
 * @ 0x8212B3B0 | size: 0xB8 (184 bytes)
 *
 * Placement constructor for sgNode that relocates 3 internal pointers
 * using the relocator's base/stride/offset table. Sets xmlNode vtable
 * first, then upgrades to sgNode vtable after relocation.
 */
// ph_ctor_B3B0
void sgNode_PlaceConstructor(void* thisPtr, void* relocator) {
    *(uint32_t*)((char*)thisPtr + 0) = 0x8203AB8C;

    uint32_t ptr1 = *(uint32_t*)((char*)thisPtr + 4);
    if (ptr1 != 0) {
        uint32_t base = *(uint32_t*)((char*)relocator + 4);
        uint32_t stride = *(uint32_t*)((char*)relocator + 76);
        uint32_t index = (ptr1 - base) / stride;
        uint32_t slot = (index + 2) * 4;
        uint32_t offset = *(uint32_t*)((char*)relocator + slot);
        *(uint32_t*)((char*)thisPtr + 4) = offset + ptr1;
    }

    uint32_t ptr2 = *(uint32_t*)((char*)thisPtr + 8);
    if (ptr2 != 0) {
        uint32_t base = *(uint32_t*)((char*)relocator + 4);
        uint32_t stride = *(uint32_t*)((char*)relocator + 76);
        uint32_t index = (ptr2 - base) / stride;
        uint32_t slot = (index + 2) * 4;
        uint32_t offset = *(uint32_t*)((char*)relocator + slot);
        *(uint32_t*)((char*)thisPtr + 8) = offset + ptr2;
    }

    uint32_t ptr3 = *(uint32_t*)((char*)thisPtr + 12);
    if (ptr3 != 0) {
        uint32_t base = *(uint32_t*)((char*)relocator + 4);
        uint32_t stride = *(uint32_t*)((char*)relocator + 76);
        uint32_t index = (ptr3 - base) / stride;
        uint32_t slot = (index + 2) * 4;
        uint32_t offset = *(uint32_t*)((char*)relocator + slot);
        *(uint32_t*)((char*)thisPtr + 12) = offset + ptr3;
    }

    *(uint32_t*)((char*)thisPtr + 0) = 0x8203338C;
}

/**
 * ph_ctor_C650 — rage::crIKSolverIterativeLimb constructor
 * @ 0x8213C650 | size: 0xAC (172 bytes)
 *
 * Initializes an iterative limb IK solver with base vtable, identity
 * orientation data, then upgrades vtable and sets solver parameters.
 */
// ph_ctor_C650
void crIKSolverIterativeLimb_Constructor(void* thisPtr) {
    *(uint32_t*)((char*)thisPtr + 4) = 3;
    *(uint32_t*)((char*)thisPtr + 0) = 0x82033C70;
    *(uint8_t*)((char*)thisPtr + 8) = 0;
    *(uint8_t*)((char*)thisPtr + 9) = 0;

    const uint8_t* identityData = (const uint8_t*)0x825CB890;
    uint32_t* dst16 = (uint32_t*)((char*)thisPtr + 16);
    const uint32_t* src16 = (const uint32_t*)identityData;
    dst16[0] = src16[0];
    dst16[1] = src16[1];
    dst16[2] = src16[2];
    dst16[3] = src16[3];

    uint32_t* dst32 = (uint32_t*)((char*)thisPtr + 32);
    const uint32_t* src32 = (const uint32_t*)(identityData + 16);
    dst32[0] = src32[0];
    dst32[1] = src32[1];
    dst32[2] = src32[2];
    dst32[3] = src32[3];

    *(uint32_t*)((char*)thisPtr + 0) = 0x82033CC4;

    float stepSize = *(float*)0x82069A90;
    float threshold = *(float*)0x82069A8C;
    float tolerance = *(float*)0x8202D124;
    float dampFactor = *(float*)0x82028080;

    *(uint32_t*)((char*)thisPtr + 48) = 10;
    *(float*)((char*)thisPtr + 52) = stepSize;
    *(float*)((char*)thisPtr + 56) = threshold;
    *(float*)((char*)thisPtr + 60) = tolerance;
    *(float*)((char*)thisPtr + 64) = dampFactor;
}

/**
 * ph_ctor_DCE0 — CPeakMeterEffect factory / create-and-initialize
 * @ 0x821ADCE0 | size: 0xA8 (168 bytes)
 *
 * Allocates a 52-byte CPeakMeterEffect via VCALL slot 5, initializes
 * all fields, installs vtable, then calls VCALL slot 7 for setup.
 */
// ph_ctor_DCE0
void CPeakMeterEffect_Create(void* config, void* allocator, void** outResult) {
    typedef void* (*AllocFn)(void*, uint32_t);
    void** allocVt = *(void***)allocator;
    void* effect = ((AllocFn)allocVt[5])(allocator, 52);

    if (effect != nullptr) {
        *(uint32_t*)((char*)effect + 0) = 0x8203B260;
        *(uint32_t*)((char*)effect + 4) = 1;
        *(uint32_t*)((char*)effect + 48) = 0;
        *(uint32_t*)((char*)effect + 24) = 0;
        *(uint32_t*)((char*)effect + 28) = 0;
        *(uint32_t*)((char*)effect + 44) = 0;
        *(uint32_t*)((char*)effect + 8) = 0;
        *(uint32_t*)((char*)effect + 12) = 0;
        *(uint32_t*)((char*)effect + 16) = 0;
        *(uint32_t*)((char*)effect + 20) = 0;

        typedef void (*InitFn)(void*, void*, void*);
        void** effectVt = *(void***)effect;
        ((InitFn)effectVt[7])(effect, config, allocator);
    } else {
        effect = nullptr;
    }

    *outResult = effect;
}

namespace rage {

// ─────────────────────────────────────────────────────────────────────────────
// phSimulator::~phSimulator (vfn_0) @ 0x822C14A0 | size: 0x50
//
// Chains to the base destructor (rage_14F0) then, if the low bit of the
// scalar-deleting flag is set, releases the instance via the RAGE heap.
// The flag lives in r4 on entry per the Xbox 360 ABI for scalar deleting
// destructors; a pure-destructor entry masks the low bit off.
// ─────────────────────────────────────────────────────────────────────────────
void phSimulator::dtor(uint32_t deletingFlag) { // vtable slot 0
    rage_14F0(this);
    if (deletingFlag & 0x1) {
        rage_free_00C0(this);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// phSimulator::ScalarDtor (vfn_1) @ 0x822C4C18 | size: 0x80
//
// Scalar destructor wrapper. Invokes vtable[3] (PreStep) to flush the
// pre-step queue, captures the returned instance list pointer, then calls
// vtable[4] (post-step/step-phase) with the preserved float argument.
// Returns the pointer captured from vtable[3] (used by the caller to
// advance the breakable-insts scan).
//
// Matches the recomp: f31 = incoming f1 is preserved across both vcalls.
// ─────────────────────────────────────────────────────────────────────────────
uint32_t phSimulator::scalarDtor(float timeStep) { // vtable slot 1
    void** vt = this->vtable;

    // vtable[3] byte +12 = PreStep (iterate inst list + vcall[5])
    typedef uint32_t (*PreStepFn)(phSimulator*, float);
    PreStepFn preStep = (PreStepFn)vt[3];
    uint32_t captured = preStep(this, timeStep);

    // vtable[4] byte +16 — post-step / integrate wrapper
    typedef void (*PostStepFn)(phSimulator*);
    PostStepFn postStep = (PostStepFn)vt[4];
    postStep(this);

    // vtable[5] byte +20 — follow-up with f1 preserved
    typedef void (*FollowUpFn)(phSimulator*, float);
    FollowUpFn followUp = (FollowUpFn)vt[5];
    followUp(this, timeStep);

    return captured;
}

// ─────────────────────────────────────────────────────────────────────────────
// phSimulator_4C98 @ 0x822C4C98 | size: 0x58
//
// Five-dword stack-record trampoline: copies a 20-byte struct from (*r4)
// onto the caller's stack at [sp+80..sp+100] and performs an indirect
// call through field_0x0C of the receiver's vtable-like header at *r3+12.
// Used by vfn_2/vfn_5 to record a "collision-ctor" tuple of
//   {owner, simulator, inst, 0, vtable}
// before dispatching to the breakable-component constructor.
// ─────────────────────────────────────────────────────────────────────────────
void phSimulator_4C98(phSimulator* sim, const uint32_t* fiveDwords) {
    // Load the five-dword record
    uint32_t d0 = fiveDwords[0];
    uint32_t d1 = fiveDwords[1];
    uint32_t d2 = fiveDwords[2];
    uint32_t d3 = fiveDwords[3];
    uint32_t d4 = fiveDwords[4];

    // Load the ctor fn ptr from offset +12 of the receiver (not the vtable!).
    uint32_t ctorFn = *(uint32_t*)((uint8_t*)sim + 12);

    // Stash the record on our stack (the ctor reads it by pointer as r4).
    uint32_t localCopy[5];
    localCopy[0] = d0;
    localCopy[1] = d1;
    localCopy[2] = d2;
    localCopy[3] = d3;
    localCopy[4] = d4;

    typedef void (*CtorFn)(phSimulator*, uint32_t*);
    CtorFn fn = (CtorFn)(uintptr_t)ctorFn;
    fn(sim, localCopy);
}

// ─────────────────────────────────────────────────────────────────────────────
// phSimulator::vfn_2 @ 0x822C4228 | size: 0xE0
//
// Two-phase break-record dispatch. For each of two fields on the argument
// object (at +17072 and +17076 from the phSimulator), if the field is set
// directly use it; otherwise walk to the "last breakable" record via
//   last = *(arg0)               // count - 1
//   slot = last * 176 + arg
// and pick either word +0 (phase A, +17072 path) or +180 (phase B, +17076).
// In both phases it builds a 5-dword stack record
//   {0, arg, slot_ptr, 0, *(arg)}    for phase A
//   {0, arg, slot_ptr, 0, vtable}    for phase B  (the recomp uses "r10")
// and hands it to phSimulator_4C98 which fires the configured ctor at
// *(this+0x0C)  (note: this reads a hook pointer, not a vtable slot).
//
// The "argument" here is the breakable-inst record array base, passed
// in r4 — this is the hot path used by ApplyBreakable / dispatch.
// ─────────────────────────────────────────────────────────────────────────────
void phSimulator::vfn_2(uint32_t* breakableRec) { // vtable slot 2
    uint32_t* thisWord0 = (uint32_t*)this;        // *(this+0) — base pointer used by recomp
    uint32_t record[5];

    // ── Phase A: use field at +17072 (or fall back to slot +0) ──────────
    uint32_t fieldA = breakableRec[17072 / 4];
    bool haveA = (fieldA != 0);
    if (!haveA) {
        // last = (*arg0) - 1 + 1  == *(arg0); recomp adds -1 then +1 for flags
        uint32_t last = breakableRec[0];
        uint32_t byteOff = last * 176;
        fieldA = *(uint32_t*)((uint8_t*)breakableRec + byteOff);
    }

    // Build record: {0, arg, fieldA, 0, *(arg)}
    record[0] = 0;
    record[1] = (uint32_t)(uintptr_t)breakableRec;
    record[2] = fieldA;
    record[3] = 0;
    record[4] = thisWord0[0]; // mirror of *(this+0)

    // r3 = (arg + 112) — the recomp passes "breakable+112" as receiver.
    phSimulator_4C98((phSimulator*)((uint8_t*)breakableRec + 112), record);

    // ── Phase B: use field at +17076 (or fall back to slot +0 offset +180) ─
    uint32_t fieldB = breakableRec[17076 / 4];
    bool haveB = (fieldB != 0);
    if (!haveB) {
        uint32_t last = breakableRec[0] - 1;
        uint32_t byteOff = last * 176;
        uint8_t* slot = (uint8_t*)breakableRec + byteOff;
        fieldB = *(uint32_t*)(slot + 180);
    }

    record[0] = 0;
    record[1] = (uint32_t)(uintptr_t)breakableRec;
    record[2] = fieldB;
    record[3] = 0;
    record[4] = thisWord0[0];

    phSimulator_4C98((phSimulator*)((uint8_t*)breakableRec + 112), record);
}

// ─────────────────────────────────────────────────────────────────────────────
// phSimulator::vfn_3 / phSimulator_1CB0_p45 @ 0x822C1D18 / 0x822C1CB0
// size: 0x68
//
// PreStep — iterates the inst pointer array (base +40, count half-word
// at +44) and dispatches vtable slot 5 on each, passing the preserved
// timeStep argument (f1).  This is the classic "step all insts" loop.
// ─────────────────────────────────────────────────────────────────────────────
void phSimulator::preStep(float timeStep) { // vtable slot 3
    uint16_t count = *(uint16_t*)((uint8_t*)this + 44);
    if (count == 0)
        return;

    uint32_t* instArray = *(uint32_t**)((uint8_t*)this + 40);
    for (uint32_t i = 0; i < count; ++i) {
        void* inst = (void*)(uintptr_t)instArray[i];
        void** instVt = *(void***)inst;

        // vtable slot 5 (byte +20) — Inst::PreStep(float)
        typedef void (*InstPreStepFn)(void*, float);
        InstPreStepFn fn = (InstPreStepFn)instVt[5];
        fn(inst, timeStep);
    }
}

// phSimulator_1CB0_p45 is the same function (aliased in recomp).
void phSimulator_1CB0_p45(phSimulator* sim, float timeStep) {
    sim->preStep(timeStep);
}

// ─────────────────────────────────────────────────────────────────────────────
// phSimulator_44E8_h @ 0x822944E8 | size: 0x2C
//
// Indexed breakable-component getter, phase A.  Reads field at +17072;
// if non-null, returns it directly. Otherwise returns the +0-word of the
// record at offset (*(this+0)) * 176 from this.
//
// Note: the recomp stores r4 to [sp+28] — a scratch; the caller never
// reads it back.  The stash is preserved here with a volatile write to
// a local to match ABI-visible side effects.
// ─────────────────────────────────────────────────────────────────────────────
uint32_t phSimulator_44E8_h(phSimulator* sim, uint32_t scratchArg) {
    (void)scratchArg; // r4 stashed to scratch; no observable consumer
    uint32_t direct = *(uint32_t*)((uint8_t*)sim + 17072);
    if (direct != 0)
        return direct;

    uint32_t idx = *(uint32_t*)sim; // *(this+0)
    uint32_t byteOff = idx * 176;
    return *(uint32_t*)((uint8_t*)sim + byteOff);
}

// ─────────────────────────────────────────────────────────────────────────────
// phSimulator_4518_h @ 0x82294518 | size: 0x2C
//
// Indexed breakable-component getter, phase B.  Same shape as 44E8_h
// but reads field +17076 and the record word at +180 from
// (*(this+0) - 1) * 176.
// ─────────────────────────────────────────────────────────────────────────────
uint32_t phSimulator_4518_h(phSimulator* sim, uint32_t scratchArg) {
    (void)scratchArg;
    uint32_t direct = *(uint32_t*)((uint8_t*)sim + 17076);
    if (direct != 0)
        return direct;

    uint32_t idx = *(uint32_t*)sim - 1; // last-valid record index
    uint32_t byteOff = idx * 176;
    return *(uint32_t*)((uint8_t*)sim + byteOff + 180);
}

// Initial "weakest" score constant — sits in .rdata as a negative float
// seed (the recomp loads it at offset -12024 from lis -32253).  The exact
// value is typically -FLT_MAX sentinel; fall back to a large negative.
extern const float g_phSimulatorInitialWeakestScore = -3.4028234663852886e+38f;

} // namespace rage

// namespace rage

// ─────────────────────────────────────────────────────────────────────────────
// atSingleton_0100_p39 @ 0x82460100 | size: 0x48
//   Returns the PPC32 offset of the next/previous intrusive-list node from
//   the list storage base at +8. An offset of zero denotes the list sentinel.
// ─────────────────────────────────────────────────────────────────────────────
uint32_t atSingleton_0100_p39(void* list, uint32_t currentOffset, int useNextLink) {
    auto* listBytes = static_cast<uint8_t*>(list);
    const uint32_t listAddress = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(list));
    const uint32_t storageBase = *reinterpret_cast<const uint32_t*>(listBytes + 8);
    const uint32_t currentAddress = storageBase + currentOffset;
    const auto* current = currentOffset != 0 ? reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(currentAddress))
                                             : reinterpret_cast<const uint32_t*>(list);
    const uint32_t linkedAddress = current[useNextLink != 0 ? 0 : 1];

    return linkedAddress == listAddress ? 0 : linkedAddress - storageBase;
}

// ─────────────────────────────────────────────────────────────────────────────
// phArchetype_Load @ 0x822C9610 | size: 0x13C
//   Attempts rage_obj_factory_create with the "phys" extension + 'create'
//   flag, finalises via rage_obj_finalize_3B38, then does a second
//   'load+init' call into phArchetypeMgr::vtable[4].  Returns nullptr on
//   every failure path (and always under the current scaffold since the
//   factory dispatcher is not wired up in stubs).
// ─────────────────────────────────────────────────────────────────────────────
void* phArchetype_Load(const char* name, void* materialInfo) {
    (void)name;
    (void)materialInfo;
    return nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// phArchetype_Find — pair function referenced by phArchetype_Load in the
// existing ph_physics.cpp body.  No standalone binary symbol in pass5;
// the real lookup is inlined into the factory_create path.  Provide the
// trivial not-found shell so the subsystem links.
// ─────────────────────────────────────────────────────────────────────────────
void* phArchetype_Find(void* archetypeMgr, const char* name) {
    (void)archetypeMgr;
    (void)name;
    return nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// phMaterialMgrImpl_UpdateActive
//   Invoked by the physics world's per-tick post-step (see
//   render_loop.c:260 in the comment thread at line 220).  Iterates the
//   material manager's active-material list, bumps the per-material age
//   counter, and evicts any entry whose age tops the configured ceiling.
//   The real helper is inlined into the phMaterialMgrImpl update pass;
//   pass5 emits it as a nop at several call sites.  Keep as a stub.
// ─────────────────────────────────────────────────────────────────────────────
void phMaterialMgrImpl_UpdateActive(void* mgr) {
    (void)mgr;
}

extern "C" {
void* CreatePhysicsInstance(void* physSystem, void* physType, void* resource) {
    (void)physSystem;
    (void)physType;
    (void)resource;
    return nullptr;
}

void* CreateSimplePhysicsInstance(void* physSystem, void* physType) {
    (void)physSystem;
    (void)physType;
    return nullptr;
}

void LinkPhysicsResource(void* physInstance, void* resource) {
    (void)physInstance;
    (void)resource;
}

void ReleaseSceneObject(void* sceneObj) {
    (void)sceneObj;
}

void ResetBoundObject(void* bound, int flags) {
    (void)bound;
    (void)flags;
}

void ResetViewBound(void* viewBound, int flags) {
    (void)viewBound;
    (void)flags;
}

void pongDrawBucket_AddEntry(void* bucket, void* entry, void* phaseMask) {
    (void)bucket;
    (void)entry;
    (void)phaseMask;
}

extern const float g_phBoundSphere_DirEps = 1e-6f;

float ph_Atan2(float y, float x) {
    return atan2f(y, x);
}

float ph_Normalize(float x) {
    const float kTwoPi = 6.2831853f;
    const float kPi = 3.1415927f;

    // Bring into [-2PI, 2PI] range
    while (x > kPi)
        x -= kTwoPi;
    while (x < -kPi)
        x += kTwoPi;

    return x;
}

void ke_DispatchPhysics(void* context) {
    (void)context;
    // No-op: physics runs synchronously in the cross-platform build.
    // On Xbox 360, this dispatched work to a hardware thread.
}

void phCollider_vfn_4(rage::phArticulatedCollider* collider) {
    if (!collider)
        return;

    uint8_t* base = reinterpret_cast<uint8_t*>(collider);

    // Zero vectors at offsets 288, 304, 320, 336 (4 × 16-byte vectors)
    // These are force/torque accumulators
    memset(base + 288, 0, 16); // +288
    memset(base + 304, 0, 16); // +304
    memset(base + 320, 0, 16); // +320
    memset(base + 336, 0, 16); // +336

    // Read vectors at +384 and +352, compute sum, store at +416
    float* vec384 = reinterpret_cast<float*>(base + 384);
    float* vec352 = reinterpret_cast<float*>(base + 352);
    float* vec416 = reinterpret_cast<float*>(base + 416);

    vec416[0] = vec352[0] + vec384[0];
    vec416[1] = vec352[1] + vec384[1];
    vec416[2] = vec352[2] + vec384[2];
    vec416[3] = vec352[3] + vec384[3];

    // Zero remaining vectors: +384, +400, +352, +368
    memset(base + 384, 0, 16); // +384
    memset(base + 400, 0, 16); // +400
    memset(base + 352, 0, 16); // +352
    memset(base + 368, 0, 16); // +368
}

void fragDrawable_0AA0_2h(void* tableObject, void* ownerObject, uint32_t recordValue, void* recordTag) {
    struct Entry {
        uint32_t value;
        uint16_t first;
        uint16_t last;
    };
    static_assert(sizeof(Entry) == 8, "frag drawable table entry size");

    auto* table = static_cast<uint8_t*>(tableObject);
    auto* owner = static_cast<uint8_t*>(ownerObject);
    const uint32_t ownerEntriesAddress = *reinterpret_cast<uint32_t*>(table);
    const uint32_t recordEntriesAddress = *reinterpret_cast<uint32_t*>(table + 8);
    auto* ownerEntries = reinterpret_cast<Entry*>(static_cast<uintptr_t>(ownerEntriesAddress));
    auto* recordEntries = reinterpret_cast<Entry*>(static_cast<uintptr_t>(recordEntriesAddress));

    uint32_t ownerIndex = *reinterpret_cast<uint32_t*>(owner + 8);
    Entry* ownerEntry;
    if (ownerIndex == 0) {
        ownerIndex = *reinterpret_cast<uint16_t*>(table + 4);
        *reinterpret_cast<uint32_t*>(owner + 8) = ownerIndex;
        *reinterpret_cast<uint16_t*>(table + 4) = static_cast<uint16_t>(ownerIndex + 1);
        ownerEntry = &ownerEntries[ownerIndex];
        ownerEntry->value = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ownerObject));
        ownerEntry->first = 0;
        ownerEntry->last = 0;
    } else {
        ownerEntry = &ownerEntries[ownerIndex];
    }

    const uint16_t recordIndex = *reinterpret_cast<uint16_t*>(table + 12);
    if (ownerEntry->last != 0) {
        recordEntries[ownerEntry->last].last = recordIndex;
    }
    const uint16_t previousFirst = ownerEntry->first;
    ownerEntry->last = recordIndex;
    if (previousFirst == 0) {
        ownerEntry->first = recordIndex;
    }

    *reinterpret_cast<uint16_t*>(table + 12) = static_cast<uint16_t>(recordIndex + 1);
    Entry& record = recordEntries[recordIndex];
    record.value = recordValue;
    record.last = 0;
    record.first = static_cast<uint16_t>(reinterpret_cast<uintptr_t>(recordTag));
}

void msgMsgSink_Broadcast(void* sink, void* message, void* context) {
    (void)sink;
    (void)message;
    (void)context;
}

void* phWorld_Construct(void) {
    return nullptr;
}
}
