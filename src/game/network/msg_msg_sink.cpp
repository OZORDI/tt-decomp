/**
 * msg_msg_sink.cpp — functions left under the name of msgMsgSink
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The symbol table gives the prefix "msgMsgSink" to about 200 functions,
 * because the vtable of that small base class shares a slot with many others.
 * Nearly all of them belong to the XACT audio engine and now live in the
 * msg_xact_*.cpp files. What remains here are msgMsgSink itself, the base part
 * of dialogManager, which derives from it, and helpers of other libraries.
 *
 * The objects live in guest memory, so vtables are written as guest addresses.
 */

#include <cstdint>
#include <cstring>

extern "C" void rage_free(void* memory);                                // @ 0x820C00C0
extern void grc_2CC8(void* resource, uint32_t start, uint32_t end);  // @ 0x82352CC8

extern const float    g_msgSinkInitFloat;    // @ 0x825C5938  -1.0f
extern const uint32_t g_msgSinkTemplate[4];  // @ 0x8261A0C0  zero in the image
extern uint32_t       g_msgSinkBitfield;     // @ 0x825B0C30

namespace {

constexpr uint32_t kVtableMsgMsgSink         = 0x82027B34;
constexpr uint32_t kVtableDialogManager      = 0x8205B0D0;
constexpr uint32_t kVtableDialogManagerSink  = 0x8205B0DC;

// Meaning of the slot fields unknown; only the constructor was examined.
struct DialogSlot {
    float    m_unk00;        // +0x00  -1.0f
    uint32_t m_unk04[4];     // +0x04
    int32_t  m_unk14;        // +0x14  1
    uint32_t m_unk18[4];     // +0x18
    uint32_t m_unk28;        // +0x28
    int32_t  m_unk2C;        // +0x2C  -1
    uint32_t m_unk30;        // +0x30
    uint8_t  m_unk34;        // +0x34
    uint32_t m_unk38;        // +0x38
    uint32_t m_unk3C;        // +0x3C
    uint8_t  m_unk40[0x440];
};
static_assert(sizeof(DialogSlot) == 0x480, "DialogSlot is overlaid on guest memory");

// The atSingleton that derives from it only replaces the two vtables.
struct DialogManagerData {
    uint32_t   m_vtable;        // +0x0000
    uint32_t   m_sinkVtable;    // +0x0004  base class msgMsgSink
    uint8_t    m_unk08;         // +0x0008
    uint32_t   m_unk0C;         // +0x000C
    uint32_t   m_unk10;         // +0x0010  not initialised
    uint32_t   m_unk14;         // +0x0014
    uint32_t   m_unk18[210];    // +0x0018
    DialogSlot m_slots[32];     // +0x0360
    uint32_t   m_unk9360;       // +0x9360
    uint8_t    m_unk9364[0x34];
    uint32_t   m_unk9398;       // +0x9398
};
static_assert(sizeof(DialogManagerData) == 0x939C, "DialogManagerData is overlaid on guest memory");

template <typename T>
T& FieldAt(void* object, uint32_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

}  // namespace

/**
 * dialogManager::dialogManager @ 0x822EC7F8 | size: 0x104
 * The class is known from the RTTI behind both vtables.
 */
void* msgMsgSink_ctor_C7F8(void* memory) {
    auto* self = static_cast<DialogManagerData*>(memory);
    self->m_vtable = kVtableDialogManager;
    self->m_sinkVtable = kVtableDialogManagerSink;
    self->m_unk08 = 0;
    self->m_unk0C = 0;
    self->m_unk14 = 0;
    for (DialogSlot& slot : self->m_slots) {
        slot.m_unk00 = g_msgSinkInitFloat;
        std::memset(slot.m_unk04, 0, sizeof(slot.m_unk04));
        slot.m_unk14 = 1;
        std::memcpy(slot.m_unk18, g_msgSinkTemplate, sizeof(slot.m_unk18));
        slot.m_unk28 = 0;
        slot.m_unk2C = -1;
        slot.m_unk30 = 0;
        slot.m_unk34 = 0;
        slot.m_unk38 = 0;
        slot.m_unk3C = 0;
    }
    self->m_unk9360 = 0;
    self->m_unk9398 = 0;
    std::memset(self->m_unk18, 0, sizeof(self->m_unk18));
    return self;
}

/** msgMsgSink deleting destructor @ 0x822808A0 | size: 0x48 */
void* msgMsgSink_vfn_0(void* self, uint32_t flags) {
    FieldAt<uint32_t>(self, 0) = kVtableMsgMsgSink;
    if ((flags & 1) != 0) {
        rage_free(self);
    }
    return self;
}

// ── helpers of other libraries ──────────────────────────────────────────────

/**
 * msgMsgSink_32A0_h @ 0x824332A0 | size: 0x20
 * Replaces the bits in `mask` and returns the old value. This looks like
 * _set_abort_behavior of the C runtime: its only caller is the pure virtual
 * call handler (0x82430180), with (0, 1), just before it aborts.
 */
uint32_t msgMsgSink_32A0_h(uint32_t value, uint32_t mask) {
    const uint32_t previous = g_msgSinkBitfield;
    g_msgSinkBitfield = (previous & ~mask) | (value & mask);
    return previous;
}

/**
 * msgMsgSink_EF60_wrh @ 0x8235EF60 | size: 0x28
 * Reads the display mode of a Direct3D device: the caller treats the first two
 * values as width and height. The other two were not identified, and the
 * second parameter is not read.
 */
void msgMsgSink_EF60_wrh(void* device, uint32_t /*unused*/, uint32_t* mode) {
    mode[0] = FieldAt<uint32_t>(device, 0x35A8);
    mode[1] = FieldAt<uint32_t>(device, 0x35AC);
    mode[2] = FieldAt<uint32_t>(device, 0x35D8);
    mode[3] = FieldAt<uint32_t>(device, 0x35B0);
}

/**
 * msgMsgSink_3258_wrh @ 0x82353258 | size: 0x10
 * Called after an index buffer has been filled in.
 */
void msgMsgSink_3258_wrh(void* resource) {
    grc_2CC8(resource, FieldAt<uint32_t>(resource, 0x0C), 0);
}

/** msgMsgSink_DA10_p46 @ 0x8256DA10 | size: 0x10 */
void msgMsgSink_DA10_p46(void* holder) {
    void* object = reinterpret_cast<void*>(static_cast<uintptr_t>(FieldAt<uint32_t>(holder, 0)));
    FieldAt<uint32_t>(object, 0x444) = 0;
}

/**
 * msgMsgSink_vfn_118 @ 0x8246BC00 | size: 0x54
 * Drops a reference. The last one calls slot 0x0C, which should destroy the
 * object. Returns the number of references left.
 */
int32_t msgMsgSink_vfn_118(void* object) {
    const int32_t references = --FieldAt<int32_t>(object, 4);
    if (references == 0) {
        const uint32_t vtable = FieldAt<uint32_t>(object, 0);
        const uint32_t target = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(vtable) + 0x0C);
        reinterpret_cast<void (*)(void*)>(static_cast<uintptr_t>(target))(object);
    }
    return references;
}

/**
 * msgMsgSink_vfn_59 @ 0x821EFD10 | size: 0x10
 * Calls virtual slot 0. Other arguments pass through in the original; none of
 * the places that take its address were checked for them.
 */
void msgMsgSink_vfn_59(void* object) {
    const uint32_t vtable = FieldAt<uint32_t>(object, 0);
    const uint32_t target = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(vtable));
    reinterpret_cast<void (*)(void*)>(static_cast<uintptr_t>(target))(object);
}
