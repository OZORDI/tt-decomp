/**
 * rage_cm_types.hpp — shared types of the rage::cm* operator graph.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * An operator (cmOperator) computes one typed value from its input ports. A port either refers to a stored value or
 * to another operator, so operators form a graph that the camera and animation machines evaluate on demand.
 *
 * Offsets in comments are those of the original 32-bit objects. The native objects use host pointers, so they are
 * larger; nothing here may be overlaid on raw guest memory.
 *
 * The dimension codes were checked against the cmNaryOperator::Evaluate error strings and the jump tables at
 * 0x82275324 and 0x822753C0.
 */
#pragma once

#include <cstdint>

namespace rage {

class cmOperator;

// ── Values ───────────────────────────────────────────────────────────────────────────────────────────────────────────

// Four-lane vector. Operators only give meaning to x, y and z; what w holds differs between them.
struct alignas(16) cmVec4 {
    float x;
    float y;
    float z;
    float w;
};

inline cmVec4 operator+(const cmVec4& a, const cmVec4& b) { return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w}; }
inline cmVec4 operator-(const cmVec4& a, const cmVec4& b) { return {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w}; }
inline cmVec4 operator*(const cmVec4& v, float s) { return {v.x * s, v.y * s, v.z * s, v.w * s}; }
/** The console's vector unit (vmsum3fp) rounds the sum of the three products once, so ours adds them in double precision. */
inline float cmDot3(const cmVec4& a, const cmVec4& b) {
    return static_cast<float>(static_cast<double>(a.x) * b.x + static_cast<double>(a.y) * b.y +
                              static_cast<double>(a.z) * b.z);
}

// Row-vector 3x4 matrix, as passed to cmOperator::TransformState.
struct cmMatrix34 {
    cmVec4 m_aRows[4];  // x, y and z axes, then the translation

    // Both leave w of the axes as it is.
    void Identity() {
        Identity3x3();
        m_aRows[3] = {};
    }
    void Identity3x3() {
        m_aRows[0].x = 1.0f;
        m_aRows[0].y = 0.0f;
        m_aRows[0].z = 0.0f;
        m_aRows[1].x = 0.0f;
        m_aRows[1].y = 1.0f;
        m_aRows[1].z = 0.0f;
        m_aRows[2].x = 0.0f;
        m_aRows[2].y = 0.0f;
        m_aRows[2].z = 1.0f;
    }
};

// Type of a value. Each code has its own getter slot in the cmOperator vtable.
enum cmDimType : int32_t {
    CM_DIM_NONE    = 0,
    CM_DIM_INT     = 1,  // slot 5
    CM_DIM_FLOAT   = 2,  // slot 4
    CM_DIM_BOOL    = 3,  // slot 3
    CM_DIM_VECTOR  = 4,  // slot 2
    CM_DIM_POINTER = 5,  // slot 1
};

struct cmNodePort;

/**
 * cmValue — a stored value and its type. The original allocates 32 bytes, 16-byte aligned, for each.
 */
struct cmValue {
    union {
        cmVec4  m_vector;
        int32_t m_int;
        float   m_float;
        bool    m_bool;
        void*   m_pointer;
    };                    // +0x00
    uint8_t m_dim;        // +0x10  cmDimType
    uint8_t m_keepValue;  // +0x11  bit 0: Reset() leaves the value alone

    explicit cmValue(cmDimType dim = CM_DIM_NONE) : m_dim(static_cast<uint8_t>(dim)), m_keepValue(0) { Reset(); }

    void Reset();
    void SetFromPort(const cmNodePort& port);
};

/** A value whose type is only known at run time. It is set to zero before it gets the type, so as an integer. */
inline cmValue* cmNewValue(int32_t type) {
    cmValue* const pValue = new cmValue;
    pValue->m_dim = static_cast<uint8_t>(type);
    return pValue;
}

// ── Ports ────────────────────────────────────────────────────────────────────────────────────────────────────────────

enum cmPortType : int32_t {
    CM_PORT_NONE     = 0,  // unconnected: reads as zero, false or null
    CM_PORT_VALUE    = 1,  // m_pValue
    CM_PORT_OPERATOR = 2,  // m_pOperator
};

/**
 * cmNodePort — one operator input. Getters read the stored value or evaluate the upstream operator. They do not
 * convert: the caller has to ask for the type that GetDim() reports.
 */
struct cmNodePort {
    union {
        const cmValue* m_pValue;
        cmOperator*    m_pOperator;
    };                  // +0x00
    cmPortType m_type;  // +0x04

    cmNodePort() : m_pValue(nullptr), m_type(CM_PORT_NONE) {}
    explicit cmNodePort(const cmValue* pValue) : m_pValue(pValue), m_type(CM_PORT_VALUE) {}
    explicit cmNodePort(cmOperator* pOperator) : m_pOperator(pOperator), m_type(CM_PORT_OPERATOR) {}

    cmVec4  GetVector() const;
    float   GetFloat() const;
    int32_t GetInt() const;
    bool    GetBool() const;
    void*   GetPointer() const;
    int32_t GetDim() const;
};

// ── Port signatures ──────────────────────────────────────────────────────────────────────────────────────────────────

/**
 * cmPortSignature — one combination of input types an operator accepts, and the type it then outputs.
 * Trailing inputs that the operator does not have are CM_DIM_NONE.
 */
struct cmPortSignature {
    uint8_t m_aInputs[3];
    uint8_t m_output;
};

// ── Frame time ───────────────────────────────────────────────────────────────────────────────────────────────────────

extern "C" float g_cm_frameTime;          // @ 0x825CAEC0  1/60 in the image
extern float g_cm_timeScale;          // @ 0x825C4958  1.0 in the image
extern "C" float g_cm_unwarpedFrameTime;  // @ 0x825CAF0C  1/60 in the image; used by timers that ignore the time scale

// Time by which stateful operators advance on each update.
inline float cmGetTimeStep() { return g_cm_frameTime * g_cm_timeScale; }

// ── Scalar helpers ───────────────────────────────────────────────────────────────────────────────────────────────────

// Limits to [0, 1]; NaN becomes 0. Inlined in the original.
inline float cmSaturate(float t) { return t >= 0.0f ? (t >= 1.0f ? 1.0f : t) : 0.0f; }

float cmEaseIn(float t);     // @ 0x820CB6F0  1 - cos(t * pi/2)
float cmEaseInOut(float t);  // @ 0x820CB768  (1 - cos(t * pi)) / 2

// ── Vector helpers ───────────────────────────────────────────────────────────────────────────────────────────────────

float  cmLength(const cmVec4& v);
cmVec4 cmNormalize(const cmVec4& v);
float  cmAngleBetween(const cmVec4& a, const cmVec4& b);  // @ 0x8223ABE0  unsigned; 0 if either has no length

}  // namespace rage

extern "C" const rage::cmMatrix34 g_identityMatrix;  // @ 0x825CB800  w is 0 in all rows
