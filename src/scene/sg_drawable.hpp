#pragma once
/** sg_drawable.hpp — sgRMDrawable, a node that draws one model. Vtable 0x82071C6C. */

#include "../physics/ph_bound_layout.hpp"
#include "sg_node.hpp"

struct sgRMDrawableLayout {
    sgNodeLayout m_node;       // +0x00
    phMat44      m_matrix;     // +0x10  XML "matrix"
    uint32_t     m_pName;      // +0x50  XML "name", owned
    uint32_t     m_pDrawable;  // +0x54  may be null
};
PH_CHECK_OFFSET(sgRMDrawableLayout, m_matrix, 0x10);
PH_CHECK_OFFSET(sgRMDrawableLayout, m_pDrawable, 0x54);

namespace rage { struct ResourceMap; }

void*       sgRMDrawable_PlaceResource(void* self, const rage::ResourceMap& map);
void*       sgRMDrawable_ScalarDtor(void* self, uint32_t flags);        // slot 0
const char* sgRMDrawable_GetXmlName(const void* self);                  // slot 19
bool        sgRMDrawable_IsType(const void* self, uint32_t typeId);     // slot 20
void        sgRMDrawable_RegisterFields(void* self);                    // slot 21
const char* sgRMDrawable_GetClassName(const void* self);                // slot 22
void        sgRMDrawable_Draw(void* self);                              // slot 29
phMat44*    sgRMDrawable_GetMatrix(void* self);                         // slot 31
void        sgRMDrawable_SetMatrix(void* self, const phMat44* matrix);  // slot 32
