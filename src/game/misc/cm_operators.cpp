/**
 * cm_operators.cpp — Existing cm operators implementations grouped by owner.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#include "cm_operators.hpp"
#include <stdint.h>
#include <stddef.h>

// Dependencies used by this implementation group.

extern "C" {
float cmOperator_EvalFloat(void* port);

int cmNode_GetDim_stub(void* port);

int cmNode_GetInt(void* port);

bool cmCond_21B0(void* port);

void cmNode_GetVector(void* dest, void* port);

void cmCond_1038_g(void* port, void* dest);

double jumptable_2B80(void* obj);

void hudFlashBase_76F8_g(void* mgr, int a1, void* a2);

extern void* g_sda_6404;

extern uint8_t g_sda_660D;
}

// Match+CopyState via port

/**
 * cmLookup::RegisterPorts @ 0x8226D840 | size: 0x40
 *
 * Retrieves cached result based on mode.
 * Mode 1: Returns byte from offset +16 of object at +28
 * Mode 2: Returns int from offset +4 of object at +28
 * Other: Clears cached result to 0
 */
void cmLookup::RegisterPorts() {
    int32_t portType = m_entries[0].valuePort.m_type; // +0x20

    if (portType == 1) {
        // DIRECT: read byte at offset +16 of data object (cmDataObj dim field)
        uint8_t* pData = (uint8_t*)(uintptr_t)m_entries[0].valuePort.m_pData;
        m_cachedResult = pData[16];
    } else if (portType == 2) {
        // NODE: read m_cachedResult (+4) of upstream cmOperator node
        uint32_t* pNode = (uint32_t*)(uintptr_t)m_entries[0].valuePort.m_pData;
        m_cachedResult = pNode[1]; // upstream->m_cachedResult
    } else {
        m_cachedResult = 0;
    }
}

/**
 * cmLookup::GetDim @ 0x8226D880 | size: 0x9c
 *
 * Evaluates lookup table and returns matching int result (2-entry variant).
 * Compares key value against two threshold entries and returns the first match,
 * or default value if no match.
 */
void cmLookup::GetDim(int* outResult) {
    // Evaluate the key value
    float keyValue = cmOperator_EvalFloat(&m_keyPort); // +0x0C

    // Check each entry (2 entries)
    for (int i = 0; i < 2; i++) {
        float threshold = cmOperator_EvalFloat(&m_entries[i].condPort); // threshold port

        if (keyValue <= threshold) {
            // Found match - evaluate and return this entry's result
            *outResult = cmNode_GetDim_stub(&m_entries[i].valuePort);
            return;
        }
    }

    // No match - return default value (2-entry: default port overlaps entries[2])
    cmPort* defaultPort = (cmPort*)&m_entries[2];
    *outResult = cmNode_GetDim_stub(defaultPort);
}

/**
 * cmLookup::GetFloat @ 0x8226D920 | size: 0x9c
 *
 * Evaluates lookup table and returns matching float result (2-entry variant).
 */
void cmLookup::GetFloat(float* outResult) {
    float keyValue = cmOperator_EvalFloat(&m_keyPort);

    for (int i = 0; i < 2; i++) {
        float threshold = cmOperator_EvalFloat(&m_entries[i].condPort);

        if (keyValue <= threshold) {
            *outResult = cmOperator_EvalFloat(&m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&m_entries[2];
    *outResult = cmOperator_EvalFloat(defaultPort);
}

/**
 * cmLookup::GetBool @ 0x8226DA78 | size: 0x9c
 *
 * Evaluates lookup table and returns matching bool result (2-entry variant).
 */
void cmLookup::GetBool(bool* outResult) {
    float keyValue = cmOperator_EvalFloat(&m_keyPort);

    for (int i = 0; i < 2; i++) {
        float threshold = cmOperator_EvalFloat(&m_entries[i].condPort);

        if (keyValue <= threshold) {
            *outResult = cmCond_21B0(&m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&m_entries[2];
    *outResult = cmCond_21B0(defaultPort);
}

/**
 * cmLookup::GetVector @ 0x8226D9C0 | size: 0xb4
 *
 * Evaluates lookup table and returns matching vector result (2-entry variant).
 * Uses VMX128 vector operations for 16-byte data.
 */
void cmLookup::GetVector(void* outVector) {
    float keyValue = cmOperator_EvalFloat(&m_keyPort);

    for (int i = 0; i < 2; i++) {
        float threshold = cmOperator_EvalFloat(&m_entries[i].condPort);

        if (keyValue <= threshold) {
            cmNode_GetVector(outVector, &m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&m_entries[2];
    cmNode_GetVector(outVector, defaultPort);
}

/**
 * cmLookup::GetDimValue @ 0x8226DB18 | size: 0x9c
 *
 * Scalar destructor - evaluates lookup table and returns matching int result (2-entry variant).
 * Similar to GetDim but uses cmNode_GetInt instead of cmNode_GetDim_stub.
 */
void cmLookup::GetDimValue(int* outResult) {
    float keyValue = cmOperator_EvalFloat(&m_keyPort);

    for (int i = 0; i < 2; i++) {
        float threshold = cmOperator_EvalFloat(&m_entries[i].condPort);

        if (keyValue <= threshold) {
            *outResult = cmNode_GetInt(&m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&m_entries[2];
    *outResult = cmNode_GetInt(defaultPort);
}

/**
 * cmLookup::CopyState @ 0x82270D10 | size: 0x3c
 *
 * Evaluates all 8 condition entries sequentially.
 * Used for batch evaluation of multiple conditions.
 */
void cmLookup::CopyState(void* dest) {
    // Iterate all ports starting at m_keyPort (+0x0C), 8 ports x 8 bytes each
    cmPort* port = &m_keyPort;

    for (int i = 0; i < 8; i++) {
        cmCond_1038_g(port, dest);
        port++;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// cmLookup 3-entry variants (check 3 thresholds instead of 2)
// ─────────────────────────────────────────────────────────────────────────────

/**
 * cmLookup_GetDim_DBB8_1 @ 0x8226DBB8 | size: 0x9c
 *
 * 3-entry variant: Returns matching int result from 3-entry lookup table.
 */
void cmLookup_GetDim_3entry(void* self, int* outResult) {
    cmLookup* node = (cmLookup*)self;
    float keyValue = cmOperator_EvalFloat(&node->m_keyPort);

    for (int i = 0; i < 3; i++) {
        float threshold = cmOperator_EvalFloat(&node->m_entries[i].condPort);

        if (keyValue <= threshold) {
            *outResult = cmNode_GetDim_stub(&node->m_entries[i].valuePort);
            return;
        }
    }

    // Default port at +0x44 for 3-entry table
    cmPort* defaultPort = &node->m_defaultPort;
    *outResult = cmNode_GetDim_stub(defaultPort);
}

/**
 * cmLookup_GetFloat_DC58_1 @ 0x8226DC58 | size: 0x9c
 *
 * 3-entry variant: Returns matching float result from 3-entry lookup table.
 */
void cmLookup_GetFloat_3entry(void* self, float* outResult) {
    cmLookup* node = (cmLookup*)self;
    float keyValue = cmOperator_EvalFloat(&node->m_keyPort);

    for (int i = 0; i < 3; i++) {
        float threshold = cmOperator_EvalFloat(&node->m_entries[i].condPort);

        if (keyValue <= threshold) {
            *outResult = cmOperator_EvalFloat(&node->m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = &node->m_defaultPort;
    *outResult = cmOperator_EvalFloat(defaultPort);
}

/**
 * cmLookup_GetBool_DDB0_1 @ 0x8226DDB0 | size: 0x9c
 *
 * 3-entry variant: Returns matching bool result from 3-entry lookup table.
 */
void cmLookup_GetBool_3entry(void* self, bool* outResult) {
    cmLookup* node = (cmLookup*)self;
    float keyValue = cmOperator_EvalFloat(&node->m_keyPort);

    for (int i = 0; i < 3; i++) {
        float threshold = cmOperator_EvalFloat(&node->m_entries[i].condPort);

        if (keyValue <= threshold) {
            *outResult = cmCond_21B0(&node->m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = &node->m_defaultPort;
    *outResult = cmCond_21B0(defaultPort);
}

// ── cmOperatorCtor float evaluator ───────────────────────────────────────────

/**
 * cmOperatorCtor_6690 @ 0x82186690 | size: 0x68
 *
 * Evaluates a float value from the object at offset +4.
 * Returns 1 if the object is valid and has a non-zero first byte,
 * storing the evaluated float into outResult. Returns 0 otherwise.
 */
// cmOperatorCtor_6690 @ 0x82186690
int cmOperatorCtor_EvalFloat(void* self, float* outResult) {
    // self is a cmPort-like struct: {vtable/ptr, pObj}
    uint32_t* fields = (uint32_t*)self;
    void* obj = (void*)(uintptr_t)fields[1]; // +4: pointer to evaluatable object
    if (obj != nullptr) {
        uint8_t flag = *(uint8_t*)obj;
        if (flag != 0) {
            *outResult = (float)jumptable_2B80(obj);
            return 1;
        }
    }
    return 0;
}

// ── Singleton manager vtable dispatch helpers ────────────────────────────────

/**
 * cmOperatorCtor_C220_2hr @ 0x822EC220 | size: 0x74
 *
 * Calls vtable slot 2 (Register) on the global singleton manager with
 * the given object. If the global flag is set, also calls vtable slot 13
 * (SetEnabled) with args (1, 1) on the result.
 *
 * @param obj  Object to register with the singleton manager
 * @return     Pointer returned by the Register call
 */
// cmOperatorCtor_C220_2hr @ 0x822EC220
void* cmOperatorCtor_SingletonRegister(void* obj) {
    void** mgr = (void**)g_sda_6404;

    // mgr->Register(obj) via vtable slot 2
    void** mgrVtbl = *(void***)mgr;
    typedef void* (*VFn_Register)(void* self, void* obj);
    void* result = ((VFn_Register)mgrVtbl[2])(mgr, obj);

    if (g_sda_660D != 0) {
        // result->SetEnabled(1, 1) via vtable slot 13
        void** resVtbl = *(void***)result;
        typedef void (*VFn_SetEnabled)(void* self, int a1, int a2);
        ((VFn_SetEnabled)resVtbl[13])(result, 1, 1);
    }

    return result;
}

/**
 * cmOperatorCtor_C298_2h @ 0x822EC298 | size: 0x20
 *
 * Passes the given object (or the global singleton if null) plus
 * zero-initialized args to hudFlashBase_76F8_g.
 */
// cmOperatorCtor_C298_2h @ 0x822EC298
void cmOperatorCtor_HudFlashDispatch(void* obj) {
    if (obj == nullptr) {
        obj = g_sda_6404;
    }
    hudFlashBase_76F8_g(obj, 0, nullptr);
}

/**
 * cmOperatorCtor_C3F0_2h @ 0x822EC3F0 | size: 0x28
 *
 * Loads the global singleton manager and tail-calls vtable slot 10
 * with the original args shuffled (r3→r4, r4→r5, mgr→r3).
 */
// cmOperatorCtor_C3F0_2h @ 0x822EC3F0
void cmOperatorCtor_SingletonDispatchSlot10(void* a1, void* a2) {
    void** mgr = (void**)g_sda_6404;
    // mgr->Dispatch(a1, a2, 1) via vtable slot 10
    void** mgrVtbl = *(void***)mgr;
    typedef void (*VFn_Dispatch)(void* self, void* a1, void* a2, int a3);
    ((VFn_Dispatch)mgrVtbl[10])(mgr, a1, a2, 1);
}
