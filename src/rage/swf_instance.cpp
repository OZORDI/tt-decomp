/**
 * swf_instance.cpp — characters on the stage of a Flash movie
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/grc_texture.hpp"
#include "platform/host_display.hpp"
#include "rage/math/rounded_product.hpp"
#include "rage/swf_internal.hpp"

#include <cfloat>
#include <cmath>
#include <cstring>

extern "C" {
extern int32_t g_mouseX;                                        // @ 0x825F312C
extern int32_t g_mouseY;                                        // @ 0x825F3138
}

uint16_t g_swfMaskDepth = 0;                                    // @ 0x826066CC

namespace rage {

extern uint32_t ComputeHash(const char* text);                  // @ 0x8223A818

constexpr float kPixelsPerTwip = 0.05f;

/** swfINSTANCE::swfINSTANCE @ 0x823FB570 | size: 0x90 */
swfINSTANCE::swfINSTANCE() {}

/** swfINSTANCE::~swfINSTANCE @ 0x823FB670 | size: 0xF0 */
swfINSTANCE::~swfINSTANCE() {
    for (swfINSTANCE* child = m_pFirstChild; child != nullptr;) {
        swfINSTANCE* const next = child->m_pNextSibling;
        delete child;
        child = next;
    }
    delete m_pMembers;
    DeleteEvents();
}

void swfINSTANCE::DeleteEvents() {
    EventNode* node = m_pEvents;
    m_pEvents = nullptr;
    while (node != nullptr) {
        EventNode* const next = node->m_pNext;
        delete node;
        node = next;
    }
}

/** swfINSTANCE::PlaceChild @ 0x823FC908 | size: 0x148 */
swfINSTANCE* swfINSTANCE::PlaceChild(uint16_t depth, uint16_t clipDepth, swfOBJECT* object) {
    swfINSTANCE* child = FindChild(depth);
    if (child == nullptr) {
        child = new swfINSTANCE;
        swfINSTANCE** const link = FindChildLink(depth);
        child->m_pParent = this;
        child->m_depth = depth;
        child->m_clipDepth = clipDepth;
        child->m_pNextSibling = *link;
        *link = child;
    }
    child->SetObject(object);
    return child;
}

/** swfINSTANCE::Mark @ 0x823FED18 | size: 0xD0 */
void swfINSTANCE::Mark() {
    if (m_pNextSibling != nullptr) {
        m_pNextSibling->Mark();
    }
    if (m_pFirstChild != nullptr) {
        m_pFirstChild->Mark();
    }
    if (m_pMembers != nullptr) {
        m_pMembers->Mark();
    }
    if (m_drawState.m_pText != nullptr) {
        m_drawState.m_pText->Mark();
    }
}

// ─── Timeline ────────────────────────────────────────────────────────────────

/** swfINSTANCE::Play @ 0x823FB760 | size: 0x48  also starts the parent of anything but a sprite */
void swfINSTANCE::Play() {
    m_bPlayRequested = true;
    if (m_pParent != nullptr && m_pObject != nullptr && m_pObject->m_type != swfOBJECT::kSprite) {
        m_pParent->Play();
    }
}

/** swfINSTANCE::Stop @ 0x823FB150 | size: 0x10 */
void swfINSTANCE::Stop() {
    m_bStopRequested = true;
}

/** swfINSTANCE::GotoFrame @ 0x823FB7A8 | size: 0xF8 */
void swfINSTANCE::GotoFrame(uint16_t frame, bool execute) {
    if (frame >= static_cast<swfSPRITE*>(m_pObject)->m_frameCount || m_frame == frame) {
        return;
    }
    do {
        ++m_frame;
        if (m_frame >= static_cast<swfSPRITE*>(m_pObject)->m_frameCount) {
            for (swfINSTANCE* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
                child->m_bVisible = false;
            }
            m_frame = 0;
        }
        if (execute) {
            m_pObject->Execute(this);
        } else {
            swfCMD* command = static_cast<swfSPRITE*>(m_pObject)->m_pFrames[m_frame].m_pCommands;
            for (; command != nullptr; command = command->m_pNext) {
                command->ExecuteSkipped(this);
            }
        }
    } while (m_frame != frame);
}

/** swfINSTANCE::NextFrame @ 0x823FB8A0 | size: 0x80 */
void swfINSTANCE::NextFrame(bool execute) {
    const int frameCount = static_cast<swfSPRITE*>(m_pObject)->m_frameCount;
    const uint16_t frame = m_frame + 1 < frameCount ? static_cast<uint16_t>(m_frame + 1) : 0;
    const bool wasPlaying = m_bPlaying;
    m_bPlaying = true;
    GotoFrame(frame, execute);
    m_bPlaying = wasPlaying;
}

/** swfINSTANCE::PrevFrame @ 0x823FB920 | size: 0x50 */
void swfINSTANCE::PrevFrame() {
    if (m_frame == 0) {
        GotoFrame(static_cast<uint16_t>(static_cast<swfSPRITE*>(m_pObject)->m_frameCount - 1), false);
    } else {
        GotoFrame(static_cast<uint16_t>(m_frame - 1), false);
    }
}

/** swfINSTANCE::Update @ 0x823FD078 | size: 0x2A8 */
void swfINSTANCE::Update() {
    if (m_pOnEnterFrame != nullptr) {
        m_pOnEnterFrame->Call(0, nullptr, this, nullptr);
    }
    m_pObject->Execute(this);

    if (g_pSwfFocus == this) {
        if (g_pSwfInput->IsKeyPressed(swfINPUT::kKeyEnter)) {
            m_pObject->ChangeButtonState(this, SWF_BUTTON_OVER, SWF_BUTTON_DOWN);
        } else if (g_pSwfInput->IsKeyReleased(swfINPUT::kKeyEnter)) {
            m_pObject->ChangeButtonState(this, SWF_BUTTON_DOWN, SWF_BUTTON_OVER);
        }
    }

    if (m_pOnRelease != nullptr && g_pSwfInput->IsKeyReleased(swfINPUT::kKeySpace)) {
        const float mouseX = static_cast<float>(g_mouseX);
        const float mouseY = static_cast<float>(g_mouseY);
        float left = 0.0f;
        float top = 0.0f;
        const float width = GetWidth(&left);
        const float height = GetHeight(&top);
        m_drawState.UpdateMatrix();
        // Compares with two corners of the parent's space, not of the screen.
        const swfMATRIX& matrix = m_drawState.m_localMatrix;
        const float right = left + width;
        const float bottom = top + height;
        if (mouseX >= matrix.m_c * top + matrix.m_a * left + matrix.m_x &&
            mouseX <= matrix.m_c * bottom + matrix.m_a * right + matrix.m_x &&
            mouseY >= matrix.m_b * left + matrix.m_d * top + matrix.m_y &&
            mouseY <= matrix.m_d * bottom + matrix.m_b * right + matrix.m_y) {
            m_pOnRelease->Call(0, nullptr, this, nullptr);
        }
    }

    for (swfINSTANCE* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        child->Update();
    }
}

// ─── Events ──────────────────────────────────────────────────────────────────

/** swfINSTANCE::SetEventHandlers @ 0x823FD320 | size: 0xC8 */
void swfINSTANCE::SetEventHandlers(uint32_t eventFlags, swfEVENTHANDLER* handlers, int count) {
    if (count <= 0 || handlers == nullptr) {
        return;
    }
    DeleteEvents();
    m_eventFlags = eventFlags;
    for (int i = count - 1; i >= 0; --i) {
        m_pEvents = new EventNode{&handlers[i], m_pEvents};
    }
}

/** swfINSTANCE::FireEvent @ 0x823FD3E8 | size: 0x68 */
void swfINSTANCE::FireEvent(uint32_t events, const char* /*name*/) {
    for (const EventNode* node = m_pEvents; node != nullptr; node = node->m_pNext) {
        if ((node->m_pHandler->m_events & events) != 0) {
            node->m_pHandler->m_pActions->Run(this);
        }
    }
}

// ─── Focus ───────────────────────────────────────────────────────────────────

constexpr int kMaxFocusCandidates = 32;
static int s_focusCandidateCount = 0;                           // @ 0x8260484C
static int s_selectedCandidate = 0;                             // @ 0x82604C64
static swfINSTANCE* s_focusCandidates[kMaxFocusCandidates];     // @ 0x82604C68

/** swfINSTANCE::CollectFocusCandidates @ 0x823FCA50 | size: 0x118 */
void swfINSTANCE::CollectFocusCandidates() {
    const bool parentPlays = m_pParent != nullptr && m_pParent->m_bPlaying;
    if (m_bCanFocus && !parentPlays && m_pObject->CanFocus() && s_focusCandidateCount < kMaxFocusCandidates) {
        if (g_pSwfFocus == this) {
            s_selectedCandidate = s_focusCandidateCount;
        }
        s_focusCandidates[s_focusCandidateCount] = this;
        ++s_focusCandidateCount;
    } else if (g_pSwfFocus == this) {
        m_pObject->ChangeButtonState(this, SWF_BUTTON_OVER, SWF_BUTTON_UP);
        g_pSwfFocus = nullptr;
    }

    for (swfINSTANCE* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        child->CollectFocusCandidates();
    }
}

/**
 * The closest candidate in one direction, or `current` if there is none.
 * Across the direction it may be at most `tolerance` away.
 */
static int FindNextCandidate(int current, float swfMATRIX::*along, float swfMATRIX::*across, bool forward,
                             float tolerance) {
    const swfMATRIX& from = s_focusCandidates[current]->m_drawState.m_worldMatrix;
    int best = current;
    float bestDistance = 99999.0f;
    for (int i = 0; i < s_focusCandidateCount; ++i) {
        const swfMATRIX& matrix = s_focusCandidates[i]->m_drawState.m_worldMatrix;
        if (i == current) {
            continue;
        }
        if (forward ? matrix.*along < from.*along : matrix.*along > from.*along) {
            continue;
        }
        const float distance = fabsf(matrix.*along - from.*along);
        if (fabsf(matrix.*across - from.*across) < tolerance && distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
    }
    return best;
}

/** swfINSTANCE::UpdateFocus @ 0x823FCB68 | size: 0x510 */
void swfINSTANCE::UpdateFocus() {
    constexpr float kColumnTolerance = 60.0f;                   // @ 0x825C4948
    constexpr float kRowTolerance = 10.0f;                      // @ 0x825C8A50

    if (swfINPUT::IsKeyDown(swfINPUT::kKeyEnter)) {
        return;
    }

    s_focusCandidateCount = 0;
    s_selectedCandidate = -1;
    CollectFocusCandidates();

    if (s_selectedCandidate == -1) {
        if (s_focusCandidateCount == 0) {
            return;
        }
        // Start with the candidate nearest to the top left corner.
        s_selectedCandidate = 0;
        const swfMATRIX& first = s_focusCandidates[0]->m_drawState.m_worldMatrix;
        float bestDistance = first.m_y * 2.0f + first.m_x;
        for (int i = 1; i < s_focusCandidateCount; ++i) {
            const swfMATRIX& matrix = s_focusCandidates[i]->m_drawState.m_worldMatrix;
            const float distance = matrix.m_y * 2.0f + matrix.m_x;
            if (distance < bestDistance) {
                bestDistance = distance;
                s_selectedCandidate = i;
            }
        }
        swfINSTANCE* const selected = s_focusCandidates[s_selectedCandidate];
        selected->m_pObject->ChangeButtonState(selected, SWF_BUTTON_UP, SWF_BUTTON_OVER);
        g_pSwfFocus = s_focusCandidates[s_selectedCandidate];
        return;
    }

    const int previous = s_selectedCandidate;
    int next;
    if (g_pSwfInput->IsKeyPressed(swfINPUT::kKeyDown)) {
        next = FindNextCandidate(previous, &swfMATRIX::m_y, &swfMATRIX::m_x, true, kColumnTolerance);
    } else if (g_pSwfInput->IsKeyPressed(swfINPUT::kKeyUp)) {
        next = FindNextCandidate(previous, &swfMATRIX::m_y, &swfMATRIX::m_x, false, kColumnTolerance);
    } else if (g_pSwfInput->IsKeyPressed(swfINPUT::kKeyRight)) {
        next = FindNextCandidate(previous, &swfMATRIX::m_x, &swfMATRIX::m_y, true, kRowTolerance);
    } else if (g_pSwfInput->IsKeyPressed(swfINPUT::kKeyLeft)) {
        next = FindNextCandidate(previous, &swfMATRIX::m_x, &swfMATRIX::m_y, false, kRowTolerance);
    } else {
        return;
    }
    s_selectedCandidate = next;
    if (next == previous) {
        return;
    }

    swfINSTANCE* const from = s_focusCandidates[previous];
    from->m_pObject->ChangeButtonState(from, SWF_BUTTON_OVER, SWF_BUTTON_UP);
    swfINSTANCE* const to = s_focusCandidates[s_selectedCandidate];
    to->m_pObject->ChangeButtonState(to, SWF_BUTTON_UP, SWF_BUTTON_OVER);
    g_pSwfFocus = s_focusCandidates[s_selectedCandidate];
}

// ─── Drawing ─────────────────────────────────────────────────────────────────

/** swfINSTANCE::Draw @ 0x823FD450 | size: 0x438 */
void swfINSTANCE::Draw(const swfDRAWSTATE& parent) {
    if (!m_bVisible) {
        return;
    }

    const float oldX = m_drawState.m_worldMatrix.m_x;
    const float oldY = m_drawState.m_worldMatrix.m_y;
    if (m_drawState.m_bMatrixChanged) {
        m_drawState.UpdateMatrix();
    }
    m_drawState.m_worldMatrix.SetProduct(m_drawState.m_localMatrix, parent.m_worldMatrix);
    m_drawState.m_bTextureSet = parent.m_bTextureSet;
    m_drawState.m_worldColor.SetProduct(m_drawState.m_localColor, parent.m_worldColor, parent.GetRgb(),
                                        parent.m_color[3]);
    if (m_drawState.IsHidden()) {
        return;
    }

    if (m_drawState.m_pTexture != nullptr) {
        grcState_SetTexture(0, 0, m_drawState.m_pTexture);
        grcState_FlushIfNeeded();
        m_drawState.m_bTextureSet = true;
    }

    // A mask goes into the depth buffer only. It covers the depths up to m_clipDepth.
    if (m_clipDepth != 0) {
        grcClear(false, 0, true, 1.0f, 0);
        grcSetState(grcsColorWrite, 0);
        grcSetState(grcsDepthFunc, grccfLessEqual);
        g_swfMaskDepth = static_cast<uint16_t>(GetTotalDepth() + m_clipDepth);
    }

    if (m_drawState.m_drawCallback >= 0 && g_pSwfContext->m_drawCallback.m_kind != netCallback::kNone) {
        g_pSwfContext->m_drawCallback.Invoke(&m_drawState.m_drawCallback);
    }

    const int32_t oldState = g_grcState[grcsDepthFunc];
    if (m_drawState.m_bSeamFix) {
        grcSetState(grcsDepthFunc, grccfLess);
    }

    if (m_pFirstChild != nullptr) {
        for (swfINSTANCE* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
            child->Draw(m_drawState);
        }
    } else {
        if (g_swfMaskDepth != 0 && GetTotalDepth() > g_swfMaskDepth) {
            grcSetState(grcsDepthFunc, grccfLessEqual);
            g_swfMaskDepth = 0;
        }
        if (!m_drawState.IsHidden()) {
            swfBUTTONSTATE state = SWF_BUTTON_UP;
            if (g_pSwfFocus == this) {
                state = swfINPUT::IsKeyDown(swfINPUT::kKeyEnter) ? SWF_BUTTON_DOWN : SWF_BUTTON_OVER;
            }
            hostDisplay_BeginFlashObject(*m_pObject, m_drawState);
            m_pObject->Draw(m_drawState, state);
            hostDisplay_EndFlashObject();
        }
        const bool moved = m_drawState.m_worldMatrix.m_x != oldX || m_drawState.m_worldMatrix.m_y != oldY;
        m_bCanFocus = m_drawState.m_worldColor.m_multiply[3] == 0x40 && !moved;
    }

    if (m_drawState.m_bSeamFix) {
        grcSetState(grcsDepthFunc, oldState);
    }
    if (m_clipDepth != 0) {
        grcSetState(grcsColorWrite, 15);
        grcSetState(grcsDepthFunc, grccfGreaterEqual);
    }
}

static void Extend(float start, float size, float* minimum, float* maximum) {
    if (start < *minimum) {
        *minimum = start;
    }
    if (start + size > *maximum) {
        *maximum = start + size;
    }
}

/** swfINSTANCE::GetWidth @ 0x823FEF98 | size: 0x140  ignores the matrices of the children */
float swfINSTANCE::GetWidth(float* left) {
    float minimum = FLT_MAX;
    float maximum = -FLT_MAX;
    if (const swfRECT* const bounds = m_pObject->GetBounds()) {
        Extend(RoundedProduct(static_cast<float>(bounds->m_left), kPixelsPerTwip),
               RoundedProduct(static_cast<float>(bounds->m_right - bounds->m_left), kPixelsPerTwip), &minimum, &maximum);
    }
    for (swfINSTANCE* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        float start;
        const float size = child->GetWidth(&start);
        Extend(start, size, &minimum, &maximum);
    }
    if (minimum == FLT_MAX || maximum == -FLT_MAX) {
        return 0.0f;
    }
    if (left != nullptr) {
        *left = minimum;
    }
    return maximum - minimum;
}

/** swfINSTANCE::GetHeight @ 0x823FF0D8 | size: 0x140  asks the children for their width, not their height */
float swfINSTANCE::GetHeight(float* top) {
    float minimum = FLT_MAX;
    float maximum = -FLT_MAX;
    if (const swfRECT* const bounds = m_pObject->GetBounds()) {
        Extend(RoundedProduct(static_cast<float>(bounds->m_top), kPixelsPerTwip),
               RoundedProduct(static_cast<float>(bounds->m_bottom - bounds->m_top), kPixelsPerTwip), &minimum, &maximum);
    }
    for (swfINSTANCE* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        float start;
        const float size = child->GetWidth(&start);
        Extend(start, size, &minimum, &maximum);
    }
    if (minimum == FLT_MAX || maximum == -FLT_MAX) {
        return 0.0f;
    }
    if (top != nullptr) {
        *top = minimum;
    }
    return maximum - minimum;
}

// ─── Members ─────────────────────────────────────────────────────────────────

/** swfINSTANCE::GetMemberCount @ 0x823FB160 | size: 0x28 */
int swfINSTANCE::GetMemberCount() {
    return m_pMembers != nullptr ? m_pMembers->GetMemberCount() : 0;
}

/** swfINSTANCE::GetMemberByIndex @ 0x823FBF98 | size: 0x28 */
bool swfINSTANCE::GetMemberByIndex(int index, char* name, swfVALUE* value) {
    return m_pMembers != nullptr ? m_pMembers->GetMemberByIndex(index, name, value) : false;
}

/** swfINSTANCE::GetMember @ 0x823FB970 | size: 0x628 */
bool swfINSTANCE::GetMember(const swfVALUE& name, swfVALUE& value) {
    const char* const text = name.ToString(g_swfStringBuffer, kSwfStringBufferSize);
    if (strcmp(text, "this") == 0) {
        value = swfVALUE(this);
        return true;
    }
    if (strcmp(text, "_root") == 0) {
        value = swfVALUE(g_pSwfRoot);
        return true;
    }
    if (strcmp(text, "_global") == 0) {
        value = swfVALUE(g_pSwfGlobal);
        return true;
    }
    if (strcmp(text, "textColor") == 0) {
        value = swfVALUE(static_cast<int32_t>(m_drawState.GetRgb()));
        return true;
    }
    if (strcmp(text, "_parent") == 0) {
        value = swfVALUE(m_pParent != nullptr ? m_pParent : this);
        return true;
    }
    if (strcmp(text, "onEnterFrame") == 0) {
        value = swfVALUE(m_pOnEnterFrame);
        return true;
    }
    if (strcmp(text, "_name") == 0) {
        value = swfVALUE(m_name);
        return true;
    }

    value.m_type = SWF_VALUE_FLOAT;
    if (strcmp(text, "_x") == 0) {
        value.m_float = m_drawState.m_x;
        return true;
    }
    if (strcmp(text, "_y") == 0) {
        value.m_float = m_drawState.m_y;
        return true;
    }
    if (strcmp(text, "_width") == 0) {
        value.m_float = GetWidth(nullptr);
        return true;
    }
    if (strcmp(text, "_height") == 0) {
        value.m_float = GetHeight(nullptr);
        return true;
    }
    if (strcmp(text, "_xscale") == 0) {
        value.m_float = m_drawState.m_scaleX;
        return true;
    }
    if (strcmp(text, "_yscale") == 0) {
        value.m_float = m_drawState.m_scaleY;
        return true;
    }
    if (strcmp(text, "_alpha") == 0) {
        value.m_float = static_cast<float>(m_drawState.m_color[3]) * 100.0f * (1.0f / 255.0f);
        return true;
    }
    if (strcmp(text, "_rotation") == 0) {
        value.m_float = m_drawState.m_rotation;
        return true;
    }

    if (m_pObject->GetMember(text, value)) {
        return true;
    }
    if (m_pMembers != nullptr && m_pMembers->GetMember(swfVALUE(text), value)) {
        return true;
    }
    // Drops the old members, if there are any, without deleting them.
    m_pMembers = new swfSCRIPTOBJECT;
    return m_pMembers->GetMember(swfVALUE(text), value);
}

/** swfINSTANCE::SetMember @ 0x823FC1A8 | size: 0x5F0 */
bool swfINSTANCE::SetMember(const swfVALUE& name, const swfVALUE& value) {
    const char* const text = name.ToString(g_swfStringBuffer, kSwfStringBufferSize);
    if (strcmp(text, "_x") == 0) {
        m_drawState.m_x = value.ToFloat();
        m_drawState.m_bMatrixChanged = true;
        return true;
    }
    if (strcmp(text, "_y") == 0) {
        m_drawState.m_y = value.ToFloat();
        m_drawState.m_bMatrixChanged = true;
        return true;
    }
    if (strcmp(text, "_xscale") == 0) {
        m_drawState.m_scaleX = value.ToFloat();
        m_drawState.m_bMatrixChanged = true;
        return true;
    }
    if (strcmp(text, "_yscale") == 0) {
        m_drawState.m_scaleY = value.ToFloat();
        m_drawState.m_bMatrixChanged = true;
        return true;
    }
    if (strcmp(text, "text") == 0) {
        char buffer[256];
        const char* const newText = value.ToString(buffer, sizeof(buffer));
        if (m_drawState.m_pText != nullptr) {
            m_drawState.m_pText->Free();
        }
        m_drawState.m_pText = swfSTRING::Create(newText);
        return true;
    }
    if (strcmp(text, "_alpha") == 0) {
        m_drawState.m_color[3] = static_cast<uint8_t>(value.ToInt() * 255 / 100);
        return true;
    }
    if (strcmp(text, "textColor") == 0) {
        const int color = value.ToInt();
        m_drawState.m_color[0] = static_cast<uint8_t>(color >> 16);
        m_drawState.m_color[1] = static_cast<uint8_t>(color >> 8);
        m_drawState.m_color[2] = static_cast<uint8_t>(color);
        return true;
    }
    if (strcmp(text, "_rotation") == 0) {
        m_drawState.m_rotation = static_cast<float>(fmod(value.ToFloat(), 360.0));
        m_drawState.m_bMatrixChanged = true;
        return true;
    }
    if (strcmp(text, "__texturename") == 0) {
        m_drawState.m_pTexture = g_pGrcTextureFactory->LookupReference(value.m_string);
        return true;
    }
    if (strcmp(text, "__drawcallback") == 0) {
        m_drawState.m_drawCallback = value.ToInt();
        return true;
    }
    if (strcmp(text, "_seamFix") == 0) {
        m_drawState.m_bSeamFix = value.ToInt() > 0;
        return true;
    }
    if (strcmp(text, "onEnterFrame") == 0) {
        m_pOnEnterFrame = value.ToObject();
        return true;
    }
    if (strcmp(text, "onRelease") == 0) {
        m_pOnRelease = value.ToObject();
        return true;
    }

    if (m_pObject->SetMember(text, value)) {
        return true;
    }
    if (m_pMembers == nullptr) {
        m_pMembers = new swfSCRIPTOBJECT;
    }
    return m_pMembers->SetMember(name, value);
}

/** swfINSTANCE::DeleteMember @ 0x823FC798 | size: 0xB0 */
void swfINSTANCE::DeleteMember(const char* name, swfVALUE& oldValue) {
    GetMember(swfVALUE(name), oldValue);
    if (strcmp(name, "onEnterFrame") == 0) {
        m_pOnEnterFrame = nullptr;
    } else if (m_pMembers != nullptr) {
        m_pMembers->DeleteMember(name, oldValue);
    }
}

// ─── Methods ─────────────────────────────────────────────────────────────────

/** swfINSTANCE::CallMethod @ 0x823FE500 | size: 0x3D0 */
void swfINSTANCE::CallMethod(const char* name, int argumentCount, swfVALUE* arguments, swfVALUE& result) {
    if (strcmp(name, "gotoAndPlay") == 0) {
        if (!m_bPlaying) {
            GotoFrame(static_cast<uint16_t>(arguments[0].ToInt() - 1), false);
            Play();
        }
    } else if (strcmp(name, "gotoAndStop") == 0) {
        GotoFrame(static_cast<uint16_t>(arguments[0].ToInt() - 1), false);
        Stop();
    } else if (strcmp(name, "play") == 0) {
        Play();
    } else if (strcmp(name, "stop") == 0) {
        Stop();
    } else if (strcmp(name, "nextFrame") == 0) {
        NextFrame(false);
    } else if (strcmp(name, "prevFrame") == 0) {
        PrevFrame();
    } else if (strcmp(name, "getBytesLoaded") == 0) {
        result = swfVALUE(0);
    } else if (strcmp(name, "getBytesTotal") == 0) {
        result = swfVALUE(0);
    } else if (strcmp(name, "attachMovie") == 0) {
        char buffer[64];
        result.m_type = SWF_VALUE_OBJECT;
        swfBASE* const members = arguments[3].ToObject();
        const int depth = arguments[2].ToInt();
        const char* const instanceName = arguments[1].ToString(buffer, sizeof(buffer));
        result.m_object = AttachMovie(arguments[0].m_string, instanceName, depth, members);
    } else {
        CallGlobalMethod(name, argumentCount, arguments, result);
    }
}

/** swfINSTANCE::CallGlobalMethod @ 0x823FE8D0 | size: 0x158 */
void swfINSTANCE::CallGlobalMethod(const char* name, int argumentCount, swfVALUE* arguments, swfVALUE& result) {
    if (const swfVALUE* const builtin = g_pSwfBuiltins->Find(name)) {
        result = swfVALUE(static_cast<swfBASE*>(nullptr));
        builtin->m_native(this, argumentCount, arguments, &result);
        return;
    }

    swfVALUE member;
    const swfVALUE* const movieClip = g_pSwfBuiltins->Find("MovieClip");
    if (movieClip != nullptr && movieClip->m_object->GetMember(swfVALUE("prototype"), member) &&
        member.m_object->GetMember(swfVALUE(name), member)) {
        result = swfVALUE(static_cast<swfBASE*>(nullptr));
        member.m_object->Call(argumentCount, arguments, this, nullptr);
    } else {
        rage_DebugLog("GlobalMethod %s does not exist!\n", name);
    }
}

/** Index of an exported character, or 0. */
uint16_t swfEXPORTMAP::Find(const char* name) const {
    if (m_bucketCount != 0) {
        for (const Entry* entry = m_ppBuckets[ComputeHash(name) % m_bucketCount]; entry != nullptr;
             entry = entry->m_pNext) {
            if (strcmp(name, entry->m_name) == 0) {
                return entry->m_objectId;
            }
        }
    }
    return 0;
}

/** swfINSTANCE::AttachMovie @ 0x823FEDE8 | size: 0x1B0 */
swfINSTANCE* swfINSTANCE::AttachMovie(const char* exportName, const char* instanceName, int depth,
                                      swfBASE* members) {
    swfOBJECT* const object = g_pSwfFile->m_ppObjects[g_pSwfFile->m_exports.Find(exportName)];
    if (object == nullptr) {
        rage_DebugLog("Unable to find dictionary object: %s", exportName);
        return nullptr;
    }

    swfINSTANCE* const child = PlaceChild(static_cast<uint16_t>(depth + 1), 0, object);
    child->m_name = swfInternName(instanceName);
    const int memberCount = members->GetMemberCount();
    for (int i = 0; i < memberCount; ++i) {
        char name[64];
        swfVALUE value;
        members->GetMemberByIndex(i, name, &value);
        child->SetMember(swfVALUE(swfInternName(name)), value);
    }
    child->m_bVisible = true;
    return child;
}

}  // namespace rage
