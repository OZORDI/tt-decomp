/**
 * anim_library.hpp — animations by name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "../rage/data/xml_field_types.hpp"

namespace rage {
struct crAnimation;
}
using rage::crAnimation;
class atStringMap;

/** Finds clips by name and loads them from the folder of the current character. */
struct AnimLibrary {
    const char* m_pFolder;      // +0x00  tried before the folder "default"
    atStringMap* m_pClips;      // +0x04  the clips that are loaded

    crAnimation* Find(const char* name, bool loadedOnly);  // @ 0x820C8958
};

extern AnimLibrary* g_pAnimLibrary;     // @ 0x82606328

XML_FIELD_TYPE(xmlNodeStructAnimHashEntry);         // [vtable @ 0x82027D80]  crAnimation*
XML_FIELD_TYPE(xmlNodeStructAnimHashEntryArray);    // [vtable @ 0x82027D94]  array of crAnimation*

extern const xmlNodeStructAnimHashEntry      g_clipFieldType;       // @ 0x825C9FA0
extern const xmlNodeStructAnimHashEntryArray g_clipArrayFieldType;  // @ 0x825C9FA4
