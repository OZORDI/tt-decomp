/**
 * fx_light_shaft_tune.cpp — Settings of a shaft of light
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "graphics/fx_light_shaft_tune.hpp"

#include <cstddef>

#include "rage/data/xml_field_types.hpp"

/** Binds an XML attribute to a field. @ 0x821A8F58 */
extern void RegisterSerializedField(void* object, const char* name, void* field, const void* type, int flags);

#if defined(__powerpc__)
static_assert(offsetof(fxLightShaftTune, m_useSquareCookie) == 0xB4, "wrong fxLightShaftTune layout");
static_assert(sizeof(fxLightShaftTune) == 0xC0, "size of fxLightShaftTune");
#endif

// The constructor is at 0x823797F0, the function that creates an object at 0x82379978.

/** fxLightShaftTune::IsType @ 0x82379920 | size: 0x48 */
bool fxLightShaftTune::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, 0x825C2EA8);
}

/** fxLightShaftTune::RegisterFields @ 0x823799E0 | size: 0x1F0 */
void fxLightShaftTune::RegisterFields() {
    RegisterSerializedField(this, "m_pos_d", &m_matrix.m_aRows[3], &g_vectorFieldType, 0);
    RegisterSerializedField(this, "m_lookAtPos", &m_lookAtPos, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "m_alignNearClipPlaneToXAxis", &m_alignNearClipPlaneToXAxis, &g_boolFieldType, 0);
    RegisterSerializedField(this, "m_lightFalloffDist", &m_lightFalloffDist, &g_floatFieldType, 0);
    RegisterSerializedField(this, "m_lightFalloffExp", &m_lightFalloffExp, &g_floatFieldType, 0);
    RegisterSerializedField(this, "m_sampleColorMod", &m_sampleColorMod, &g_floatFieldType, 0);
    RegisterSerializedField(this, "m_ptxColorMod", &m_ptxColorMod, &g_vector4FieldType, 0);
    RegisterSerializedField(this, "m_noiseScale", &m_noiseScale, &g_floatFieldType, 0);
    RegisterSerializedField(this, "m_spotlightWidth", &m_spotlightWidth, &g_floatFieldType, 0);
    RegisterSerializedField(this, "m_spotlightHeight", &m_spotlightHeight, &g_floatFieldType, 0);
    RegisterSerializedField(this, "m_nearSize", &m_nearSize, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "m_farSize", &m_farSize, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "m_useSinglePlane", &m_useSinglePlane, &g_boolFieldType, 0);
    RegisterSerializedField(this, "m_fullBillboard", &m_fullBillboard, &g_boolFieldType, 0);
    RegisterSerializedField(this, "m_ortho", &m_ortho, &g_boolFieldType, 0);
    RegisterSerializedField(this, "m_useSquareCookie", &m_useSquareCookie, &g_boolFieldType, 0);
}
