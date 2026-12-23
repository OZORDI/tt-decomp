/**
 * io_mapper.hpp — buttons that are fed from the keys, sticks and buttons of a device
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The name of the class is not known.
 */
#pragma once

#include <cstdint>

#include "game/pong_controls.hpp"

namespace rage {

struct ioMapper {
    static constexpr int kMaxCount = 64;

    void Add(int32_t source, uint32_t parameter, ButtonState* button) {
        m_sources[m_count] = source;
        m_parameters[m_count] = parameter | 0xFF000000u;
        m_pButtons[m_count] = button;
        ++m_count;
    }

    /** Reads the device into the buttons. @ 0x8221F090 */
    void Update();

    int32_t m_count = 0;                    // +0x000
    int32_t m_padIndex = 0;                 // +0x004
    int32_t m_sources[kMaxCount];           // +0x008  6: button of the pad, 9: trigger or stick, others unknown
    uint32_t m_parameters[kMaxCount];       // +0x108  for source 6 the bit of the button
    ButtonState* m_pButtons[kMaxCount];     // +0x208
};

}  // namespace rage
