/**
 * txt_font_tex.cpp — fonts whose glyphs are pictures in textures
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The game draws all its texts with Flash fonts. This code only runs when a text is not
 * in the string table and a default font is set, which never happens.
 */

#include "rage/debug_log.h"
#include "rage/font_tex.hpp"

#include <cstdio>
#include <cstring>

#include "graphics/grc_texture.hpp"
#include "rage/const_string.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/fiStreamBuf.h"

namespace rage {

namespace {

constexpr char kDefaultFont[] = "arial12";
constexpr int kNameLength = 80;

/** A function to call when the game ends. */
struct CleanupCallback {
    void* m_object;             // +0x00  null: m_function is not a member
    void (*m_function)();       // +0x04
    void* m_argument;           // +0x08
    int32_t m_reserved;         // +0x0C  purpose unknown
};

constexpr int kMaxCleanupCallbacks = 32;
CleanupCallback s_cleanupCallbacks[kMaxCleanupCallbacks];       // @ 0x8261A1D0

/** Nothing in the game calls these. */
struct {
    CleanupCallback* m_callbacks;       // +0x00
    uint16_t m_count;                   // +0x04
    uint16_t m_capacity;                // +0x06
} s_cleanup = {s_cleanupCallbacks, 0, kMaxCleanupCallbacks};    // @ 0x825CB9A0

txtFontTex* s_firstFont = nullptr;          // @ 0x826066E0

/** Expanded inline in the original. */
void AddCleanup(void (*function)()) {
    for (int i = 0; i < s_cleanup.m_count; ++i) {
        if (s_cleanup.m_callbacks[i].m_function == function && s_cleanup.m_callbacks[i].m_object == nullptr) {
            return;
        }
    }
    s_cleanup.m_callbacks[s_cleanup.m_count++] = {nullptr, function, nullptr, 1};
}

}  // namespace

/** txtFontTex::txtFontTex @ 0x82409338 | size: 0x158 */
txtFontTex::txtFontTex() : m_next(s_firstFont) {
    if (s_firstFont == nullptr) {
        AddCleanup(txtFreeAllFontTex);
    }
    m_glyphOfCharacter[0] = 0;
    s_firstFont = this;
}

/** txtFontTex::~txtFontTex @ 0x82409490 | size: 0xE4 */
txtFontTex::~txtFontTex() {
    Shutdown();
    if (s_firstFont == this) {
        s_firstFont = m_next;
    } else {
        for (txtFontTex* font = s_firstFont; font != nullptr; font = font->m_next) {
            if (font->m_next == this) {
                font->m_next = m_next;
                break;
            }
        }
    }
    delete[] m_name;
}

/** Expanded inline in the original. */
void txtFontTex::FreeTextures() {
    for (int i = 0; i < m_textures.GetCount(); ++i) {
        if (m_textures[i] != nullptr) {
            m_textures[i]->Release();
        }
        if (m_shadowTextures[i] != nullptr) {
            m_shadowTextures[i]->Release();
        }
    }
    for (int i = 0; i < m_images.GetCount(); ++i) {
        if (m_images[i] != nullptr) {
            m_images[i]->Release();
        }
        if (m_shadowImages[i] != nullptr) {
            m_shadowImages[i]->Release();
        }
    }
    m_textures.Reset();
    m_shadowTextures.Reset();
    m_images.Reset();
    m_shadowImages.Reset();
    m_glyphCounts.Reset();
}

/** txtFontTex::Shutdown @ 0x82409F08 | size: 0x300 */
void txtFontTex::Shutdown() {
    FreeTextures();
    delete[] m_name;
    m_name = nullptr;
    delete[] m_glyphs;
    m_glyphs = nullptr;
    m_glyphCount = 0;
}

/** txtFontTex::Reset @ 0x82409578 | size: 0x36C. The only caller gives 0 and "default", and neither is read. */
void txtFontTex::Reset(int32_t, const char*) {
    static const char kDefaultName[] = "default";
    FreeTextures();
    delete[] m_name;
    const size_t size = strlen(kDefaultName) + 1;
    m_name = static_cast<char*>(memcpy(new char[size], kDefaultName, size));
    delete[] m_glyphs;
    m_glyphs = nullptr;
    m_glyphCount = 0;
    memset(m_glyphOfCharacter, 0, sizeof(m_glyphOfCharacter));
    m_lastDirectGlyph = 0;
}

/** txtFontTex::Load @ 0x824098E8 | size: 0x620 */
bool txtFontTex::Load(const char* name) {
    constexpr float kVersion1 = 1.0f;
    constexpr float kVersion101 = 1.01f;
    constexpr float kVersion102 = 1.02f;

    Reset(0, "default");
    delete[] m_name;
    m_name = rage_strDuplicate(name);

    fiStream* const stream = fiStream_OpenAll(&g_assetManager, name, "fonttex", 0, true);
    if (stream == nullptr) {
        rage_DebugLog("Failed to load font %s", name);
        return false;
    }
    const auto readInt = [stream](int32_t& value) {
        fiStream_ReadInts(stream, reinterpret_cast<uint32_t*>(&value), 1);
    };

    float version = 0.0f;
    fiStream_ReadInts(stream, reinterpret_cast<uint32_t*>(&version), 1);
    if (version != kVersion1 && version != kVersion101 && version != kVersion102) {
        rage_DebugLog("Version number on file '%s' is %0.2f; expected %0.2f", name, version, kVersion102);
    }
    readInt(m_reservedAfterGlyphCounts);
    readInt(m_reservedBeforeHalfExtent);
    readInt(m_halfExtent);
    if (version >= kVersion101) {
        readInt(m_largestExtent);
    } else {
        m_largestExtent = m_halfExtent * 2;
    }
    if (version >= kVersion102) {
        readInt(m_reservedAfterLargestExtent);
        readInt(m_reservedBeforeShadow);
        for (int32_t& value : m_shadow) {
            readInt(value);
        }
    }

    readInt(m_glyphCount);
    m_glyphs = new txtFontTexGlyph[static_cast<uint32_t>(m_glyphCount)];
    for (int i = 0; i < m_glyphCount; ++i) {
        txtFontTexGlyph& glyph = m_glyphs[i];
        fiStream_ReadInts(stream, &glyph.m_character, 1);
        fiStream_Read(stream, &glyph.m_reservedAfterCharacter, 1);
        fiStream_Read(stream, &glyph.m_reservedBeforeExtent, 1);
        fiStream_Read(stream, &glyph.m_extent, 1);
        fiStream_Read(stream, &glyph.m_reservedAfterExtent, 1);
        fiStream_Read(stream, &glyph.m_reservedBeforeOffset, 1);
        fiStream_Read(stream, &glyph.m_extentOffset, 1);
    }

    int32_t textureCount;
    readInt(textureCount);
    m_textures.Resize(textureCount);
    m_shadowTextures.Resize(textureCount);
    m_glyphCounts.Resize(textureCount);
    for (int i = 0; i < textureCount; ++i) {
        fiStream_ReadInts(stream, &m_glyphCounts[i], 1);
    }
    fiStream_Close(stream);

    for (int i = 0; i < m_textures.GetCount(); ++i) {
        char textureName[kNameLength];
        sprintf(textureName, "%s_%02d", name, i);
        m_textures[i] = g_pGrcTextureFactory->Create(textureName);
        if (m_shadow[1] != 0 || m_shadow[0] != 0 || m_shadow[2] != 0 || m_shadow[3] != 0) {
            strcat(textureName, "s");
            m_shadowTextures[i] = g_pGrcTextureFactory->Create(textureName);
        } else {
            m_shadowTextures[i] = nullptr;
        }
    }

    const bool isFiltered = m_isFiltered;
    for (int i = 0; i < m_textures.GetCount(); ++i) {
        if (m_textures[i] != nullptr) {
            m_textures[i]->SetFilter(isFiltered ? 1 : 0);
        }
        if (m_shadowTextures[i] != nullptr) {
            m_shadowTextures[i]->SetFilter(isFiltered ? 1 : 0);
        }
    }

    int32_t largest = 0;
    for (int i = 0; i < m_glyphCount; ++i) {
        const int32_t sum = m_glyphs[i].m_extentOffset + m_glyphs[i].m_extent;
        if (sum > largest) {
            largest = sum;
        }
    }
    m_largestExtent = largest;

    m_lastDirectGlyph = 0;
    for (int i = 0; i < m_glyphCount; ++i) {
        const int32_t character = static_cast<int32_t>(m_glyphs[i].m_character);
        if (character > 0xFF) {
            break;
        }
        m_lastDirectGlyph = static_cast<uint16_t>(i);
        m_glyphOfCharacter[character] = static_cast<uint8_t>(i);
    }
    return true;
}

/** txtGetFontTex @ 0x82409128 | size: 0x14C */
txtFontTex* txtGetFontTex(const char* name) {
    char lowerCaseName[kNameLength];
    if (name == nullptr) {
        strncpy(lowerCaseName, kDefaultFont, sizeof(lowerCaseName));
    } else {
        for (int i = 0; i < kNameLength; ++i) {
            const char c = name[i];
            lowerCaseName[i] = c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
            if (c == '\0') {
                break;
            }
        }
    }

    txtFontTex* const font = new txtFontTex;
    if (!font->Load(lowerCaseName)) {
        if (!font->Load(kDefaultFont)) {
            delete font;
            return nullptr;
        }
        delete[] font->m_name;
        font->m_name = rage_strDuplicate(lowerCaseName);
    }
    return font;
}

/** txtFreeFontTex @ 0x82409278 | size: 0xBC */
void txtFreeFontTex(txtFontTex* font) {
    if (font == nullptr) {
        return;
    }
    if (font->m_refCount == 1) {
        if (s_firstFont == font) {
            s_firstFont = font->m_next;
            delete font;
            return;
        }
        for (txtFontTex* previous = s_firstFont; previous != nullptr; previous = previous->m_next) {
            if (previous->m_next == font) {
                previous->m_next = font->m_next;
                delete font;
                return;
            }
        }
        rage_DebugLog("txtFreeFontTex() - font not found in font list");
    }
    --font->m_refCount;
}

/** txtFreeAllFontTex @ 0x8240A208 | size: 0x44 */
void txtFreeAllFontTex() {
    while (s_firstFont != nullptr) {
        txtFreeFontTex(s_firstFont);
    }
}

}  // namespace rage
