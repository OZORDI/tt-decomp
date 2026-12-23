#include "sg_drawable.hpp"
#include "../rage/data/resource_map.hpp"
#include "../rage/data/xml_field_types.hpp"
#include "../rage/rmcore/rmc_drawable.hpp"

#include <new>

extern "C" void rage_free(void* memory);  // @ 0x820C00C0

/** Binds an XML attribute to a field. @ 0x821A8F58 */
extern "C" void RegisterSerializationField(void* object, const char* name, void* field, const void* type, int flags);

extern void* sgNode_PlaceConstructor(void* node, void* resource);  // @ 0x8212B3B0

/** Constructor for a node in a resource. @ 0x823D8F90 | size: 0xB4 (was lvlTableTop_8F90_p45) */
void* sgRMDrawable_PlaceResource(void* self, const rage::ResourceMap& map) {
    sgRMDrawableLayout* node = static_cast<sgRMDrawableLayout*>(self);
    sgNode_PlaceConstructor(self, const_cast<rage::ResourceMap*>(&map));
    node->m_node.m_pVtable = 0x82071C6C;
    rage::Relocate(node->m_pName, map);
    rage::Relocate(node->m_pDrawable, map);
    if (node->m_pDrawable != 0) {
        new (phGuestPtr(node->m_pDrawable)) rmcDrawable(map);
    }
    return self;
}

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
    RegisterSerializationField(self, "name", &node->m_pName, &g_stringFieldType, 0);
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
