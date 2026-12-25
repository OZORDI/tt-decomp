/**
 * pong_button_layouts.cpp — which physical inputs drive which game button
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_controls.hpp"

// The six layouts differ only in the buttons for the codes 4, 1, 8 and 2 at the end.
#define COMMON_BINDINGS \
        {6, 0x800, 0}, {6, 0x100, 1}, {6, 0x40, 2}, {6, 0x80, 3}, {6, 0x20, 4}, {6, 0x100, 4}, \
        {6, 0x10, 5}, {6, 0x80, 6}, {6, 0x10, 7}, {8, 0xB, 8}, {6, 0x4, 9}, {6, 0x8, 10}, \
        {6, 0x10, 11}, {6, 0x800, 12}, {6, 0x100, 13}, {6, 0x40, 14}, {6, 0x20, 15}, {6, 0x80, 16}, \
        {6, 0x10, 17}, {9, 0x4, 18}, {9, 0x5, 19}, {9, 0x6, 20}, {9, 0x7, 21}, {9, 0xC, 22}, \
        {9, 0xD, 23}, {9, 0xE, 24}, {9, 0xF, 25}, {6, 0x1000, 18}, {6, 0x4000, 19}, {6, 0x8000, 20}, \
        {6, 0x2000, 21}, {6, 0x4, 26}, {6, 0x8, 27}, {6, 0x1, 28}, {6, 0x2, 29}, {9, 0x0, 30}, \
        {9, 0x1, 31}, {9, 0x2, 32}, {9, 0x3, 33}, {9, 0x4, 34}, {9, 0x5, 38}, {9, 0x6, 40}, \
        {9, 0x7, 36}, {9, 0x8, 35}, {9, 0x9, 41}, {9, 0xA, 37}, {9, 0xB, 39}, {9, 0xC, 42}, \
        {9, 0xD, 46}, {9, 0xE, 48}, {9, 0xF, 44}, {9, 0x10, 43}, {9, 0x11, 49}, {9, 0x12, 45}, \
        {9, 0x13, 47}, {6, 0x40, 50}, {6, 0x10, 51}, {6, 0x80, 52},

extern const ButtonLayout g_buttonLayouts[kButtonLayoutCount] = {  // @ 0x825C6298
    {{ COMMON_BINDINGS
        {6, 0x4, 54}, {6, 0x1, 57}, {6, 0x20, 53}, {6, 0x8, 55}, {6, 0x2, 57}, {6, 0x200, 56},
        {0, 0, -1} }},
    {{ COMMON_BINDINGS
        {6, 0x4, 57}, {6, 0x1, 54}, {6, 0x20, 53}, {6, 0x8, 57}, {6, 0x2, 55}, {6, 0x200, 56},
        {0, 0, -1} }},
    {{ COMMON_BINDINGS
        {6, 0x4, 57}, {6, 0x1, 57}, {6, 0x20, 53}, {6, 0x8, 55}, {6, 0x2, 54}, {6, 0x200, 56},
        {0, 0, -1} }},
    {{ COMMON_BINDINGS
        {6, 0x4, 57}, {6, 0x1, 57}, {6, 0x20, 53}, {6, 0x8, 54}, {6, 0x2, 55}, {6, 0x200, 56},
        {0, 0, -1} }},
    {{ COMMON_BINDINGS
        {6, 0x4, 55}, {6, 0x1, 54}, {6, 0x20, 53}, {6, 0x8, 57}, {6, 0x2, 57}, {6, 0x200, 56},
        {0, 0, -1} }},
    {{ COMMON_BINDINGS
        {6, 0x4, 54}, {6, 0x1, 55}, {6, 0x20, 53}, {6, 0x8, 57}, {6, 0x2, 57}, {6, 0x200, 56},
        {0, 0, -1} }},
};

#undef COMMON_BINDINGS

/**
 * ControllerRecord::ApplyLayout @ 0x821E05A8 | size: 0x4E8 (was pongPlayer_05A8_g)
 *
 * Fills the list of bindings from the layout of the record; an unknown layout
 * number gives layout 0. The second stick is mirrored when the two settings differ.
 */
void ControllerRecord::ApplyLayout(uint8_t side, uint8_t setting) {
    SetBindings(m_layout < kButtonLayoutCount ? static_cast<int>(m_layout) : 0);
    m_bMirrorStick2A = side != setting;
}
