/**
 * swf_text.cpp — fonts and texts of a Flash movie
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A character is drawn as a rectangle of a texture when the font has a sheet
 * for the size, and else as lines.
 */

#include "rage/swf_internal.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <new>

#include "graphics/grc_immediate.hpp"
#include "rage/fiDevice.hpp"
#include "rage/par_stream.hpp"
#include "rage/par_tree.hpp"
#include "platform/resource_arrays.hpp"

/** Position on the screen of the text that is being drawn. */
static rage::swfMATRIX s_textMatrix;                            // @ 0x82606120
/** Texture that the last character used. */
static grcTexture* s_pLastTexture = nullptr;                    // @ 0x82606138

namespace rage {

namespace {

/** Font size units (1/20 pixel) to the em of 1024. */
constexpr float kSizeToScale = 1.0f / 20480.0f;

/** Adds a point of a character to the primitive that is being drawn. */
inline void AddTextVertex(float x, float y) {
    const swfMATRIX& matrix = s_textMatrix;
    grcVertex2((matrix.m_c * y + matrix.m_a * x + matrix.m_x) * g_swfScreenScaleX,
               (matrix.m_d * y + matrix.m_b * x + matrix.m_y) * g_swfScreenScaleY);
}

inline bool IsLineSeparator(char character) {
    return character == ' ' || character == '\r';
}

inline const char* SkipLineSeparators(const char* text) {
    while (IsLineSeparator(*text)) {
        ++text;
    }
    return text;
}

/** Decodes one UTF-8 character of up to three bytes. */
inline uint16_t ReadCharacter(const char*& text) {
    const auto* const bytes = reinterpret_cast<const uint8_t*>(text);
    const uint8_t first = bytes[0];
    if (first < 0x80) {
        text += 1;
        return first;
    }
    if (first >= 0xC0 && first <= 0xDF) {
        text += 2;
        return static_cast<uint16_t>((first & 0x1F) << 6 | (bytes[1] & 0x3F));
    }
    if (first >= 0xE0 && first <= 0xEF) {
        text += 3;
        return static_cast<uint16_t>(first << 12 | (bytes[1] & 0x3F) << 6 | (bytes[2] & 0x3F));
    }
    rage_DebugLog("out of range utf-8");
    text += 1;
    return 0;
}

inline void ForgetTexture() {
    s_pLastTexture = nullptr;
    g_pSwfSetTexture(nullptr);
}

}  // namespace

// ─── Font sheets ─────────────────────────────────────────────────────────────

/** swfFONTSHEET::swfFONTSHEET @ 0x82405C28 | size: 0x100 */
swfFONTSHEET::swfFONTSHEET(const datResourceMap& map) {
    map.Fix(m_ppTextures);
    map.Fix(m_pTextureIndices);
    for (int i = 0; i < m_textureCount; ++i) {
        g_pSwfFixTexture(map, &m_ppTextures[i]);
    }
    map.Fix(m_pCells);
}

/** swfFONTSHEET::~swfFONTSHEET @ 0x82404020 | size: 0xE0 */
swfFONTSHEET::~swfFONTSHEET() {
    ::operator delete(m_pTextureIndices);
    for (int i = 0; i < m_textureCount; ++i) {
        g_pSwfReleaseTexture(m_ppTextures[i]);
    }
    ::operator delete(m_ppTextures);
    ::operator delete(m_pCells);
}

/** swfFONTSHEET::DrawGlyph @ 0x82403970 | size: 0x420 */
void swfFONTSHEET::DrawGlyph(float x, float y, float scale, int glyph) const {
    constexpr float kTexel = 1.0f / 256.0f;

    if (m_ppTextures == nullptr) {
        return;
    }
    grcTexture* const texture = m_pTextureIndices != nullptr ? m_ppTextures[m_pTextureIndices[glyph]] : m_ppTextures[0];
    if (s_pLastTexture != texture) {
        s_pLastTexture = texture;
        g_pSwfSetTexture(texture);
    }

    const Cell& cell = m_pCells[glyph];
    const float left = (cell.m_left + x) * scale;
    const float right = (cell.m_right + x) * scale;
    const float top = (cell.m_top + y) * scale;
    const float bottom = (cell.m_bottom + y) * scale;
    const float uLeft = cell.m_u * kTexel;
    const float uRight = (cell.m_u + cell.m_uSize) * kTexel;
    const float vTop = cell.m_v * kTexel;
    const float vBottom = (cell.m_vSize + cell.m_v) * kTexel;

    grcBegin(grcdmTriangleStrip, 4);
    g_grcImmediate.m_u = uRight;
    g_grcImmediate.m_v = vBottom;
    AddTextVertex(right, bottom);
    g_grcImmediate.m_u = uLeft;
    g_grcImmediate.m_v = vBottom;
    AddTextVertex(left, bottom);
    g_grcImmediate.m_u = uRight;
    g_grcImmediate.m_v = vTop;
    AddTextVertex(right, top);
    g_grcImmediate.m_u = uLeft;
    g_grcImmediate.m_v = vTop;
    AddTextVertex(left, top);
    grcEnd();
}

// ─── Font ────────────────────────────────────────────────────────────────────

/** swfFONT::swfFONT @ 0x82405D28 | size: 0x110 */
swfFONT::swfFONT(const datResourceMap& map) {
    m_pGlyphs = nullptr;    // the outlines of a file are not used
    map.Fix(m_pCharacters);
    map.Fix(m_pAdvances);
    for (int i = 0; i < m_sheetCount; ++i) {
        if (m_pSheets[i] != nullptr) {
            map.Fix(m_pSheets[i]);
            new (m_pSheets[i]) swfFONTSHEET(map);
        }
    }
}

/** swfFONT::~swfFONT @ 0x82404100 | size: 0x108 */
swfFONT::~swfFONT() {
    // The original does not free m_pAdvances.
    hostResource_DeleteArray(m_pGlyphs, m_glyphCount);
    ::operator delete(m_pCharacters);
    for (int i = 0; i < m_sheetCount; ++i) {
        delete m_pSheets[i];
    }
}

/** swfFONT::Glyph::Draw @ 0x82403D90 | size: 0x290 */
void swfFONT::Glyph::Draw(float x, float y, float scale) const {
    enum : int32_t { kEnd = 0, kLine = 1, kMove = 2, kReservedAfterMove = 3, kReservedBetween = 4, kReservedLast = 5 };

    float penX = x;
    float penY = y;
    const Word* word = m_pOutline;
    while (word->m_command != kEnd) {
        const Word* const arguments = word + 1;
        switch (word->m_command) {
        case kLine:
            grcBegin(grcdmLines, 2);
            AddTextVertex(penX * scale, penY * scale);
            penX += arguments[0].m_coordinate;
            penY += arguments[1].m_coordinate;
            AddTextVertex(penX * scale, penY * scale);
            grcEnd();
            word += 3;
            break;
        case kMove:
            penX = arguments[0].m_coordinate + x;
            penY = arguments[1].m_coordinate + y;
            word += 3;
            break;
        case kReservedAfterMove:
        case kReservedBetween:
        case kReservedLast:
            word += 2;
            break;
        default:
            word += 1;
            break;
        }
    }
}

/** swfFONT::MeasureLine @ 0x824049A0 | size: 0x238 */
float swfFONT::MeasureLine(const char* text, const swfFONT& font, float maxWidth, bool* endsParagraph, int* length) {
    const char* next = SkipLineSeparators(text);
    *length = 0;
    *endsParagraph = false;

    float width = 0.0f;
    float widthAtSpace = 0.0f;
    int count = 0;
    while (*next != '\0' && *next != '\r') {
        if (IsLineSeparator(*next)) {
            *length = count + 1;
            widthAtSpace = width;
        }
        const int glyph = font.FindGlyph(ReadCharacter(next));
        const float newWidth = font.GetAdvance(glyph) + width;
        if (newWidth > maxWidth) {
            if (widthAtSpace != 0.0f) {
                return widthAtSpace;
            }
            *length = count;    // not even one word fits
            return width;
        }
        width = newWidth;
        ++count;
    }
    *length = count;
    *endsParagraph = true;
    return width;
}

// ─── Static text ─────────────────────────────────────────────────────────────

/** swfTEXT::~swfTEXT @ 0x82404258 | size: 0x70 */
swfTEXT::~swfTEXT() {
    ::operator delete(m_pRecords);
}

/** swfTEXT::Draw @ 0x82404340 | size: 0x660 */
void swfTEXT::Draw(const swfDRAWSTATE& state, swfBUTTONSTATE) {
    enum : int16_t { kEnd = 0, kSetFont = 1, kSetColor = 2, kSetY = 3, kSetX = 4, kGlyphs = 5 };
    constexpr uint32_t kWhite = 0xFFFFFFFF;
    constexpr int kEm = 1024;

    // The other way round than in swfBUTTON::Draw; only the same when one of them does not scale or turn.
    s_textMatrix.SetProduct(state.m_worldMatrix, m_matrix);
    g_pSwfSetTexture(nullptr);
    g_grcImmediateColor = state.m_worldColor.Apply(kWhite, state.m_color[3]);

    const swfFONT* font = nullptr;
    int16_t size = kEm;
    float scale = 1.0f;
    float x = 0.0f;
    float y = 0.0f;
    const int16_t* record = m_pRecords;
    while (*record != kEnd) {
        const int16_t* const values = record + 1;
        switch (*record) {
        case kSetFont:
            font = static_cast<const swfFONT*>(g_pSwfFile->m_ppObjects[values[0]]);
            size = values[1];
            scale = size * kSizeToScale;
            record += 3;
            break;
        case kSetColor: {
            const uint32_t color = static_cast<uint32_t>(values[1]) << 16 | static_cast<uint16_t>(values[0]);
            g_grcImmediateColor = state.m_worldColor.Apply(color, state.m_color[3]);
            record += 3;
            break;
        }
        case kSetY:
            y = static_cast<float>(values[0] * kEm / size);
            record += 2;
            break;
        case kSetX:
            x = static_cast<float>(values[0] * kEm / size);
            record += 2;
            break;
        case kGlyphs: {
            const int count = values[0];
            const swfFONTSHEET* const sheet = font->FindSheet(size);
            record += 2;
            for (int i = 0; i < count; ++i, record += 2) {
                const int16_t glyph = record[0];
                const int16_t advance = record[1];
                if (sheet != nullptr) {
                    sheet->DrawGlyph(x, y, scale, glyph);
                } else {
                    font->m_pGlyphs[glyph].Draw(x, y, scale);
                }
                x += static_cast<float>(advance * kEm / size);
            }
            if (sheet != nullptr) {
                ForgetTexture();
            }
            break;
        }
        default:
            record += 1;
            break;
        }
    }
}

// ─── Text field ──────────────────────────────────────────────────────────────

/** swfEDITTEXT::~swfEDITTEXT @ 0x824042C8 | size: 0x78 */
swfEDITTEXT::~swfEDITTEXT() {
    if (m_textLength != 0) {
        ::operator delete(m_text);
    }
}

/** swfEDITTEXT::Draw @ 0x82404BD8 | size: 0x120 */
void swfEDITTEXT::Draw(const swfDRAWSTATE& state, swfBUTTONSTATE) {
    constexpr uint32_t kOpaque = 0xFF000000;

    if (m_bHtml) {
        DrawHtml(state);
        return;
    }
    char buffer[0x400];
    const char* text = m_text;
    if (m_variableName[0] != '\0') {
        if (const swfVALUE* const variable = g_pSwfGlobal->m_members.Find(m_variableName)) {
            text = variable->ToString(buffer, sizeof(buffer));
        }
    }
    if (state.m_pText != nullptr) {
        text = state.m_pText->CopyTo(buffer);
    }
    const auto* const font = static_cast<const swfFONT*>(g_pSwfFile->m_ppObjects[m_fontId]);
    DrawText(text, font, m_fontSize, kOpaque | state.GetRgb(), m_alignment, state);
}

/** swfEDITTEXT::DrawText @ 0x82404CF8 | size: 0x568 */
void swfEDITTEXT::DrawText(const char* text, const swfFONT* font, int size, uint32_t color, int alignment,
                           const swfDRAWSTATE& state) {
    const float scale = size * kSizeToScale;
    s_textMatrix = state.m_worldMatrix;
    g_pSwfSetTexture(nullptr);
    g_grcImmediateColor = state.m_worldColor.Apply(color, state.m_color[3]);

    const swfFONTSHEET* const sheet = font->FindSheet(size);
    const int lineHeight = font->m_descent + m_leading + font->m_ascent;
    float y = font->m_ascent;
    while (*text != '\0') {
        const float maxWidth = m_width;
        bool endsParagraph;
        int length = 0;
        const float width = swfFONT::MeasureLine(text, *font, maxWidth, &endsParagraph, &length);
        if (width == 0.0f) {
            break;
        }

        float left = 0.0f;
        if (alignment == kRight) {
            left = maxWidth - width;
        } else if (alignment == kCenter) {
            left = (maxWidth - width) * 0.5f;
        }
        float spacing = 0.0f;
        if (alignment == kJustify && !endsParagraph && length > 1) {
            spacing = (maxWidth - width) / (length - 1);
        }

        text = SkipLineSeparators(text);
        float x = 0.0f;
        for (; length != 0; --length) {
            const int glyph = font->FindGlyph(ReadCharacter(text));
            if (sheet != nullptr) {
                sheet->DrawGlyph(left + x, y, scale, glyph);
            } else {
                font->m_pGlyphs[glyph].Draw(left + x, y, scale);
            }
            x += font->GetAdvance(glyph) + spacing;
        }
        y += lineHeight;
    }
    if (sheet != nullptr) {
        ForgetTexture();
    }
}

namespace {

/** Reads "#RRGGBB". */
uint32_t ParseHtmlColor(const char* text) {
    char red[8];
    char green[8];
    char blue[8];
    sprintf(red, "0x");
    sprintf(green, "0x");
    sprintf(blue, "0x");
    strncpy(red + 2, text + 1, 2);
    strncpy(green + 2, text + 3, 2);
    strncpy(blue + 2, text + 5, 2);
    red[4] = '\0';
    green[4] = '\0';
    blue[4] = '\0';
    const uint32_t redValue = static_cast<uint32_t>(strtol(red, nullptr, 0));
    const uint32_t greenValue = static_cast<uint32_t>(strtol(green, nullptr, 0));
    const uint32_t blueValue = static_cast<uint32_t>(strtol(blue, nullptr, 0));
    return 0xFF000000 | blueValue << 16 | greenValue << 8 | redValue;
}

/** Asks in the order of the list and stops at the first that fits. */
bool IsOneOf(const char* name, std::initializer_list<const char*> tags) {
    for (const char* const tag : tags) {
        if (_stricmp(name, tag) == 0) {
            return true;
        }
    }
    return false;
}

/** Null if the movie does not have it. */
const swfFONT* FindFont(const char* name) {
    for (int i = 0; i < g_pSwfFile->m_objectCount; ++i) {
        const swfOBJECT* const object = g_pSwfFile->m_ppObjects[i];
        if (object != nullptr && object->m_type == swfOBJECT::kFont) {
            const auto* const font = static_cast<const swfFONT*>(object);
            if (_stricmp(font->m_name, name) == 0) {
                return font;
            }
        }
    }
    return nullptr;
}

}  // namespace

/**
 * swfEDITTEXT::DrawHtml @ 0x82405260 | size: 0x7D4
 *
 * Draws the text of each element on its own, from the top of the field. "p" has the alignment and "font" the name,
 * the size and the colour. The other tags are known, but do nothing.
 */
void swfEDITTEXT::DrawHtml(const swfDRAWSTATE& state) {
    constexpr int kUnitsPerPixel = 20;

    int alignment = kLeft;
    uint32_t color = 0xFF000000;
    int size = 0;
    char fontName[0x40];                // not set before the first "font"
    char text[0x800];

    fiDeviceMemory device;
    char streamName[0x100];
    rage_snprintf(streamName, sizeof(streamName), "memory:$%p,%d,%d:%s", m_text, static_cast<int>(strlen(m_text)), 0,
                  static_cast<const char*>(nullptr));
    fiStream* const stream = fiStream_OpenOnDevice(streamName, &device);
    parStreamInXml xml(stream);
    while (static_cast<int32_t>(stream->m_basePosition) + stream->m_cursor <
           stream->m_pDevice->Size(stream->m_handle)) {
        parElement element;
        xml.ReadBeginElement(element);

        bool isBreak = false;
        if (const char* const name = element.GetName()) {
            if (_stricmp(name, "p") == 0) {
                for (int i = 0; i < element.GetAttributeCount(); ++i) {
                    const parAttribute& attribute = element.GetAttribute(i);
                    if (_stricmp(attribute.GetName(), "align") != 0) {
                        continue;
                    }
                    if (_stricmp(attribute.GetString(), "left") == 0) {
                        alignment = kLeft;
                    } else if (_stricmp(attribute.GetString(), "right") == 0) {
                        alignment = kRight;
                    } else if (_stricmp(attribute.GetString(), "center") == 0) {
                        alignment = kCenter;
                    }
                }
            } else if (_stricmp(name, "br") == 0) {
                isBreak = true;
            } else if (_stricmp(name, "a") == 0) {
                // no effect
            } else if (_stricmp(name, "font") == 0) {
                for (int i = 0; i < element.GetAttributeCount(); ++i) {
                    parAttribute& attribute = element.GetAttribute(i);
                    if (_stricmp(attribute.GetName(), "face") == 0) {
                        strncpy(fontName, attribute.GetString(), sizeof(fontName));
                    } else if (_stricmp(attribute.GetName(), "size") == 0) {
                        size = attribute.ConvertToInt() * kUnitsPerPixel;
                    } else if (_stricmp(attribute.GetName(), "color") == 0) {
                        color = ParseHtmlColor(attribute.GetString());
                    }
                }
            } else if (!IsOneOf(name, {"b", "i", "u", "li", "textformat"})) {
                isBreak = _stricmp(name, "tab") == 0;
            }
        }
        if (isBreak) {
            continue;
        }

        if (!xml.IsLeaf() && xml.ReadData(text, sizeof(text), parStream::CONTENT_NONE) != 0) {
            DrawText(text, FindFont(fontName), size, color, alignment, state);
        }
        char endTag[0x80];
        if (xml.ReadEndTagIfNext(endTag)) {
            // No end tag has an effect. It was probably planned, as they are all told apart.
            IsOneOf(endTag, {"p", "br", "a", "font", "b", "i", "u", "li", "textformat", "tab"});
        }
    }
    fiStream_Close(stream);
}

/** swfEDITTEXT::GetMember @ 0x82405A38 | size: 0xD8 */
bool swfEDITTEXT::GetMember(const char* name, swfVALUE& value) {
    const float scale = m_fontSize * kSizeToScale;
    if (strcmp(name, "_width") == 0) {
        value = swfVALUE(m_width * scale);
        return true;
    }
    if (strcmp(name, "_height") == 0) {
        value = swfVALUE(m_height * scale);
        return true;
    }
    return false;
}

/** swfEDITTEXT::SetMember @ 0x82405B10 | size: 0x118 */
bool swfEDITTEXT::SetMember(const char* name, const swfVALUE& value) {
    const float unitsPerPixel = 20480.0f / m_fontSize;
    if (strcmp(name, "_width") == 0) {
        m_width = value.ToFloat() * unitsPerPixel;
        return true;
    }
    if (strcmp(name, "_height") == 0) {
        m_height = static_cast<int16_t>(static_cast<int>(value.ToFloat() * unitsPerPixel));
        return true;
    }
    return false;
}

}  // namespace rage
