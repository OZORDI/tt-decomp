#pragma once
/**
 * sg_physical.hpp — sgPhysicalObject, an sgRMDrawable whose position comes from
 * a physics instance. It has a second base at +0x60, the renderable that goes
 * into the draw buckets. The base of the ball, the table and the parts of a level.
 */

#include "sg_drawable.hpp"

class phDemoObject;
namespace rage { struct ResourceMap; }

/** [vtables @ 0x8204F35C, 0x8204F408 (+0x60)] */
struct sgPhysicalObjectLayout {
    sgRMDrawableLayout m_base;              // +0x00
    uint8_t            m_unk58[8];          // +0x58
    uint32_t           m_pRenderableVtable; // +0x60
    float              m_sortKey;           // +0x64  float result of the visibility test
    uint32_t           m_unk68;             // +0x68  byte result of the visibility test
    int32_t            m_lightGroup;        // +0x6C  -1 = the default lights
    uint8_t            m_isFixed;           // +0x70  XML "Fixed": nothing moves it
    uint8_t            m_isVisible;         // +0x71
    uint8_t            m_hasOwnArchetype;   // +0x72  the instance comes with its archetype
    uint8_t            m_unk73;
    uint32_t           m_pInstance;         // +0x74  phInst
    uint32_t           m_pArchetype;        // +0x78  phArchetype
    uint32_t           m_pObject;           // +0x7C  phDemoObject
};
PH_CHECK_OFFSET(sgPhysicalObjectLayout, m_pRenderableVtable, 0x60);
PH_CHECK_OFFSET(sgPhysicalObjectLayout, m_pObject, 0x7C);

void* sgPhysicalObject_Construct(void* self);
void* sgPhysicalObject_PlaceResource(void* self, const rage::ResourceMap& map);
void  sgPhysicalObject_Destruct(void* self);

const char* sgPhysicalObject_GetTypeName(const void* self);               // slots 19 and 22
bool        sgPhysicalObject_IsType(const void* self, uint32_t typeId);   // slot 20
void        sgPhysicalObject_RegisterFields(void* self);                  // slot 21
void        sgPhysicalObject_Initialize(void* self);                      // slot 23
void        sgPhysicalObject_Reset(void* self);                           // slot 25
void        sgPhysicalObject_Restart(void* self);                         // slot 26
void        sgPhysicalObject_Draw(void* self);                            // slot 29
phMat44*    sgPhysicalObject_GetMatrix(void* self);                       // slot 31
void        sgPhysicalObject_SetMatrix(void* self, const phMat44* matrix);  // slot 32
void        sgPhysicalObject_DrawShadow(void* self, bool useThirdLod, float scale);  // slot 33
void        sgPhysicalObject_SetVisible(void* self, bool isVisible);      // slot 35
void        sgPhysicalObject_CreateInstance(void* self);                  // slot 36
void*       sgPhysicalObject_NewInstance(void* self);                     // slot 37
void        sgPhysicalObject_CreateFixedObject(void* self);               // slot 39
void        sgPhysicalObject_CreateObject(void* self);                    // slot 40

// Slots of the renderable at +0x60.
void sgPhysicalObject_DrawBucket(void* renderable, int bucket);           // slot 0
void sgPhysicalObject_StoreFrameMatrix(void* renderable);                 // slot 1

/** Puts the object into the physics level, and its archetype into the list of all of them. */
void sgPhysicalObject_AddToLevel(void* self);
/** Takes both out again. */
void sgPhysicalObject_RemoveFromLevel(void* self);
