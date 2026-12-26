/**
 * swf_shape.cpp — vector graphics of a Flash movie
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The tools have cut the areas into triangles. A shape is a list of commands
 * that select styles and draw.
 */

#include "rage/swf_internal.hpp"

#include <cmath>
#include <new>

#include "graphics/grc_immediate.hpp"

/** Set by the game when it starts. */
void (*g_pSwfSetTexture)(grcTexture* texture) = nullptr;        // @ 0x82602820
void (*g_pSwfReleaseTexture)(grcTexture* texture) = [](grcTexture*) {};     // @ 0x825C2D64

/** Texture coordinates of the current fill. */
static rage::swfMATRIX s_textureMatrix;                         // @ 0x8260613C
/** Position on the screen of the shape that is being drawn. */
static rage::swfMATRIX s_shapeMatrix;                           // @ 0x82606154

namespace rage {

namespace {

constexpr float kTwip = 0.05f;

/** a * b + c * d + e like the original: the first product is not rounded. */
inline float SumOfProducts(float a, float b, float c, float d, float e) {
    return std::fma(a, b, c * d) + e;
}

inline void SetTextureCoordinates(const swfMATRIX& matrix, float x, float y) {
    g_grcImmediate.m_u = SumOfProducts(matrix.m_c, y, matrix.m_a, x, matrix.m_x);
    g_grcImmediate.m_v = SumOfProducts(matrix.m_d, y, matrix.m_b, x, matrix.m_y);
}

inline void AddShapeVertex(const swfMATRIX& matrix, float x, float y) {
    grcVertex2(SumOfProducts(matrix.m_c, y, matrix.m_a, x, matrix.m_x) * g_swfScreenScaleX,
               SumOfProducts(matrix.m_d, y, matrix.m_b, x, matrix.m_y) * g_swfScreenScaleY);
}

inline uint32_t GetFillColor(const swfFILLSTYLE& fill, float x, float y) {
    return fill.m_pGradient != nullptr ? fill.m_pGradient->GetColor(x, y) : fill.m_color;
}

/** Vertex of a line that is moved sideways. @ 0x82406620 */
static void AddLineVertexX(float x, float y, float offset) {
    SetTextureCoordinates(s_textureMatrix, x * kTwip, y * kTwip);
    AddShapeVertex(s_shapeMatrix, std::fma(offset, kTwip, x * kTwip), y * kTwip);
}

/** Vertex of a line that is moved up or down. @ 0x824066C8 */
static void AddLineVertexY(float x, float y, float offset) {
    SetTextureCoordinates(s_textureMatrix, x * kTwip, y * kTwip);
    AddShapeVertex(s_shapeMatrix, x * kTwip, std::fma(offset, kTwip, y * kTwip));
}

/** Draws a line as a six-sided area. @ 0x82406778 */
static void DrawLine(float x1, float y1, float x2, float y2, float width) {
    const float before = -(width * 0.5f);
    const float after = width - width * 0.5f;

    grcBegin(grcdmTriangleFan, 6);
    if (std::fabs(x2 - x1) > std::fabs(y2 - y1)) {
        AddLineVertexY(x1, y1, before);
        AddLineVertexY(x2, y2, before);
        AddLineVertexX(x2, y2, x2 > x1 ? after : -after);
        AddLineVertexY(x2, y2, after);
        AddLineVertexY(x1, y1, after);
        AddLineVertexX(x1, y1, x1 < x2 ? before : width * 0.5f);
    } else {
        AddLineVertexX(x1, y1, before);
        AddLineVertexY(x1, y1, y1 < y2 ? before : width * 0.5f);
        AddLineVertexX(x1, y1, after);
        AddLineVertexX(x2, y2, after);
        AddLineVertexY(x2, y2, y2 > y1 ? after : -after);
        AddLineVertexX(x2, y2, before);
    }
    grcEnd();
}

}  // namespace

// ─── Styles ──────────────────────────────────────────────────────────────────

/** swfGRADIENT::GetColor @ 0x824060B8 | size: 0x1D8 */
uint32_t swfGRADIENT::GetColor(float x, float y) const {
    // A gradient covers the square from -16384 to 16384.
    constexpr float kHalfSize = 16384.0f;
    // Rounded twice: one unit in the last place below 255 / 16384, as in the original.
    constexpr float kRadialScale = 1.0f / (kHalfSize / 255.0f);

    const float gradientX = SumOfProducts(m_matrix.m_c, y, m_matrix.m_a, x, m_matrix.m_x);
    const float gradientY = SumOfProducts(m_matrix.m_b, x, m_matrix.m_d, y, m_matrix.m_y);
    float position;
    if (m_bRadial) {
        position = std::sqrt(gradientX * gradientX + gradientY * gradientY) * kRadialScale;
    } else {
        position = (gradientX + kHalfSize) * (255.0f / (2.0f * kHalfSize));
    }
    if (position < 0.0f) {
        position = 0.0f;
    } else if (position > 255.0f) {
        position = 255.0f;
    }

    const int ratio = static_cast<uint8_t>(static_cast<int>(position));
    for (int i = 0; i < m_count - 1; ++i) {
        if (ratio < m_pRatios[i] || ratio > m_pRatios[i + 1]) {
            continue;
        }
        const uint32_t first = m_pColors[i];
        const uint32_t second = m_pColors[i + 1];
        // Everything is unsigned in the original, so a channel that gets smaller comes out wrong
        // and spills into the channels above it.
        const uint32_t distance = ratio - m_pRatios[i];
        const uint32_t range = m_pRatios[i + 1] - m_pRatios[i];
        const auto blend = [=](int shift) {
            const uint32_t from = first >> shift & 0xFF;
            const uint32_t to = second >> shift & 0xFF;
            return (to - from) * distance / range + from;
        };
        return blend(24) << 24 | blend(16) << 16 | blend(8) << 8 | blend(0);
    }
    return m_pColors[0];
}

/** swfFILLSTYLE::swfFILLSTYLE @ 0x82407298 | size: 0xE0 */
swfFILLSTYLE::swfFILLSTYLE(const datResourceMap& map) {
    map.Fix(m_pBitmap);
    map.Fix(m_pGradient);
    if (m_pGradient != nullptr) {
        map.Fix(m_pGradient->m_pRatios);
        map.Fix(m_pGradient->m_pColors);
    }
}

/** swfLINESTYLE::Bind @ 0x82406290 | size: 0x1F8 */
void swfLINESTYLE::Bind(const swfDRAWSTATE& state) const {
    g_pSwfSetTexture(nullptr);
    g_grcImmediateColor = state.m_worldColor.Apply(m_color, state.m_color[3]);
}

// ─── Shape ───────────────────────────────────────────────────────────────────

/** swfSHAPE::swfSHAPE @ 0x82407378 | size: 0x108 */
swfSHAPE::swfSHAPE(const datResourceMap& map) {
    if (m_pFills != nullptr) {
        map.Fix(m_pFills);
        for (int i = 0; i < m_fillCount; ++i) {
            new (&m_pFills[i]) swfFILLSTYLE(map);
        }
    }
    map.Fix(m_pLines);
    map.Fix(m_pCommands);
}

/** swfSHAPE::~swfSHAPE @ 0x82406488 | size: 0x148 */
swfSHAPE::~swfSHAPE() {
    ::operator delete(m_pCommands);
    ::operator delete(m_pLines);
    for (int i = 0; i < m_fillCount; ++i) {
        delete m_pFills[i].m_pGradient;
    }
    ::operator delete(m_pFills);
}

/** swfSHAPE::GetBounds @ 0x82406008 | size: 0x8 */
const swfRECT* swfSHAPE::GetBounds() {
    return &m_bounds;
}

/** swfSHAPE::DrawTriangles @ 0x82406920 | size: 0x338 */
int swfSHAPE::DrawTriangles(const Word* list, const swfDRAWSTATE& state, const swfFILLSTYLE& fill) {
    const int count = list[0].m_integer;
    const Word* point = list + 1;
    grcBegin(grcdmTriangles, count);
    for (int i = 0; i < count; ++i, point += 2) {
        const float x = point[0].m_coordinate;
        const float y = point[1].m_coordinate;
        g_grcImmediateColor = state.m_worldColor.Apply(GetFillColor(fill, x, y), state.m_color[3]);
        SetTextureCoordinates(fill.m_textureMatrix, x * kTwip, y * kTwip);
        AddShapeVertex(state.m_worldMatrix, x * kTwip, y * kTwip);
    }
    grcEnd();
    return 1 + 2 * count;
}

/** swfSHAPE::Draw @ 0x82406C58 | size: 0x640 */
void swfSHAPE::Draw(const swfDRAWSTATE& state, swfBUTTONSTATE) {
    enum : uint32_t {
        kEnd = 0,
        kPolyline = 1,          // count, points
        kTriangleFan = 2,       // count, points as integers
        kReservedAfterFan = 3,              // two words, purpose unknown
        kSelectFill = 4,        // number of the fill, 0: keep
        kSelectLine = 5,        // number of the line style, 0: keep
        kLines = 6,             // count, pairs of points
        kTriangles = 7,         // count, points
    };

    const swfFILLSTYLE defaultFill;
    const swfFILLSTYLE* fill = &defaultFill;
    swfLINESTYLE line = {20, 0xFFFFFFFF};
    s_shapeMatrix = state.m_worldMatrix;

    const Word* word = m_pCommands;
    for (;;) {
        const uint32_t command = (word++)->m_command;
        switch (command) {
        case kEnd:
            return;
        case kPolyline: {
            line.Bind(state);
            const uint32_t count = (word++)->m_command;
            for (uint32_t i = 1; i < count; ++i, word += 2) {
                DrawLine(word[0].m_coordinate, word[1].m_coordinate, word[2].m_coordinate, word[3].m_coordinate,
                         line.m_width);
            }
            word += 2;
            break;
        }
        case kTriangleFan: {
            s_textureMatrix = fill->m_textureMatrix;
            if (!state.m_bTextureSet) {
                g_pSwfSetTexture(fill->m_pBitmap != nullptr ? fill->m_pBitmap->m_pTexture : nullptr);
            }
            uint32_t count = (word++)->m_command;  // never 0
            grcBegin(grcdmTriangleFan, count);
            do {
                const float x = static_cast<float>(word[0].m_integer);
                const float y = static_cast<float>(word[1].m_integer);
                g_grcImmediateColor = state.m_worldColor.Apply(GetFillColor(*fill, x, y), state.m_color[3]);
                SetTextureCoordinates(s_textureMatrix, x * kTwip, y * kTwip);
                AddShapeVertex(s_shapeMatrix, x * kTwip, y * kTwip);
                word += 2;
            } while (--count != 0);
            grcEnd();
            break;
        }
        case kReservedAfterFan:
            word += 2;
            break;
        case kSelectFill: {
            const uint32_t number = (word++)->m_command;
            if (number != 0) {
                fill = &m_pFills[number - 1];
            }
            break;
        }
        case kSelectLine: {
            const uint32_t number = (word++)->m_command;
            if (number != 0) {
                line = m_pLines[number - 1];
            }
            break;
        }
        case kLines: {
            line.Bind(state);
            const uint32_t count = (word++)->m_command;
            for (uint32_t i = 0; i < count; ++i, word += 4) {
                DrawLine(word[0].m_coordinate, word[1].m_coordinate, word[2].m_coordinate, word[3].m_coordinate,
                         line.m_width);
            }
            break;
        }
        case kTriangles:
            s_textureMatrix = fill->m_textureMatrix;
            if (!state.m_bTextureSet) {
                g_pSwfSetTexture(fill->m_pBitmap != nullptr ? fill->m_pBitmap->m_pTexture : nullptr);
            }
            word += DrawTriangles(word, state, *fill);
            break;
        default:
            break;
        }
    }
}

}  // namespace rage
