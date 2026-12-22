/**
 * page_state_object.cpp — virtual slots 16 to 21 of atSingleton
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The exported symbols number these as slots of one class, but they read
 * unrelated layouts, so each probably belongs to a different class. Fields
 * are only described where a method uses them.
 */

#include "memory_internal.hpp"

extern uint8_t* g_loop_obj_ptr;      // @ 0x825EAB30
extern uint8_t* g_pCamActionSys;     // @ 0x8271A344
extern void* g_pongMatchTiming;      // @ 0x8271A2E8

extern void pg_FDF0_fw(void* self);                        // @ 0x821DFDF0
extern void datBase_SetState(void* self, int state);       // @ 0x8244AA58

namespace {

using VirtualFn = void (*)(void* self);
using VirtualWordFn = void (*)(void* self, int value);
using VirtualStatusFn = int32_t (*)(void* self);

}  // namespace

/**
 * atSingleton::UpdatePage @ 0x822BDC38 | size: 0x48 (vtable slot 16)
 *
 * Updates the page object unless this object's flag at +0x1EF or the camera
 * action system's flag at +0x18 is set.
 */
void atSingleton::UpdatePage() {
    if (Field<uint8_t>(this, 0x1EF) == 0 && g_pCamActionSys[0x18] == 0) {
        pg_FDF0_fw(g_pongMatchTiming);
    }
}

/**
 * atSingleton::SetEnabled @ 0x8244A578 | size: 0xF8 (vtable slot 17)
 *
 * Stores the enable state in bit 7 of the byte at +0x18 and passes a change
 * on to the child object at +0x24. The child is only told of a disable when
 * bit 1 is set, its slot 4 does not fail and bit 6 is set.
 *
 * The state is compared before it is reduced to 0 or 1, so a value above 1
 * always counts as a change.
 */
void atSingleton::SetEnabled(int enableFlag) {
    constexpr uint8_t STATE_ENABLED = 0x80;
    constexpr uint8_t STATE_UNK40 = 0x40;
    constexpr uint8_t STATE_UNK02 = 0x02;

    uint8_t state = Field<uint8_t>(this, 0x18);
    if (enableFlag == ((state & STATE_ENABLED) != 0 ? 1 : 0)) {
        return;
    }

    state = static_cast<uint8_t>(enableFlag != 0 ? state | STATE_ENABLED : state & ~STATE_ENABLED);
    void* child = GuestPointer(Field<uint32_t>(this, 0x24));
    Field<uint8_t>(this, 0x18) = state;
    if (child == nullptr) {
        return;
    }

    if (enableFlag != 0) {
        GuestVirtual<VirtualWordFn>(child, 5)(child, 1);
        return;
    }

    if ((state & STATE_UNK02) != 0 && GuestVirtual<VirtualStatusFn>(child, 4)(child) >= 0 &&
        (Field<uint8_t>(this, 0x18) & STATE_UNK40) != 0) {
        child = GuestPointer(Field<uint32_t>(this, 0x24));
        GuestVirtual<VirtualFn>(child, 6)(child);
    }
}

/**
 * atSingleton::OnPauseCheck @ 0x822F9D88 | size: 0xA8 (vtable slot 18)
 *
 * Clears the flag at +0x23. If it was already clear, and the loop object's
 * flag at +0x1ED is too, calls slot 6 of the child object at +0x18 first.
 */
void atSingleton::OnPauseCheck() {
    if (g_loop_obj_ptr[0x1ED] == 0 && Field<uint8_t>(this, 0x23) == 0) {
        void* child = GuestPointer(Field<uint32_t>(this, 0x18));
        GuestVirtual<VirtualFn>(child, 6)(child);
    }
    Field<uint8_t>(this, 0x23) = 0;
}

/** atSingleton::Shutdown @ 0x822C1B10 | size: 0x10 (vtable slot 19) — calls slot 20. */
void atSingleton::Shutdown() {
    GuestVirtual<VirtualFn>(this, 20)(this);
}

/**
 * atSingleton::DestroyTarget @ 0x822FB3B8 | size: 0x20 (vtable slot 20)
 *
 * Calls slot 0, with argument 0, of the object embedded at +4 in the one
 * pointed to by +0x14.
 */
void atSingleton::DestroyTarget() {
    void* target = GuestPointer(Field<uint32_t>(this, 0x14) + 4);
    GuestVirtual<VirtualWordFn>(target, 0)(target, 0);
}

/**
 * atSingleton::OnTransition @ 0x8245C108 | size: 0xF8 (vtable slot 21)
 *
 * Starts the object. The state at +0x20 becomes 4 from state 3, or from
 * state 4 for type 0 while the counter at +0x10 is zero. State 5 is final and
 * any other state goes to it. Always returns 0.
 */
int atSingleton::OnTransition(int transitionType) {
    const int32_t state = Field<int32_t>(this, 0x20);
    if (state == 5) {
        return 0;
    }
    if (state == 4 && (Field<int32_t>(this, 0x10) != 0 || transitionType != 0)) {
        return 0;
    }
    if (state != 3 && state != 4) {
        datBase_SetState(this, 5);
        return 0;
    }

    if (transitionType == 0) {
        Field<int32_t>(this, 0x10) = 1;
        Field<uint8_t>(this, 0xD4) |= 0x80;
        datBase_SetState(this, 4);
        void* child = GuestPointer(Field<uint32_t>(this, 0x24));
        GuestVirtual<VirtualWordFn>(child, 5)(child, 1);
    } else if (transitionType == 1) {
        datBase_SetState(this, 4);
        void* child = GuestPointer(Field<uint32_t>(this, 0x24));
        Field<uint8_t>(this, 0x38) = 0;
        GuestVirtual<VirtualFn>(child, 12)(child);
    }
    return 0;
}
