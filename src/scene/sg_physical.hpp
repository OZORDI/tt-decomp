#pragma once
/**
 * sg_physical.hpp — sgPhysicalObject, an sgRMDrawable whose position comes from
 * a physics instance. It has a second base at +0x60, the renderable that goes
 * into the draw buckets.
 */

#include "sg_drawable.hpp"

struct sgPhysicalObjectLayout {
    sgRMDrawableLayout m_base;              // +0x00
    uint8_t            m_unk58[8];          // +0x58
    uint32_t           m_pRenderableVtable; // +0x60
    float              m_unk64;             // +0x64  float result of the visibility test
    uint32_t           m_unk68;             // +0x68  byte result of the visibility test
    uint8_t            m_unk6C[4];          // +0x6C
    uint8_t            m_unk70;             // +0x70  0: slot 1 of the renderable runs even when not visible
    uint8_t            m_unk71;
    uint8_t            m_unk72;             // +0x72  selects how the instance is created
    uint8_t            m_unk73;
    uint32_t           m_unk74;             // +0x74  what the instance is created from
    uint32_t           m_unk78;             // +0x78  second word of that, if m_unk72 is set
    uint32_t           m_pInstance;         // +0x7C
};
PH_CHECK_OFFSET(sgPhysicalObjectLayout, m_pRenderableVtable, 0x60);
PH_CHECK_OFFSET(sgPhysicalObjectLayout, m_pInstance, 0x7C);

void sgPhysicalObject_Draw(void* self);               // slot 29
void sgPhysicalObject_CallInstanceSlot5(void* self);  // slot 33
void sgPhysicalObject_CreateInstance(void* self);     // slot 39
