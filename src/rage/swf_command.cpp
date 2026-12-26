/**
 * swf_command.cpp — tags of a Flash frame: they change the display list and run actions
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/swf_internal.hpp"
#include "platform/resource_arrays.hpp"

namespace rage {

// ─── DoAction, DoInitAction ──────────────────────────────────────────────────

/** swfCMD_DoAction::~swfCMD_DoAction @ 0x82407ED8 | size: 0x88 */
swfCMD_DoAction::~swfCMD_DoAction() {
    m_pActions->Release();
}

/** swfCMD_DoAction::Execute @ 0x82408538 | size: 0x18 */
void swfCMD_DoAction::Execute(swfINSTANCE* instance) {
    m_pActions->Run(instance);
}

/** swfCMD_DoInitAction::~swfCMD_DoInitAction @ 0x82407F60 | size: 0x88 */
swfCMD_DoInitAction::~swfCMD_DoInitAction() {
    m_pActions->Release();
}

/** swfCMD_DoInitAction::Execute @ 0x82408550 | size: 0x58 */
void swfCMD_DoInitAction::Execute(swfINSTANCE* instance) {
    if (!instance->m_bInitialized) {
        m_pActions->Run(instance);
        instance->m_bInitialized = true;
    }
}

/** swfCMD_DoInitAction::ExecuteSkipped @ 0x821EFC00 | size: 0x10 */
void swfCMD_DoInitAction::ExecuteSkipped(swfINSTANCE* instance) {
    Execute(instance);
}

// ─── PlaceObject2 ────────────────────────────────────────────────────────────

/** swfCMD_PlaceObject2::swfCMD_PlaceObject2 @ 0x824086E0 | size: 0x78 */
swfCMD_PlaceObject2::swfCMD_PlaceObject2(const datResourceMap& map) {
    map.Fix(m_pMatrix);
    map.Fix(m_pColor);
}

/** swfCMD_PlaceObject2::~swfCMD_PlaceObject2 @ 0x82407FF0 | size: 0x78 */
swfCMD_PlaceObject2::~swfCMD_PlaceObject2() {
    ::operator delete(m_pMatrix);
    ::operator delete(m_pColor);
}

/** swfCMD_PlaceObject2::Execute @ 0x824081B0 | size: 0x228 */
void swfCMD_PlaceObject2::Execute(swfINSTANCE* instance) {
    swfINSTANCE* const child = m_objectId != kNoObject
        ? instance->PlaceChild(m_depth, m_clipDepth, g_pSwfFile->m_ppObjects[m_objectId])
        : instance->FindChild(m_depth);
    if (child == nullptr) {
        rage_DebugLog("PlaceObject2 - Inst [%s] missing obj at depth %d?", instance->m_name, m_depth);
        return;
    }

    child->m_bVisible = true;
    if (m_pMatrix != nullptr) {
        constexpr float kFactorUnit = 1.0f / 256.0f;
        constexpr float kTwip = 0.05f;
        swfMATRIX matrix;
        int index = 0;
        if ((m_flags & kHasScale) != 0) {
            matrix.m_a = m_pMatrix[0] * kFactorUnit;
            matrix.m_d = m_pMatrix[1] * kFactorUnit;
            index = 2;
        } else {
            matrix.m_a = 1.0f;
            matrix.m_d = 1.0f;
        }
        if ((m_flags & kHasShear) != 0) {
            matrix.m_b = m_pMatrix[index] * kFactorUnit;
            matrix.m_c = m_pMatrix[index + 1] * kFactorUnit;
            index += 2;
        } else {
            matrix.m_b = 0.0f;
            matrix.m_c = 0.0f;
        }
        matrix.m_x = m_pMatrix[index] * kTwip;
        matrix.m_y = m_pMatrix[index + 1] * kTwip;
        child->m_drawState.SetPlacement(matrix);
    }
    if (m_pColor != nullptr) {
        child->m_drawState.m_localColor = *m_pColor;
    }
}

/** swfCMD_PlaceObject2::GetDepth @ 0x82407FE8 | size: 0x8 */
int swfCMD_PlaceObject2::GetDepth() {
    return m_depth;
}

// ─── PlaceObject2 with a name or events ──────────────────────────────────────

/** swfCMD_PlaceObject2ClipEvent::swfCMD_PlaceObject2ClipEvent @ 0x82408758 | size: 0x100 */
swfCMD_PlaceObject2ClipEvent::swfCMD_PlaceObject2ClipEvent(const datResourceMap& map)
    : swfCMD_PlaceObject2(map) {
    if (m_pHandlers != nullptr) {
        map.Fix(m_pHandlers);
        for (int i = 0; i < m_handlerCount; ++i) {
            map.Fix(m_pHandlers[i].m_pActions);
        }
    }
    map.Fix(m_name);
}

/** swfCMD_PlaceObject2ClipEvent::~swfCMD_PlaceObject2ClipEvent @ 0x82408068 | size: 0xF8 */
swfCMD_PlaceObject2ClipEvent::~swfCMD_PlaceObject2ClipEvent() {
    hostResource_DeleteArray(m_pHandlers, m_handlerCount);
    ::operator delete(m_name);
}

/** swfCMD_PlaceObject2ClipEvent::Execute @ 0x824083D8 | size: 0xD8 */
void swfCMD_PlaceObject2ClipEvent::Execute(swfINSTANCE* instance) {
    swfCMD_PlaceObject2::Execute(instance);
    swfINSTANCE* const child = instance->FindChild(m_depth);
    if (child == nullptr) {
        return;
    }
    if (m_objectId != kNoObject && m_name != nullptr) {
        instance->SetMember(swfVALUE(static_cast<const char*>(m_name)), swfVALUE(child));
        child->m_name = m_name;
    }
    child->SetEventHandlers(m_eventFlags, m_pHandlers, m_handlerCount);
    child->FireEvent(swfINSTANCE::kEventLoad, "CLIP_LOAD");
}

/** swfCMD_PlaceObject2ClipEvent::ExecuteStopped @ 0x824084B0 | size: 0x88 */
void swfCMD_PlaceObject2ClipEvent::ExecuteStopped(swfINSTANCE* instance) {
    if (swfINSTANCE* const child = instance->FindChild(m_depth)) {
        child->SetEventHandlers(m_eventFlags, m_pHandlers, m_handlerCount);
        child->FireEvent(swfINSTANCE::kEventEnterFrame, "CLIP_FRAME");
    }
}

// ─── RemoveObject2 ───────────────────────────────────────────────────────────

/** swfCMD_RemoveObject2::Execute @ 0x824085A8 | size: 0x138 */
void swfCMD_RemoveObject2::Execute(swfINSTANCE* instance) {
    constexpr uint16_t kAnyDepth = 0xFFFF;

    const swfINSTANCE* const named = instance->FindChild(m_removeDepth);
    if (named == nullptr) {
        return;
    }
    if (named->m_name != nullptr) {
        swfVALUE oldValue;
        instance->DeleteMember(named->m_name, oldValue);
    }

    swfINSTANCE** link = &instance->m_pFirstChild;
    if (m_removeDepth != kAnyDepth) {
        while (*link != nullptr && (*link)->m_depth != m_removeDepth) {
            link = &(*link)->m_pNextSibling;
        }
    }
    swfINSTANCE* const child = *link;
    if (child == nullptr) {
        return;
    }
    if (g_pSwfFocus == child) {
        child->m_pObject->ChangeButtonState(child, SWF_BUTTON_OVER, SWF_BUTTON_UP);
        g_pSwfFocus = nullptr;
    }
    *link = child->m_pNextSibling;
    child->m_pParent = nullptr;
    child->m_pNextSibling = nullptr;
    delete child;
}

}  // namespace rage
