/**
 * ph_audio_list.hpp — linked list used by the XAudio functions.
 * Private to src/physics.
 */
#pragma once

#include "ph_field_access.hpp"

#include <stdint.h>

/** Doubly linked list whose links sit at a fixed offset inside the nodes. */
struct phAudioList {
    uint32_t m_next;        // +0x0 — 32-bit addresses
    uint32_t m_previous;    // +0x4
    uint32_t m_linkOffset;  // +0x8

    void* FirstNode() const {
        const uint32_t node = m_next - m_linkOffset;
        return m_next == AddressOf(this) ? nullptr : reinterpret_cast<void*>(static_cast<uintptr_t>(node));
    }

    void Append(void* node) {
        uint32_t* link = LinkOf(node);
        link[0] = AddressOf(this);
        link[1] = m_previous;
        m_previous = AddressOf(link);
        *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(link[1])) = AddressOf(link);
    }

    void Remove(void* node) {
        uint32_t* link = LinkOf(node);
        const uint32_t self = AddressOf(link);
        if (link[0] != self) {
            uint32_t* next = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(link[0]));
            uint32_t* previous = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(link[1]));
            next[1] = link[1];
            previous[0] = link[0];
            link[1] = self;
            link[0] = self;
        }
    }

private:
    uint32_t* LinkOf(void* node) const {
        return static_cast<uint32_t*>(SubObject(node, static_cast<int32_t>(m_linkOffset)));
    }
};
static_assert(sizeof(phAudioList) == 0xC, "phAudioList");
