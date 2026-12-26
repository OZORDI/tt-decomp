/**
 * swf_file.cpp — a loaded Flash file, its sprites and their frames
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/swf_internal.hpp"

#include <new>
#include <strings.h>

#include "game/camera/camera_viewport.hpp"
#include "platform/resource_arrays.hpp"

extern void* g_pHudOverlay;                                     // @ 0x825EBAA0  cameraViewport* that is being drawn

float g_swfScreenScaleX = 0.0f;                                 // @ 0x82602824
float g_swfScreenScaleY = 0.0f;                                 // @ 0x8260283C

namespace rage {

// ─── Frames ──────────────────────────────────────────────────────────────────

/** Turns the image of a command into an object. Name from its debug text. Expanded inline in the original. */
inline void swfCMD::Fixup(const datResourceMap& map, swfCMD* image) {
    switch (image->m_type) {
    case kPlaceObject2:
        new (image) swfCMD_PlaceObject2(map);
        break;
    case kPlaceObject2ClipEvent:
        new (image) swfCMD_PlaceObject2ClipEvent(map);
        break;
    case kRemoveObject2:
        new (image) swfCMD_RemoveObject2(map);
        break;
    case kDoAction:
        new (image) swfCMD_DoAction(map);
        break;
    case kDoInitAction:
        new (image) swfCMD_DoInitAction(map);
        break;
    default:
        rage_DebugLog("swfCMD::Fixup - unknown type %d", image->m_type);
        break;
    }
}

/** swfFRAME::swfFRAME @ 0x82405E90 | size: 0x178 */
swfFRAME::swfFRAME(const datResourceMap& map) {
    for (swfCMD** link = &m_pCommands; *link != nullptr; link = &(*link)->m_pNext) {
        map.Fix(*link);
        swfCMD::Fixup(map, *link);
    }
}

/** swfFRAME::~swfFRAME @ 0x82405E38 | size: 0x58 */
swfFRAME::~swfFRAME() {
    swfCMD* command = m_pCommands;
    while (command != nullptr) {
        swfCMD* const next = command->m_pNext;
        delete command;
        command = next;
    }
}

// ─── Sprites ─────────────────────────────────────────────────────────────────

/** swfSPRITE::swfSPRITE @ 0x82403758 | size: 0xA0 */
swfSPRITE::swfSPRITE(const datResourceMap& map) {
    const int frameCount = m_frameCount;
    if (m_pFrames != nullptr) {
        map.Fix(m_pFrames);
        for (int i = 0; i < frameCount; ++i) {
            new (&m_pFrames[i]) swfFRAME(map);
        }
    }
}

/** swfSPRITE::~swfSPRITE @ 0x824035B0 | size: 0x78 */
swfSPRITE::~swfSPRITE() {
    hostResource_DeleteArray(m_pFrames, m_frameCount);
}

/** swfSPRITE::Execute @ 0x82403628 | size: 0x130 */
void swfSPRITE::Execute(swfINSTANCE* instance) {
    m_pInstance = instance;
    if (instance->m_bPlaying) {
        instance->FireEvent(swfINSTANCE::kEventEnterFrame, "CLIP_FRAME");
        for (swfCMD* command = m_pFrames[instance->m_frame].m_pCommands; command != nullptr;
             command = command->m_pNext) {
            command->Execute(instance);
        }
    } else {
        for (swfCMD* command = m_pFrames[instance->m_frame].m_pCommands; command != nullptr;
             command = command->m_pNext) {
            command->ExecuteStopped(instance);
        }
    }

    // The actions only ask for a change, which happens after the frame.
    if (instance->m_bStopRequested) {
        instance->m_bPlaying = false;
        instance->m_bStopRequested = false;
    }
    if (instance->m_bPlayRequested) {
        instance->m_bPlayRequested = false;
        instance->m_bPlaying = true;
    }
    if (instance->m_bPlaying) {
        instance->NextFrame(false);
    }
}

// ─── Characters ──────────────────────────────────────────────────────────────

/** swfOBJECT::Fixup @ 0x824037F8 | size: 0x178; name from its debug text */
void swfOBJECT::Fixup(const datResourceMap& map, swfOBJECT* image) {
    switch (image->m_type) {
    case kShape:
        new (image) swfSHAPE(map);
        break;
    case kSprite:
        new (image) swfSPRITE(map);
        break;
    case kButton:
        new (image) swfBUTTON(map);
        break;
    case kBitmap:
        new (image) swfBITMAP(map);
        break;
    case kFont:
        new (image) swfFONT(map);
        break;
    case kText:
        new (image) swfTEXT(map);
        break;
    case kEditText:
        new (image) swfEDITTEXT(map);
        break;
    default:
        rage_DebugLog("swfOBJECT::Fixup - unknown type %d", image->m_type);
        break;
    }
}

// ─── Exported names ──────────────────────────────────────────────────────────

/** swfEXPORTMAP::swfEXPORTMAP @ 0x823FA0B0 | size: 0x130 */
swfEXPORTMAP::swfEXPORTMAP(const datResourceMap& map) {
    map.Fix(m_ppBuckets);
    for (int i = 0; i < m_bucketCount; ++i) {
        map.Fix(m_ppBuckets[i]);
        for (Entry* entry = m_ppBuckets[i]; entry != nullptr; entry = entry->m_pNext) {
            map.Fix(entry->m_pNext);
            map.Fix(entry->m_name);
        }
    }
}

/** swfEXPORTMAP::~swfEXPORTMAP @ 0x8234C0E0 | size: 0x128 */
swfEXPORTMAP::~swfEXPORTMAP() {
    for (int i = 0; i < m_bucketCount; ++i) {
        Entry* entry = m_ppBuckets[i];
        while (entry != nullptr) {
            Entry* const next = entry->m_pNext;
            ::operator delete(const_cast<char*>(entry->m_name));
            ::operator delete(entry);
            entry = next;
        }
    }
    ::operator delete(m_ppBuckets);
    m_ppBuckets = nullptr;
    m_bucketCount = 0;
    m_entryCount = 0;
}

// ─── File ────────────────────────────────────────────────────────────────────

/** swfFILE::swfFILE @ 0x823F9EA0 | size: 0x110 */
swfFILE::swfFILE(const datResourceMap& map) : swfSPRITE(map), m_exports(map) {
    map.Fix(m_ppObjects);
    for (int i = 1; i < m_objectCount; ++i) {
        if (m_ppObjects[i] != nullptr) {
            map.Fix(m_ppObjects[i]);
            swfOBJECT::Fixup(map, m_ppObjects[i]);
        }
    }
    swfForgetNames();
}

/** swfFILE::~swfFILE @ 0x823F8BE0 | size: 0xE0 */
swfFILE::~swfFILE() {
    for (int i = 0; i < m_objectCount; ++i) {
        delete m_ppObjects[i];
    }
    ::operator delete(m_ppObjects);
}

/** swfFILE::Draw @ 0x823F9CA8 | size: 0x120 */
void swfFILE::Draw(swfINSTANCE* root, swfINSTANCE* focus) {
    const auto* const viewport = static_cast<const cameraViewport*>(g_pHudOverlay);
    g_pSwfFile = this;
    g_pSwfFocus = focus;
    g_swfScreenScaleX = static_cast<float>(static_cast<int>(viewport->m_width * viewport->m_window.m_width)) / m_width;
    g_swfScreenScaleY = static_cast<float>(static_cast<int>(viewport->m_height * viewport->m_window.m_height)) / m_height;

    const swfDRAWSTATE state;
    root->Draw(state);

    g_swfScreenScaleX = 0.0f;
    g_swfScreenScaleY = 0.0f;
    g_pSwfFile = nullptr;
    g_pSwfFocus = nullptr;
}

/** swfFILE::MeasureText @ 0x823F9DC8 | size: 0xD8 */
float swfFILE::MeasureText(const char* fontName, float size, const char* text) {
    constexpr float kNoLimit = 1000000.0f;
    for (int i = 0; i < m_objectCount; ++i) {
        swfOBJECT* const object = m_ppObjects[i];
        if (object == nullptr || object->m_type != kFont) {
            continue;
        }
        const swfFONT& font = *static_cast<swfFONT*>(object);
        if (strcasecmp(font.m_name, fontName) == 0) {
            bool endsParagraph;
            int length;
            const float width = swfFONT::MeasureLine(text, font, kNoLimit, &endsParagraph, &length);
            return width * (1.0f / 1024.0f) * size;
        }
    }
    rage_DebugLog("Couldn't find font with which we are trying to measure a string.");
    return 0.0f;
}

}  // namespace rage
