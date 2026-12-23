/**
 * pong_hair_data.cpp - look of a creature's hair
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * TODO: what draws the hair (0x820CFF60) is not decompiled.
 */

#include "pong_hair_data.hpp"

// Registers a field for the XML reader; type 6 is a float, 9 a vector. @ 0x82177B60
extern "C" void RegisterTuningField(void* parser, int type, const char* name, void* field, int unk1, int unk0);

/** The resource constructor of grcVertexBuffer. @ 0x821574A0 */
extern void grcVertexBuffer_Restore(void* vertices, const rage::ResourceMap& map);

namespace {

constexpr int kFloatField = 6;
constexpr int kVectorField = 9;

}  // namespace

/** pongHairData::pongHairData @ 0x820D03E8 | size: 0x108 */
pongHairData::pongHairData(const rage::ResourceMap& map) : parFileIO(map) {
    m_unk08 = 0;
    rage::Relocate(m_vertices, map);
    if (m_vertices != nullptr) {
        grcVertexBuffer_Restore(m_vertices, map);
    }
    rage::Relocate(m_unkE0, map);
}

/** pongHairData::RegisterFields @ 0x820CFC68 | size: 0x1B4 */
void pongHairData::RegisterFields(void* parser) {
    RegisterTuningField(parser, kFloatField, "m_primaryShift", &m_primaryShift, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_secondaryShift", &m_secondaryShift, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_midTanShiftScale", &m_midTanShiftScale, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_tanShiftScale", &m_tanShiftScale, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_noiseScale", &m_noiseScale, 1, 0);
    RegisterTuningField(parser, kVectorField, "m_diffuseColor", m_diffuseColor, 1, 0);
    RegisterTuningField(parser, kVectorField, "m_specularColor1", m_specularColor1, 1, 0);
    RegisterTuningField(parser, kVectorField, "m_specularColor2", m_specularColor2, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_specExp1", &m_specExp1, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_specExp2", &m_specExp2, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_hairShellScale", &m_hairShellScale, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_normalShift", &m_normalShift, 1, 0);
}
