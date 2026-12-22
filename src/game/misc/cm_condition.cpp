/**
 * cm_condition.cpp — Existing cm operators implementations grouped by owner.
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

void cmNode_GetVector(void* dest, void* port);

bool cmCond_21B0(void* condPort);

void cmCond_1038_g(void* condPort, void* dest);
}

extern "C" {
bool cmCond_21B0(void* condPort) {
    cmPort* port = (cmPort*)condPort;

    if (port->m_type == 1) {
        // DIRECT: read bool byte at offset 0 of the data object
        void* pData = (void*)(uintptr_t)port->m_pData;
        return *(uint8_t*)pData != 0;
    } else if (port->m_type == 2) {
        // NODE: call upstream node->GetBool via vtable slot 3
        void* pNode = (void*)(uintptr_t)port->m_pData;
        void** vtbl = *(void***)pNode;
        typedef void (*VFn_GetBool)(void* self, uint8_t* out);
        uint8_t tmp;
        ((VFn_GetBool)vtbl[3])(pNode, &tmp);
        return tmp != 0;
    }

    return false;
}

void cmCond_1038_g(void* condPort, void* dest) {
    cmPort* port = (cmPort*)condPort;

    if (port->m_type != 2)
        return;

    void* pNode = (void*)(uintptr_t)port->m_pData;

    // dest->Match(pNode) via vtable slot 3
    void** destVtbl = *(void***)dest;
    typedef bool (*VFn_Match)(void* self, void* node);
    bool matched = ((VFn_Match)destVtbl[3])(dest, pNode);

    if (!matched)
        return;

    // pNode->CopyState(dest) via vtable slot 18
    void** nodeVtbl = *(void***)pNode;
    typedef void (*VFn_CopyState)(void* self, void* dest);
    ((VFn_CopyState)nodeVtbl[18])(pNode, dest);
}
}

// ─────────────────────────────────────────────────────────────────────────────
// cmCond — 2-condition vtable (vtable @ 0x820557FC)
//   entries[0..1] at offsets +12..+43, default at +44
// ─────────────────────────────────────────────────────────────────────────────

/**
 * cmCond_vfn_16 @ 0x8226CC98 | size: 0x40
 *
 * RegisterPorts — reads the connected port at +20 to determine
 * the output dimension type (m_outputType at +4).
 */
void cmCond_RegisterPorts_2cond(void* self) {
    cmCond* node = (cmCond*)self;
    cmPort* valuePort = &node->m_entries[0].valuePort;

    if (valuePort->m_type == 1) {
        // DIRECT: read dim from cmDataObj at +16
        uint8_t* pData = (uint8_t*)(uintptr_t)valuePort->m_pData;
        node->m_outputType = (uint32_t)pData[16];
    } else if (valuePort->m_type == 2) {
        // NODE: read m_outputType at +4 of upstream node
        uint32_t* pNode = (uint32_t*)(uintptr_t)valuePort->m_pData;
        node->m_outputType = pNode[1];
    } else {
        node->m_outputType = 0;
    }
}

/**
 * cmCond_vfn_5 @ 0x8226CCD8 | size: 0x70
 *
 * GetDim — evaluates 2-cond node, returns int dimension from matching port.
 */
void cmCond_GetDim_2cond(void* self, int32_t* out) {
    cmCond* node = (cmCond*)self;

    for (int i = 0; i < 2; i++) {
        if (cmCond_21B0(&node->m_entries[i].condPort)) {
            *out = cmNode_GetDim_stub(&node->m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&node->m_entries[2];
    *out = cmNode_GetDim_stub(defaultPort);
}

/**
 * cmCond_vfn_4 @ 0x8226CD48 | size: 0x70
 *
 * GetFloat — evaluates 2-cond node, returns float from matching port.
 */
void cmCond_GetFloat_2cond(void* self, float* out) {
    cmCond* node = (cmCond*)self;

    for (int i = 0; i < 2; i++) {
        if (cmCond_21B0(&node->m_entries[i].condPort)) {
            *out = cmOperator_EvalFloat(&node->m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&node->m_entries[2];
    *out = cmOperator_EvalFloat(defaultPort);
}

/**
 * cmCond_vfn_3 @ 0x8226CDB8 | size: 0x70
 *
 * GetBool — evaluates 2-cond node, returns bool from matching port.
 */
void cmCond_GetBool_2cond(void* self, uint8_t* out) {
    cmCond* node = (cmCond*)self;

    for (int i = 0; i < 2; i++) {
        if (cmCond_21B0(&node->m_entries[i].condPort)) {
            *out = (uint8_t)cmCond_21B0(&node->m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&node->m_entries[2];
    *out = (uint8_t)cmCond_21B0(defaultPort);
}

/**
 * cmCond_vfn_2 @ 0x8226CE28 | size: 0x88
 *
 * GetVector — evaluates 2-cond node, returns vec4 from matching port.
 */
void cmCond_GetVector_2cond(void* self, void* out) {
    cmCond* node = (cmCond*)self;

    for (int i = 0; i < 2; i++) {
        if (cmCond_21B0(&node->m_entries[i].condPort)) {
            cmNode_GetVector(out, &node->m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&node->m_entries[2];
    cmNode_GetVector(out, defaultPort);
}

/**
 * cmCond_vfn_1 @ 0x8226CEB0 | size: 0x70
 *
 * GetInt32 — evaluates 2-cond node, returns int32 from matching port.
 */
void cmCond_GetInt32_2cond(void* self, int32_t* out) {
    cmCond* node = (cmCond*)self;

    for (int i = 0; i < 2; i++) {
        if (cmCond_21B0(&node->m_entries[i].condPort)) {
            *out = cmNode_GetInt(&node->m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&node->m_entries[2];
    *out = cmNode_GetInt(defaultPort);
}

/**
 * cmCond_vfn_18 @ 0x82270C10 | size: 0x3c
 *
 * CopyState — iterates all 5 ports (2 cond + 2 value + 1 default)
 * starting at +12, stepping by 8 bytes, calling cmCond_1038_g on each.
 */
void cmCond_CopyState_2cond(void* self, void* dest) {
    cmCond* node = (cmCond*)self;
    // 2-cond: 5 ports = 2 cond + 2 value + 1 default, each 8 bytes
    cmPort* port = (cmPort*)&node->m_entries[0];

    for (int i = 0; i < 5; i++) {
        cmCond_1038_g(&port[i], dest);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// cmCond — 3-condition vtable (vtable @ 0x82055854)
//   entries[0..2] at offsets +12..+59, default at +60
// ─────────────────────────────────────────────────────────────────────────────

/**
 * cmCond_vfn_5_CF20_1 @ 0x8226CF20 | size: 0x70
 *
 * GetDim — 3-cond variant.
 */
void cmCond_GetDim_3cond(void* self, int32_t* out) {
    cmCond* node = (cmCond*)self;

    for (int i = 0; i < 3; i++) {
        if (cmCond_21B0(&node->m_entries[i].condPort)) {
            *out = cmNode_GetDim_stub(&node->m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&node->m_entries[3];
    *out = cmNode_GetDim_stub(defaultPort);
}

/**
 * cmCond_vfn_4_CF90_1 @ 0x8226CF90 | size: 0x70
 *
 * GetFloat — 3-cond variant.
 */
void cmCond_GetFloat_3cond(void* self, float* out) {
    cmCond* node = (cmCond*)self;

    for (int i = 0; i < 3; i++) {
        if (cmCond_21B0(&node->m_entries[i].condPort)) {
            *out = cmOperator_EvalFloat(&node->m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&node->m_entries[3];
    *out = cmOperator_EvalFloat(defaultPort);
}

/**
 * cmCond_vfn_3_D000_1 @ 0x8226D000 | size: 0x70
 *
 * GetBool — 3-cond variant.
 */
void cmCond_GetBool_3cond(void* self, uint8_t* out) {
    cmCond* node = (cmCond*)self;

    for (int i = 0; i < 3; i++) {
        if (cmCond_21B0(&node->m_entries[i].condPort)) {
            *out = (uint8_t)cmCond_21B0(&node->m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&node->m_entries[3];
    *out = (uint8_t)cmCond_21B0(defaultPort);
}

/**
 * cmCond_vfn_2_D070_1 @ 0x8226D070 | size: 0x88
 *
 * GetVector — 3-cond variant.
 */
void cmCond_GetVector_3cond(void* self, void* out) {
    cmCond* node = (cmCond*)self;

    for (int i = 0; i < 3; i++) {
        if (cmCond_21B0(&node->m_entries[i].condPort)) {
            cmNode_GetVector(out, &node->m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&node->m_entries[3];
    cmNode_GetVector(out, defaultPort);
}

/**
 * cmCond_vfn_1_D0F8_1 @ 0x8226D0F8 | size: 0x70
 *
 * GetInt32 — 3-cond variant.
 */
void cmCond_GetInt32_3cond(void* self, int32_t* out) {
    cmCond* node = (cmCond*)self;

    for (int i = 0; i < 3; i++) {
        if (cmCond_21B0(&node->m_entries[i].condPort)) {
            *out = cmNode_GetInt(&node->m_entries[i].valuePort);
            return;
        }
    }

    cmPort* defaultPort = (cmPort*)&node->m_entries[3];
    *out = cmNode_GetInt(defaultPort);
}

/**
 * cmCond_vfn_18_0C50_1 @ 0x82270C50 | size: 0x3c
 *
 * CopyState — 3-cond variant, iterates 7 ports.
 */
void cmCond_CopyState_3cond(void* self, void* dest) {
    cmCond* node = (cmCond*)self;
    // 3-cond: 7 ports = 3 cond + 3 value + 1 default, each 8 bytes
    cmPort* port = (cmPort*)&node->m_entries[0];

    for (int i = 0; i < 7; i++) {
        cmCond_1038_g(&port[i], dest);
    }
}
