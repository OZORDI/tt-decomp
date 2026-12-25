/**
 * grc_font.hpp — Text for debugging, drawn from a texture with all characters
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

struct grcImage;
namespace rage {
class grcTexture;
}
using rage::grcTexture;

struct grcFont {
    grcTexture* m_pTexture = nullptr;       // +0x00
    int32_t  m_charWidth = 0;               // +0x04  in texels
    int32_t  m_charHeight = 0;              // +0x08
    int32_t  m_firstChar = 0;               // +0x0C
    int32_t  m_charCount = 0;               // +0x10
    int32_t  m_charsPerRow = 0;             // +0x14
    uint8_t* m_pCharWidths = nullptr;       // +0x18  only for fonts whose characters differ in width
    float    m_inverseTextureWidth = 0.0f;  // +0x1C
    float    m_inverseTextureHeight = 0.0f;  // +0x20
    float    m_scale = 1.0f;                // +0x24
    uint32_t m_color = 0xFFFFFFFF;          // +0x28  used by Printf

    /** Font of 8 x 8 pixels in the program. @ 0x821586E8 */
    static grcFont* CreateBuiltIn();
    /** Font of the 127 characters from 1 on in an image. The arguments after pImage are not read. @ 0x82158870 */
    static grcFont* Create(const grcImage* pImage, int charWidth, int charHeight, int firstChar, int charCount,
                           const uint8_t* pCharWidths);

    /** Draws one character; nothing if the font does not have it. z is not read. @ 0x82158338 */
    void DrawChar(float x, float y, float z, uint32_t color, float scaleX, float scaleY, int character) const;
    /** Draws a text, which can have several lines. The scales are not read: m_scale counts. @ 0x821584E8 */
    void Draw(float x, float y, float z, uint32_t color, float scaleX, float scaleY, const char* pText) const;
    /** Up to 254 characters. @ 0x82158640 */
    void Printf(float x, float y, const char* pFormat, ...) const;
};

extern grcFont* g_pGrcBuiltInFont;    // @ 0x825EBC58
extern grcFont* g_pGrcFont;           // @ 0x825EBC3C  the font to use
