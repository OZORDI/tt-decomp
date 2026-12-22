#include "sg_node.hpp"

extern "C" void rage_free(void* memory);  // @ 0x820C00C0
namespace rage {
void ReleaseSingleton(void* node);  // @ 0x821A9420, rage::xmlNode's destructor
}

/** @ 0x8212B350 | size: 0x5C */
void* sgNode_ScalarDtor(void* self, uint32_t flags) {
    static_cast<sgNodeLayout*>(self)->m_pVtable = 0x8203338C;
    rage::ReleaseSingleton(self);
    if (flags & 1) {
        rage_free(self);
    }
    return self;
}

/** @ 0x8212B330 | size: 0x20 */
bool sgNode_IsType(const void* self, uint32_t typeId) {
    (void)self;
    return typeId == g_sgNode_typeId;
}

/** @ 0x8212B2A0 | size: 0xC */
const char* sgNode_GetClassName(const void* self) {
    (void)self;
    return "sgNode";  // @ 0x8203337C
}
