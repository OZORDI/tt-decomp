/**
 * frame_channels.cpp — list of channels in an animation frame buffer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A frame owns an array of channel objects. Its vtable creates a channel of a
 * given type (slot 1) and destroys one (slot 2).
 */

#include "../memory/memory_internal.hpp"

extern "C" void* rage_Alloc(uint32_t byteCount);  // @ 0x820DEC88 (was xe_EC88) — operator new
extern void ke_DFC0(void* element);            // @ 0x8224DFC0 — constructs an array element

namespace {

struct Channel {
    uint8_t m_pad00[5];
    uint8_t m_track;   // +0x05
    uint16_t m_id;     // +0x06
};

struct ChannelArray {
    uint32_t m_data;      // +0x00
    uint16_t m_count;     // +0x04
    uint16_t m_capacity;  // +0x06
};
static_assert(sizeof(ChannelArray) == 0x08, "ChannelArray size mismatch");

struct Frame {
    uint32_t m_vtable;        // +0x00
    uint32_t m_unk04;         // +0x04
    ChannelArray m_channels;  // +0x08
};
static_assert(sizeof(Frame) == 0x10, "Frame size mismatch");

/** One entry of the description that a frame is built from. */
struct ChannelDescription {
    uint8_t m_track;  // +0x00
    uint8_t m_type;   // +0x01 — only the low four bits
    uint16_t m_id;    // +0x02
};

uint32_t* Elements(const ChannelArray& array) {
    return static_cast<uint32_t*>(GuestPointer(array.m_data));
}

uint32_t* NewElements(uint32_t count) {
    auto* elements = static_cast<uint32_t*>(rage_Alloc(count > 0x3FFFFFFF ? 0xFFFFFFFF : count * 4));
    if (elements != nullptr) {
        for (int32_t i = 0; i < static_cast<int32_t>(count); ++i) {
            ke_DFC0(&elements[i]);
        }
    }
    return elements;
}

uint32_t GuestAddress(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

}  // namespace

/**
 * atSingleton_AC28_g @ 0x8224AC28 | size: 0x78
 *
 * Destroys the channels of a frame and frees its array.
 */
void atSingleton_AC28_g(void* self) {
    auto* frame = static_cast<Frame*>(self);
    const int32_t count = frame->m_channels.m_count;
    for (int32_t i = 0; i < count; ++i) {
        using DestroyChannelFn = void (*)(void* self, void* channel);
        GuestVirtual<DestroyChannelFn>(frame, 2)(frame, GuestPointer(Elements(frame->m_channels)[i]));
        Elements(frame->m_channels)[i] = 0;
    }
    rage_free(GuestPointer(frame->m_channels.m_data));
    frame->m_channels = {};
}

/**
 * atSingleton_DDE8_g @ 0x8224DDE8 | size: 0xB0
 *
 * Gives an array new storage. The old storage and the count are not touched.
 */
void atSingleton_DDE8_g(void* self, uint32_t capacity) {
    auto* array = static_cast<ChannelArray*>(self);
    array->m_data = GuestAddress(NewElements(capacity));
    array->m_capacity = static_cast<uint16_t>(capacity);
}

/**
 * atSingleton_DE98_g @ 0x8224DE98 | size: 0x128
 *
 * Appends an element, first growing a full array by `growBy`. Returns it.
 */
uint32_t* atSingleton_DE98_g(void* self, uint32_t growBy) {
    auto* array = static_cast<ChannelArray*>(self);
    if (array->m_count == array->m_capacity) {
        array->m_capacity = static_cast<uint16_t>(array->m_capacity + growBy);
        uint32_t* grown = NewElements(array->m_capacity);
        for (uint16_t i = 0; i < array->m_count; ++i) {
            grown[i] = Elements(*array)[i];
        }
        rage_free(GuestPointer(array->m_data));
        array->m_data = GuestAddress(grown);
    }
    return Elements(*array) + array->m_count++;
}

/**
 * atSingleton_B3F8 @ 0x8224B3F8 | size: 0x100
 *
 * Rebuilds a frame's channels from the description's entries (pointers at
 * +0x24, count at +0x28).
 */
void atSingleton_B3F8(void* self, void* description) {
    auto* frame = static_cast<Frame*>(self);
    ChannelArray& channels = frame->m_channels;
    const uint32_t count = Field<uint16_t>(description, 0x28);

    if (channels.m_count != 0) {
        atSingleton_AC28_g(frame);
        if (count != 0) {
            atSingleton_DDE8_g(&channels, count);
        } else {
            channels.m_data = 0;
            channels.m_capacity = 0;
        }
    } else {
        // Reserves room by appending an element and removing it again.
        atSingleton_DE98_g(&channels, count);
        --channels.m_count;
    }

    for (uint32_t i = 0; i < count; ++i) {
        const auto* entries = static_cast<const uint32_t*>(GuestPointer(Field<uint32_t>(description, 0x24)));
        const auto* entry = static_cast<const ChannelDescription*>(GuestPointer(entries[i]));
        const uint8_t track = entry->m_track;
        const uint16_t id = entry->m_id;
        using CreateChannelFn = void* (*)(void* self, uint32_t type);
        auto* channel = static_cast<Channel*>(GuestVirtual<CreateChannelFn>(frame, 1)(frame, entry->m_type & 0x0F));
        channel->m_track = track;
        channel->m_id = id;
        *atSingleton_DE98_g(&channels, 1) = GuestAddress(channel);
    }
}
