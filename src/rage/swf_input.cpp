/**
 * swf_input.cpp — controller buttons that stand for the keys of a Flash movie
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/swf_internal.hpp"

#include "rage/io_pad.hpp"

namespace rage {

struct ButtonSource {
    int32_t m_source;               // see ioMapper::Source
    uint32_t m_parameter;
    int32_t m_button;
};

/** What the 17 buttons of a controller are read from. @ 0x82029278 */
static const ButtonSource s_buttonSources[] = {
    {ioMapper::MOUSE_ALL_BUTTONS, 1, 16},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::DPAD_LEFT, 3},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::DPAD_RIGHT, 1},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::DPAD_UP, 0},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::DPAD_DOWN, 2},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::BUTTON_A, 5},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::BUTTON_X, 14},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::BUTTON_Y, 15},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::BUTTON_B, 4},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::BUTTON_BACK, 4},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::BUTTON_START, 12},
    {ioMapper::PAD_AXIS, ioMapper::LEFT_LEFT, 3},
    {ioMapper::PAD_AXIS, ioMapper::LEFT_RIGHT, 1},
    {ioMapper::PAD_AXIS, ioMapper::LEFT_UP, 0},
    {ioMapper::PAD_AXIS, ioMapper::LEFT_DOWN, 2},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::LEFT_SHOULDER, 6},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::LEFT_TRIGGER, 8},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::RIGHT_SHOULDER, 7},
    {ioMapper::PAD_ALL_BUTTONS, ioPad::RIGHT_TRIGGER, 9},
};

struct KeySource {
    int32_t m_key;
    int32_t m_device;
    int32_t m_button;
};

/** Every controller has letters of its own, the first one the other keys as well. @ 0x82029368 */
static const KeySource s_keySources[] = {
    {swfINPUT::kKeyUp, 0, 0}, {swfINPUT::kKeyRight, 0, 1}, {swfINPUT::kKeyDown, 0, 2}, {swfINPUT::kKeyLeft, 0, 3},
    {8, 0, 4}, {swfINPUT::kKeyEnter, 0, 5}, {'1', 0, 6}, {'3', 0, 7}, {'2', 0, 8}, {'4', 0, 9},
    {6, 0, 12}, {5, 0, 13}, {3, 0, 14}, {4, 0, 15},
    {'w', 1, 0}, {'d', 1, 1}, {'s', 1, 2}, {'a', 1, 3}, {'r', 1, 4}, {'g', 1, 5}, {'z', 1, 6}, {'c', 1, 7},
    {'x', 1, 8}, {'v', 1, 9}, {'q', 1, 12}, {'e', 1, 13}, {'f', 1, 14}, {'t', 1, 15},
    {'u', 2, 0}, {'k', 2, 1}, {'j', 2, 2}, {'h', 2, 3}, {'o', 2, 4}, {';', 2, 5}, {'7', 2, 6}, {'9', 2, 7},
    {'8', 2, 8}, {'0', 2, 9}, {'y', 2, 12}, {'i', 2, 13}, {'l', 2, 14}, {'p', 2, 15},
    {'.', 3, 0}, {'m', 3, 1}, {',', 3, 2}, {'n', 3, 3}, {'b', 3, 4}, {'/', 3, 5}, {'-', 3, 6}, {'=', 3, 7},
    {'[', 3, 8}, {']', 3, 9}, {16, 3, 12}, {17, 3, 13}, {'5', 3, 14}, {'6', 3, 15},
    {swfINPUT::kKeySpace, 0, 16},
};

swfINPUT::swfINPUT() {
    g_pSwfInput = this;
    Create(kDeviceCount);
}

swfINPUT::~swfINPUT() {
    g_pSwfInput = nullptr;
    for (int device = 0; device < m_deviceCount; ++device) {
        delete m_pMappers[device];
        delete[] m_pButtons[device];
    }
}

/** swfINPUT::Create @ 0x823FACA8 | size: 0x1F0. The original has the number of devices as a constant. */
void swfINPUT::Create(int deviceCount) {
    m_deviceCount = deviceCount;
    for (int device = 0; device < m_deviceCount; ++device) {
        m_pMappers[device] = new ioMapper;
        m_pMappers[device]->m_padIndex = device;
        ButtonState* const buttons = new ButtonState[kButtonCount]();
        m_pButtons[device] = buttons;
        for (const ButtonSource& source : s_buttonSources) {
            m_pMappers[device]->Add(source.m_source, source.m_parameter, &buttons[source.m_button]);
        }
    }
    for (const KeySource& source : s_keySources) {
        if (m_pButtons[source.m_device] != nullptr) {
            m_keys[source.m_key].m_device = source.m_device;
            m_keys[source.m_key].m_button = source.m_button;
        }
    }
}

/** swfINPUT::Update @ 0x822EAC20 | size: 0x68 */
void swfINPUT::Update() {
    for (int device = 0; device < m_deviceCount; ++device) {
        if (g_ioPads[device].m_bConnected) {
            m_pMappers[device]->Update();
        }
    }
}

/** swfINPUT::GetKey @ 0x823FB188 | size: 0x68 */
ButtonState* swfINPUT::GetKey(int key) {
    if (m_keys[key].m_button != -1 && g_ioPads[m_keys[key].m_device].m_bConnected) {
        return &m_pButtons[m_keys[key].m_device][m_keys[key].m_button];
    }
    return &m_noButton;
}

/** swfINPUT::IsKeyDown @ 0x823FB1F0 | size: 0x68 */
bool swfINPUT::IsKeyDown(int key) {
    const ButtonState* const button = g_pSwfInput->GetKey(key);
    return (button->m_current ^ button->m_flip) > 0x7F;
}

}  // namespace rage
