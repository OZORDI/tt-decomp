/**
 * pad_view.hpp — the buttons of the controllers as the movies and screens read them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

struct PadView {
    uint8_t m_unk00[4];
    uint32_t m_buttons;                 // +0x04
    uint32_t m_previousButtons;         // +0x08
    uint8_t m_unk0C[0x10];
    bool m_bConnected;                  // +0x1C
    uint8_t m_unk1D[7];
};
static_assert(sizeof(PadView) == 0x24, "PadView");
enum { PAD_COUNT = 4 };

extern "C" PadView lbl_82619AF0[PAD_COUNT];     // @ 0x82619AF0
