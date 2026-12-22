/**
 * rmc_drawable.cpp - constructor of the drawable base class
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class is rage::rmcDrawable. Its only caller so far, fragDrawable, works
 * on the original byte layout, so this does as well.
 */

#include <cstddef>
#include <cstdint>

extern void ke_DB10(void* lod);  // @ 0x8225DB10  relocates a lod while a resource is loaded, else clears it

namespace {

struct DrawableImage {
    uint32_t m_vtable;           // +0x00
    uint32_t m_unk04[3];         // +0x04
    float    m_unk10[3][4];      // +0x10  the fourth lanes are not set
    uint32_t m_lods[4];          // +0x40
    float    m_unk50[4];         // +0x50
    int32_t  m_unk60[4];         // +0x60
    float    m_unk70;            // +0x70
    uint32_t m_unk74[3];         // +0x74
    uint32_t m_unk80;            // +0x80
    uint16_t m_unk84[2];         // +0x84
    uint32_t m_unk88;            // +0x88
    uint32_t m_unk8C[8];         // +0x8C
    int32_t  m_unkAC;            // +0xAC
    uint32_t m_unkB0;            // +0xB0
    int32_t  m_unkB4;            // +0xB4
    uint32_t m_unkB8;            // +0xB8
    uint8_t  m_unkBC[4];         // +0xBC
};
static_assert(offsetof(DrawableImage, m_unk80) == 0x80, "DrawableImage layout");
static_assert(sizeof(DrawableImage) == 0xC0, "DrawableImage layout");

constexpr uint32_t kDrawableVtable = 0x8204FFB4;

}  // namespace

/** util_B8A0 @ 0x8225B8A0 | size: 0x118 (the constructor of rage::rmcDrawable) */
void util_B8A0(void* drawablePtr) {
    DrawableImage* drawable = static_cast<DrawableImage*>(drawablePtr);
    drawable->m_vtable = kDrawableVtable;
    for (uint32_t& word : drawable->m_unk04) {
        word = 0;
    }
    for (auto& row : drawable->m_unk10) {
        row[0] = 0.0f;
        row[1] = 0.0f;
        row[2] = 0.0f;
    }
    for (uint32_t& lod : drawable->m_lods) {
        ke_DB10(&lod);
    }
    for (int i = 0; i < 4; ++i) {
        drawable->m_unk50[i] = 0.0f;
        drawable->m_lods[i] = 0;
        drawable->m_unk60[i] = -1;
    }
    drawable->m_unk70 = 0.0f;
    for (uint32_t& word : drawable->m_unk74) {
        word = 0;
    }
    drawable->m_unk80 = 0;
    drawable->m_unk84[0] = 0;
    drawable->m_unk84[1] = 0;
    drawable->m_unk88 = 0;
    for (uint32_t& word : drawable->m_unk8C) {
        word = 0;
    }
    drawable->m_unkAC = -1;
    drawable->m_unkB0 = 0;
    drawable->m_unkB4 = -1;
    drawable->m_unkB8 = 0;
    for (uint8_t& value : drawable->m_unkBC) {
        value = 0;
    }
}
