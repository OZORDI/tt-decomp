/**
 * swf_button.cpp — buttons and bitmaps of a Flash file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/swf_internal.hpp"
#include "platform/resource_arrays.hpp"

#include <algorithm>

/** Set by the game when it starts. */
void (*g_pSwfFixTexture)(const rage::datResourceMap& map, grcTexture** texture) = nullptr;  // @ 0x82602830

namespace rage {

// ─── Bitmap ──────────────────────────────────────────────────────────────────

/** swfBITMAP::~swfBITMAP @ 0x82407BE8 | size: 0x78 */
swfBITMAP::~swfBITMAP() {
    g_pSwfReleaseTexture(m_pTexture);
}

// ─── Button ──────────────────────────────────────────────────────────────────

/** swfBUTTON::swfBUTTON @ 0x82407AA0 | size: 0x148 */
swfBUTTON::swfBUTTON(const datResourceMap& map) {
    if (m_pRecords != nullptr) {
        map.Fix(m_pRecords);
        for (int i = 0; i < m_recordCount; ++i) {
            map.Fix(m_pRecords[i].m_pObject);
        }
    }
    if (m_pActions != nullptr) {
        map.Fix(m_pActions);
        for (int i = 0; i < m_actionCount; ++i) {
            map.Fix(m_pActions[i].m_pActions);
        }
    }
}

/** swfBUTTON::~swfBUTTON @ 0x824074D0 | size: 0xD8 */
swfBUTTON::~swfBUTTON() {
    ::operator delete(m_pRecords);
    hostResource_DeleteArray(m_pActions, m_actionCount);
}

/**
 * swfBUTTON::CanFocus @ 0x82407480 | size: 0x50
 *
 * Buttons that react to keys work without the focus.
 */
bool swfBUTTON::CanFocus() {
    bool hasKey = false;
    for (int i = 0; i < m_actionCount; ++i) {
        if (m_pActions[i].GetKey() != 0) {
            hasKey = true;
        }
    }
    return !hasKey;
}

/** swfBUTTON::ChangeButtonState @ 0x824075F8 | size: 0xD0 */
void swfBUTTON::ChangeButtonState(swfINSTANCE* instance, swfBUTTONSTATE from, swfBUTTONSTATE to) {
    uint16_t condition;
    if (from == SWF_BUTTON_UP && to == SWF_BUTTON_OVER) {
        condition = Action::kIdleToOver;
    } else if (from == SWF_BUTTON_OVER && to == SWF_BUTTON_UP) {
        condition = Action::kOverToIdle;
    } else if (from == SWF_BUTTON_OVER && to == SWF_BUTTON_DOWN) {
        condition = Action::kOverToDown;
    } else if (from == SWF_BUTTON_DOWN && to == SWF_BUTTON_OVER) {
        condition = Action::kDownToOver;
    } else {
        return;
    }

    for (int i = 0; i < m_actionCount; ++i) {
        const Action& action = m_pActions[i];
        if ((action.m_conditions & condition) != 0) {
            action.m_pActions->Run(instance->m_pParent);
        }
    }
}

/** swfBUTTON::Execute @ 0x824076C8 | size: 0x108 */
void swfBUTTON::Execute(swfINSTANCE* instance) {
    for (int i = 0; i < m_actionCount; ++i) {
        const int key = m_pActions[i].GetKey();
        if (key != 0 && g_pSwfInput->IsKeyPressed(key)) {
            ChangeButtonState(instance, SWF_BUTTON_OVER, SWF_BUTTON_DOWN);
        } else if (key != 0 && g_pSwfInput->IsKeyReleased(key)) {
            ChangeButtonState(instance, SWF_BUTTON_DOWN, SWF_BUTTON_OVER);
        }
    }
}

/** swfBUTTON::Draw @ 0x824077D0 | size: 0x1E8 */
void swfBUTTON::Draw(const swfDRAWSTATE& state, swfBUTTONSTATE buttonState) {
    swfDRAWSTATE partState;
    const uint8_t mask = buttonState == SWF_BUTTON_DOWN ? 4 : buttonState == SWF_BUTTON_OVER ? 2 : 1;
    for (int i = 0; i < m_recordCount; ++i) {
        const Record& record = m_pRecords[i];
        if ((record.m_states & mask) == 0) {
            continue;
        }
        partState.m_worldMatrix.SetProduct(record.m_matrix, state.m_worldMatrix);
        for (int channel = 0; channel < 4; ++channel) {
            const int factor = state.m_worldColor.m_multiply[channel];
            partState.m_worldColor.m_multiply[channel] =
                static_cast<int8_t>((record.m_color.m_multiply[channel] * factor) >> 6);
            partState.m_worldColor.m_add[channel] = static_cast<int8_t>(
                ((record.m_color.m_add[channel] * factor) >> 6) + state.m_worldColor.m_add[channel]);
        }
        record.m_pObject->Draw(partState, buttonState);
    }
}

/** swfBUTTON::GetBounds @ 0x824079B8 | size: 0xE8 */
const swfRECT* swfBUTTON::GetBounds() {
    constexpr int32_t kLimit = INT32_MAX;
    m_bounds.m_left = kLimit;
    m_bounds.m_top = kLimit;
    m_bounds.m_right = -kLimit;
    m_bounds.m_bottom = -kLimit;
    for (int i = 0; i < m_recordCount; ++i) {
        if (const swfRECT* const bounds = m_pRecords[i].m_pObject->GetBounds()) {
            m_bounds.m_left = std::min(m_bounds.m_left, bounds->m_left);
            m_bounds.m_top = std::min(m_bounds.m_top, bounds->m_top);
            m_bounds.m_right = std::max(m_bounds.m_right, bounds->m_right);
            m_bounds.m_bottom = std::max(m_bounds.m_bottom, bounds->m_bottom);
        }
    }
    return &m_bounds;
}

}  // namespace rage
