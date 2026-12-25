/**
 * anim_library.cpp — animations by name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "anim_library.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "../rage/animation/anim_frame.hpp"
#include "../rage/data/at_string_map.hpp"
#include "rage/fiAssetManager.hpp"

extern "C" char* rage_snprintf(char* text, size_t size, const char* format, ...);     // @ 0x820C0B40
extern "C" void* rage_Alloc(uint32_t byteCount);        // @ 0x820DEC88
extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, no-op in the shipped game
extern AnimClip* crAnimation_Construct(const char* name, int openFlag, int ignoredFlag);  // @ 0x82248F98  loads a clip

AnimLibrary* g_pAnimLibrary = nullptr;                      // @ 0x82606328
const xmlNodeStructAnimHashEntry g_clipFieldType;           // @ 0x825C9FA0
const xmlNodeStructAnimHashEntryArray g_clipArrayFieldType; // @ 0x825C9FA4

namespace {

constexpr int kFieldTextSize = 0x400;

/** Loads a clip if folder/fileName.anim exists. Expanded inline in the original. */
AnimClip* LoadFrom(const char* folder, const char* fileName, const char* name) {
    AnimClip* clip = nullptr;
    fiAssetManager_PushFolder(&g_assetManager, folder);
    if (fiAssetManager_Exists(&g_assetManager, fileName, "anim")) {
        clip = crAnimation_Construct(name, 1, 0);
    }
    --g_assetManager.m_folderDepth;
    return clip;
}

struct ClipArray {
    AnimClip** m_ppClips;   // +0x00
    uint16_t m_count;       // +0x04
    uint16_t m_capacity;    // +0x06
};

bool IsSeparator(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

int CountWords(const char* text) {
    int count = 0;
    bool wasSeparator = true;
    for (; *text != '\0'; ++text) {
        const bool isSeparator = IsSeparator(*text);
        if (!isSeparator && wasSeparator) {
            ++count;
        }
        wasSeparator = isSeparator;
    }
    return count;
}

}  // namespace

/**
 * AnimLibrary::Find @ 0x820C8958 | size: 0x168
 *
 * A clip that is not loaded yet is loaded, unless `loadedOnly` is set. The
 * original has a fourth parameter that it does not use.
 */
AnimClip* AnimLibrary::Find(const char* name, bool loadedOnly) {
    AnimClip* clip = static_cast<AnimClip*>(m_pClips->Find(name));
    if (clip != nullptr || loadedOnly) {
        return clip;
    }

    char fileName[64];
    rage_snprintf(fileName, sizeof(fileName), "%s", name);
    if (char* const extension = strrchr(fileName, '.')) {
        *extension = '\0';
    }
    clip = LoadFrom(m_pFolder, fileName, name);
    if (clip == nullptr) {
        clip = LoadFrom("default", fileName, name);
    }
    if (clip == nullptr) {
        rage_DebugLog("Could not load %s/%s or %s/%s", m_pFolder, name, "default", name);
        return nullptr;
    }
    m_pClips->Insert(name, clip);
    return clip;
}

// ─────────────────────────────────────────────────────────────────────────────
// XML fields. The text is one name, or names separated by spaces or line ends.
// ─────────────────────────────────────────────────────────────────────────────

/** @ 0x820C8AC0 | size: 0x88 */
bool xmlNodeStructAnimHashEntry::Load(void* field, const char* text) const {
    if (field == nullptr) {
        return false;
    }
    AnimClip* const clip = g_pAnimLibrary->Find(text, true);
    *static_cast<AnimClip**>(field) = clip;
    if (text != nullptr && text[0] != '\0' && clip == nullptr) {
        rage_DebugLog("Could not find animation '%s' in hashtable.  Please check %s.ans for errors.",
                      text, g_pAnimLibrary->m_pFolder);
        return false;
    }
    return true;
}

/** @ 0x820C8B48 | size: 0x38 */
void xmlNodeStructAnimHashEntry::Save(char* text, const void* field) const {
    const AnimClip* const* const clip = static_cast<const AnimClip* const*>(field);
    if (clip != nullptr && *clip != nullptr) {
        rage_snprintf(text, 0x100, "%s", (*clip)->m_name);
    } else {
        text[0] = '\0';
    }
}

/**
 * @ 0x820C8B80 | size: 0x188
 *
 * Unknown clips are stored as null. As in the original, the array has to be
 * empty before.
 */
bool xmlNodeStructAnimHashEntryArray::Load(void* field, const char* text) const {
    auto* const array = static_cast<ClipArray*>(field);
    if (array == nullptr || text == nullptr || text[0] == '\0') {
        return false;
    }
    const int count = CountWords(text);
    if (count <= 0) {
        return false;
    }
    array->m_ppClips = static_cast<AnimClip**>(rage_Alloc(static_cast<uint32_t>(count * sizeof(AnimClip*))));
    array->m_capacity = static_cast<uint16_t>(count);

    bool isComplete = true;
    for (int i = 0; i < count; ++i) {
        char name[256];
        xmlReadWord(name, &text);
        array->m_ppClips[array->m_count++] = g_pAnimLibrary->Find(name, true);
        if (name[0] != '\0' && array->m_ppClips[i] == nullptr) {
            rage_DebugLog("Could not find animation '%s' in hashtable.  Please check %s.ans for errors.",
                          name, g_pAnimLibrary->m_pFolder);
            isComplete = false;
        }
    }
    return isComplete;
}

/** @ 0x820C8D08 | size: 0x128 — a name that would not fit is left out. */
void xmlNodeStructAnimHashEntryArray::Save(char* text, const void* field) const {
    const auto* const array = static_cast<const ClipArray*>(field);
    if (array == nullptr || array->m_count == 0) {
        text[0] = '\0';
        return;
    }
    const char* const start = text;
    int length = 0;
    for (int i = 0; i < array->m_count; ++i) {
        const char* const name = array->m_ppClips[i]->m_name;
        const int size = static_cast<int>(strlen(name)) + (i != 0 ? 2 : 1);
        length += size - 1;
        if (length < kFieldTextSize) {
            rage_snprintf(text, size, "%s%s", i != 0 ? " " : "", name);
            text += size - 1;
        } else {
            rage_DebugLog("xmlNodeStructAnimHashEntryArray::Save - Skipping string %s", name);
        }
    }
    if (length > kFieldTextSize) {
        rage_DebugLog("xmlNodeStructAnimHashEntryArray::Save - exceeded buffer length (%d) with string\n'%s...'",
                      kFieldTextSize, start);
    }
}
