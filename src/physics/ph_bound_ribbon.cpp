/**
 * ph_bound_ribbon.cpp — rage::phBoundRibbon (vtable 0x820589BC) and
 * rage::phBoundSurface.
 *
 * Only the ribbon's constructor and material slots are decompiled.
 */

#include "ph_bound_layout.hpp"
#include "ph_physics.hpp"

void ph_AdvanceSegmentedPtr(void* resource, void* pointer);  // @ 0x820C3870, relocates one pointer

/** @ 0x8229D8D0 | size: 0xA0 */
void phBoundRibbon_Constructor(void* self) {
    phBound_Constructor(self);

    phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    ribbon->m_pVtable = 0x820589BC;
    ribbon->m_type = PH_BOUND_RIBBON;
    ribbon->m_radiusAboutCentroid = 1.0f;
    ribbon->m_radiusAboutOrigin = 1.0f;
    ribbon->m_centroidOffset = phSplat(0.0f);
    ribbon->m_materialId = 0;
    ribbon->m_unk74[0] = 0;
    ribbon->m_unk74[1] = 0;
    ribbon->m_unk74[2] = 0;
    ribbon->m_unk80 = 1.0f;
    ribbon->m_unk88 = -1;
    for (uint32_t& word : ribbon->m_unk90) {
        word = 0;
    }
}

/** Resource constructor @ 0x822A2668 | size: 0x2E0. Relocates every pointer of a ribbon loaded in place. */
void phBoundRibbon_ResourceConstructor(void* self, void* resource) {
    phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    ribbon->m_pVtable = 0x820589BC;
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_unk74[0]);
    for (int i = 0; i < static_cast<int>(ribbon->m_unk74[1]); i++) {
        ph_AdvanceSegmentedPtr(resource, phGuestPtr<uint32_t>(ribbon->m_unk74[0]) + i);
    }
    const int kPointers[] = {5, 6, 7, 8, 9, 10, 0, 1, 2, 3, 4};  // words from +0x90
    for (int index : kPointers) {
        ph_AdvanceSegmentedPtr(resource, &ribbon->m_unk90[index]);
    }
}

/** Slot 11 @ 0x8229D6A0 | size: 0x20 */
void phBoundRibbon_SelectMaterial(const void* self) {
    phBound_SelectMaterial(phLayout<phBoundRibbonLayout>(self)->m_materialId);
}

/** Slot 12 @ 0x8229D6C0 | size: 0x8 */
uint32_t phBoundRibbon_GetMaterial(const void* self) {
    return phLayout<phBoundRibbonLayout>(self)->m_materialId;
}

/** Slot 13 @ 0x8229D6C8 | size: 0x8 */
void phBoundRibbon_SetMaterial(void* self, uint32_t materialId) {
    phLayout<phBoundRibbonLayout>(self)->m_materialId = materialId;
}

/**
 * @ 0x82294AB8 | size: 0xD4
 *
 * Field-by-field copy of a 0xB0-byte, 16-byte-aligned record. It is called
 * only from the geometry code around 0x822949C8..0x82295400 and 0x822B9254,
 * so the record is probably not a ribbon; its class is not known. Bytes
 * 0x14..0x1F and 0x5D..0x5F are padding and are not copied.
 */
void rage::phBoundRibbon::CopyFrom(const rage::phBoundRibbon* source) {
    const uint8_t* from = reinterpret_cast<const uint8_t*>(source);
    uint8_t* to = reinterpret_cast<uint8_t*>(this);
    memcpy(to + 0x00, from + 0x00, 0x14);
    memcpy(to + 0x20, from + 0x20, 0x30);
    memcpy(to + 0x50, from + 0x50, 0x0C);
    to[0x5C] = from[0x5C];
    memcpy(to + 0x60, from + 0x60, 0x48);
}

/**
 * phBoundSurface slot 38 @ 0x822AFE88 | size: 0x12C
 *
 * Bilinear lookup in a 32 x 32 height grid with two units between samples,
 * centred on the origin. Samples past the last row or column count as 0.
 */
float rage::phBoundSurface::SampleHeightBilinear(float fx, float fy) {
    const uint32_t surfaceData = reinterpret_cast<const uint32_t*>(this)[0x70 / 4];
    if (surfaceData == 0) {
        return 0.0f;
    }
    const float* heights = phGuestPtr<const float>(phGuestPtr<const uint32_t>(surfaceData)[0x2000 / 4]);

    const float x = fx * 0.5f;
    const float y = fy * 0.5f;
    const int column = static_cast<int>(x + 16.0f);
    const int row = static_cast<int>(y + 16.0f);
    const float* sample = heights + row * 32 + column;
    const float h00 = sample[0];
    const float h10 = column < 31 ? sample[1] : 0.0f;
    const float h01 = row < 31 ? sample[32] : 0.0f;
    const float h11 = (column < 31 && row < 31) ? sample[33] : 0.0f;

    const float tx = x - (static_cast<float>(column) - 16.0f);
    const float ty = y - (static_cast<float>(row) - 16.0f);
    return tx * ty * h00 + (1.0f - tx) * ty * h10 + tx * (1.0f - ty) * h01 + (1.0f - tx) * (1.0f - ty) * h11;
}
