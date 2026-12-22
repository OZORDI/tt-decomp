#pragma once
/**
 * sg_node.hpp — sgNode, the base of all scene graph nodes. Vtable 0x8203338C.
 *
 * Nodes are guest objects: pointers are 32-bit guest addresses and the
 * methods are free functions that take the node first. sgNode derives from
 * rage::xmlNode, whose three links are the only data.
 *
 * Virtual slots that the scene code calls:
 *   19 class name as written in XML   20 is-a test       22 class name
 *   23 Initialize   24 Terminate      25 Reset           26 Restart
 *   27 Update       28 PostUpdate     29 Draw            30 DrawDebug
 *   31 get matrix   32 set matrix
 */

#include <stdint.h>

struct sgNodeLayout {
    uint32_t m_pVtable;       // +0x00
    uint32_t m_pParent;       // +0x04
    uint32_t m_pNextSibling;  // +0x08
    uint32_t m_pFirstChild;   // +0x0C
};
static_assert(sizeof(sgNodeLayout) == 0x10, "sgNodeLayout");

void*       sgNode_ScalarDtor(void* self, uint32_t flags);      // slot 0
bool        sgNode_IsType(const void* self, uint32_t typeId);   // slot 20
const char* sgNode_GetClassName(const void* self);              // slot 22

/** Type ids. In the image each variable holds its own address. */
extern "C" uint32_t g_sgNode_typeId;        // @ 0x825C93D0
extern "C" uint32_t g_sgRMDrawable_typeId;  // @ 0x825C2D78
