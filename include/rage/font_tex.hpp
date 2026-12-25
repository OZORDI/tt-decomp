/**
 * font_tex.hpp — fonts whose glyphs are pictures in textures
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/at_array.hpp"

class grcTexture;
struct grcImage;

namespace rage {

/** A glyph, 0xC bytes. The six bytes are in the order of the file. */
struct txtFontTexGlyph {
    uint32_t m_character = 0;       // +0x00
    uint8_t m_unk04 = 0;            // +0x04
    uint8_t m_unk05 = 0;            // +0x05
    uint8_t m_unk06 = 0;            // +0x06  the largest sum of this and +0x09 is the +0x34 of the font
    uint8_t m_unk07 = 0;            // +0x07
    int8_t m_unk08 = 0;             // +0x08
    int8_t m_unk09 = 0;             // +0x09
};

/** The fonts are in a list and count their users. 0x17C bytes */
struct txtFontTex {
    static constexpr int kDirectGlyphCount = 256;

    atArray<grcTexture*> m_textures;        // +0x00
    atArray<grcImage*> m_images;            // +0x08  Load does not make any
    atArray<grcTexture*> m_shadowTextures;  // +0x10  as many as m_textures; null without a shadow
    atArray<grcImage*> m_shadowImages;      // +0x18  as many as m_images
    atArray<uint32_t> m_glyphCounts;        // +0x20  one for each texture, from the file
    int32_t m_unk28 = 32;                   // +0x28
    int32_t m_unk2C = 1;                    // +0x2C
    int32_t m_unk30 = 32;                   // +0x30
    int32_t m_unk34 = 32;                   // +0x34  see txtFontTexGlyph
    int32_t m_unk38 = 0;                    // +0x38
    int32_t m_unk3C = 0;                    // +0x3C
    int32_t m_shadow[4] = {};               // +0x40  all 0: the font has no shadow
    int32_t m_unk50[4] = {};                // +0x50
    bool m_isFiltered = false;              // +0x60  the filter of the textures
    txtFontTexGlyph* m_glyphs = nullptr;    // +0x64  sorted by character
    int32_t m_glyphCount = 0;               // +0x68
    uint8_t m_glyphOfCharacter[kDirectGlyphCount];  // +0x6C  position in m_glyphs of the characters up to 255
    uint16_t m_lastDirectGlyph = 0;         // +0x16C  position of the last glyph with a character up to 255
    char* m_name = nullptr;                 // +0x170  owned
    txtFontTex* m_next;                     // +0x174
    int32_t m_refCount = 1;                 // +0x178

    /** Puts the font into the list. @ 0x82409338 */
    txtFontTex();
    /** @ 0x82409490 */
    ~txtFontTex();

    /** Reads name.fonttex and loads the textures that belong to it. @ 0x824098E8 */
    bool Load(const char* name);
    /** Frees what the font has loaded. @ 0x82409F08 */
    void Shutdown();
    /** Frees everything and makes it an empty font with the name "default", whatever is given. @ 0x82409578 */
    void Reset(int32_t unused, const char* name);

private:
    void FreeTextures();
};

/** Loads a font, "arial12" if the name is null or there is no such font. Null on failure. @ 0x82409128 */
txtFontTex* txtGetFontTex(const char* name);
/** Gives up a font; without users it is deleted. @ 0x82409278 */
void txtFreeFontTex(txtFontTex* font);
/** Deletes all fonts. @ 0x8240A208 */
void txtFreeAllFontTex();

}  // namespace rage
