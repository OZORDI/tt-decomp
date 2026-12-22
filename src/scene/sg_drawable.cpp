#include "sg_drawable.hpp"

extern "C" void rage_free(void* memory);  // @ 0x820C00C0

/** Binds an XML attribute to a field. @ 0x821A8F58 */
extern "C" void RegisterSerializationField(void* object, const char* name, void* field, void* type, int flags);

// Parsers for the two attribute types. The variables are the objects.
extern "C" void* g_resourceFieldType;  // @ 0x825CAF88
extern "C" void* g_matrixFieldType;    // @ 0x825CAFA4

/** @ 0x823D8E30 | size: 0x74 */
void* sgRMDrawable_ScalarDtor(void* self, uint32_t flags) {
    sgRMDrawableLayout* node = static_cast<sgRMDrawableLayout*>(self);
    node->m_node.m_pVtable = 0x82071C6C;
    rage_free(phGuestPtr(node->m_pName));
    return sgNode_ScalarDtor(self, flags);  // inlined in the original
}

/** @ 0x823D8F80 | size: 0xC */
const char* sgRMDrawable_GetXmlName(const void* self) {
    (void)self;
    return "RMCoreNode";  // @ 0x82071C58
}

/** @ 0x823D8D18 | size: 0xC */
const char* sgRMDrawable_GetClassName(const void* self) {
    (void)self;
    return "sgRMDrawable";  // @ 0x82071B5C
}

/** @ 0x823D8DF8 | size: 0x38 */
bool sgRMDrawable_IsType(const void* self, uint32_t typeId) {
    return typeId == g_sgRMDrawable_typeId || sgNode_IsType(self, typeId);
}

/** @ 0x823D8F18 | size: 0x64 */
void sgRMDrawable_RegisterFields(void* self) {
    sgRMDrawableLayout* node = static_cast<sgRMDrawableLayout*>(self);
    RegisterSerializationField(self, "name", &node->m_pName, &g_resourceFieldType, 0);
    RegisterSerializationField(self, "matrix", &node->m_matrix, &g_matrixFieldType, 0);
}

/** Draws the model with the matrix from slot 31. @ 0x823D8EA8 | size: 0x6C */
void sgRMDrawable_Draw(void* self) {
    const sgRMDrawableLayout* node = static_cast<const sgRMDrawableLayout*>(self);
    if (node->m_pDrawable != 0) {
        const uint32_t matrix = phGuestVCall<31, uint32_t>(self);
        phGuestVCall<5, void, uint32_t, int, int, int>(phGuestPtr(node->m_pDrawable), matrix, 0, 0, 0);
    }
}

/** @ 0x823D8CD0 | size: 0x8 */
phMat44* sgRMDrawable_GetMatrix(void* self) {
    return &static_cast<sgRMDrawableLayout*>(self)->m_matrix;
}

/** @ 0x823D8CD8 | size: 0x40 */
void sgRMDrawable_SetMatrix(void* self, const phMat44* matrix) {
    static_cast<sgRMDrawableLayout*>(self)->m_matrix = *matrix;
}
