/**
 * frag_events.cpp — parameters for the events of breakable objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "frag_events.hpp"

#include "ph_field_access.hpp"
#include "ph_heap.hpp"

uint32_t g_continuousEventParameters[5] = {};  // @ 0x82619B80
int32_t g_matrixEventParameter = 0;  // @ 0x825F33C8

int32_t g_positionEventParameter = 0;   // @ 0x825EB2A8
int32_t g_childEventParameter = 0;      // @ 0x825EB2B0
int32_t g_instEventParameter = 0;       // @ 0x825EB2DC
int32_t g_otherInstEventParameter = 0;  // @ 0x825EB2E0

int32_t g_hitVelocityEventParameter = 0;      // @ 0x825EB2A4
int32_t g_hitDamageEventParameter = 0;        // @ 0x825EB2AC
int32_t g_hitElementEventParameter = 0;       // @ 0x825EB2B4
int32_t g_hitInstEventParameter = 0;          // @ 0x825EB2B8
int32_t g_hitNormalEventParameter = 0;        // @ 0x825EB2BC
int32_t g_hitPositionEventParameter = 0;      // @ 0x825EB2C0
int32_t g_hitHealthEventParameter = 0;        // @ 0x825EB2C4
int32_t g_hitPartEventParameter = 0;          // @ 0x825EB2C8
int32_t g_hitOtherInstEventParameter = 0;     // @ 0x825EB2CC
int32_t g_hitOtherElementEventParameter = 0;  // @ 0x825EB2D0
int32_t g_hitSpeedEventParameter = 0;         // @ 0x825EB2D4
int32_t g_hitOldHealthEventParameter = 0;     // @ 0x825EB2D8
int32_t g_hitOtherPartEventParameter = 0;     // @ 0x825EB2E4

namespace rage {

namespace {

/** rage::atAny::Holder<Value>; a vector is at +0x10. */
template <class Value> struct Holder {
    uint32_t m_pVtable;  // +0x00
    Value    m_value;    // +0x04
};
template <> struct Holder<phVec4> {
    uint32_t m_pVtable;    // +0x00
    uint32_t m_paddingAfterVtable[3];  // +0x04
    phVec4   m_value;      // +0x10
};

template <uint32_t VTABLE, class Value> inline void Assign(uint32_t* any, const Value& value) {
    if (*any != 0) {
        phGuestPtr<Holder<Value>>(*any)->m_value = value;
        return;
    }
    Holder<Value>* holder = phGuestPtr<Holder<Value>>(phHeap_Allocate(sizeof(Holder<Value>)));
    if (holder != nullptr) {
        holder->m_pVtable = VTABLE;
        holder->m_value = value;
    }
    const uint32_t old = *any;
    *any = AddressOf(holder);
    if (old != 0) {
        phGuestVCall<0>(phGuestPtr(old), 1);
    }
}

}  // namespace

/** phAny_SetVector @ 0x82121710 | size: 0xCC */
void phAny_SetVector(uint32_t* any, const phVec4* value) {
    Assign<0x82032E34>(any, *value);
}

/** phAny_SetFloat @ 0x821217E0 | size: 0xC4 */
void phAny_SetFloat(uint32_t* any, const float* value) {
    Assign<0x82032E48>(any, *value);
}

/** phAny_SetFragInst @ 0x821218A8 | size: 0xC4 */
void phAny_SetFragInst(uint32_t* any, const uint32_t* value) {
    Assign<0x82032E5C>(any, *value);
}

/** phAny_SetInt @ 0x82121970 | size: 0xC4 */
void phAny_SetInt(uint32_t* any, const int32_t* value) {
    Assign<0x82032E70>(any, *value);
}

/** phAny_SetInst @ 0x82121A38 | size: 0xC4 */
void phAny_SetInst(uint32_t* any, const uint32_t* value) {
    Assign<0x82032E84>(any, *value);
}

/** phAny_SetMatrix @ 0x8212ABC8 | size: 0xC8 */
void phAny_SetMatrix(uint32_t* any, const uint32_t* value) {
    Assign<0x82033290>(any, *value);
}

}  // namespace rage
