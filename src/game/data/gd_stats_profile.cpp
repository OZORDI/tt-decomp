/**
 * gd_stats_profile.cpp — descriptions of the saved statistics for the parser
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each structure is registered once when the game starts.
 */

#include "gd_stats_profile.hpp"

#include <cstddef>

#include "rage/par_register.hpp"

rage::parStructure* g_pStatsProfileStructure = nullptr;             // @ 0x8260649C
rage::parStructure* g_pStatsProfileGroupStructure = nullptr;        // @ 0x826064A0
rage::parStructure* g_pStatsProfileNamedGroupStructure = nullptr;   // @ 0x826064A4

namespace {

// gdStatsProfileNamedGroup
rage::parMemberStringData s_nameMember = rage::parStringMember("Name", 0x20);                       // @ 0x825C6254
rage::parMemberSimpleData s_namedInt = rage::parSimpleMember("Item", rage::PAR_MEMBER_INT);         // @ 0x825C6264
rage::parMemberArrayData s_namedInts = rage::parArrayMember<int32_t>("Ints", &s_namedInt);          // @ 0x825CB488
rage::parMemberSimpleData s_namedFloat = rage::parSimpleMember("Item", rage::PAR_MEMBER_FLOAT);     // @ 0x825C6274
rage::parMemberArrayData s_namedFloats = rage::parArrayMember<float>("Floats", &s_namedFloat);      // @ 0x825CB4B0
rage::parMemberData* const s_namedGroupMembers[] = {        // @ 0x825C6284
    &s_nameMember, &s_namedInts, &s_namedFloats, nullptr};

// gdStatsProfileGroup
rage::parMemberSimpleData s_int = rage::parSimpleMember("Item", rage::PAR_MEMBER_INT);          // @ 0x825C6228
rage::parMemberArrayData s_ints = rage::parArrayMember<int32_t>("Ints", &s_int);                // @ 0x825CB438
rage::parMemberSimpleData s_float = rage::parSimpleMember("Item", rage::PAR_MEMBER_FLOAT);      // @ 0x825C6238
rage::parMemberArrayData s_floats = rage::parArrayMember<float>("Floats", &s_float);            // @ 0x825CB460
rage::parMemberData* const s_groupMembers[] = {&s_ints, &s_floats, nullptr};                    // @ 0x825C6248

// gdStatsProfile
rage::parMemberStructData s_values = rage::parStructMember("NonCharacterStats");    // @ 0x825C61B4
rage::parMemberStructData s_character = rage::parStructMember("Item");              // @ 0x825C61E8
/** The parser sets the number of elements with 0x821E7908, which goes to 0x821E7AD0. */
rage::parMemberArrayData s_characters =                                             // @ 0x825CB410
    rage::parArrayMember<gdStatsProfileNamedGroup>("CharacterStats", &s_character);
rage::parMemberData* const s_profileMembers[] = {&s_values, &s_characters, nullptr};    // @ 0x825C621C

}  // namespace

/** gdStatsProfileNamedGroup::GetStructure @ 0x821E0D48 | size: 0xC */
rage::parStructure* gdStatsProfileNamedGroup::GetStructure() const {
    return g_pStatsProfileNamedGroupStructure;
}

/** gdStatsProfileNamedGroup::RegisterStructure @ 0x821E1448 | size: 0x168. The parser makes objects with 0x821E7A40. */
void gdStatsProfileNamedGroup::RegisterStructure() {
    rage::parRegisterStructure<gdStatsProfileNamedGroup>(
        g_pStatsProfileNamedGroupStructure, "gdStatsProfileNamedGroup", s_namedGroupMembers,
        {offsetof(gdStatsProfileNamedGroup, m_name), offsetof(gdStatsProfileNamedGroup, m_ints),
         offsetof(gdStatsProfileNamedGroup, m_floats)});
}

/** gdStatsProfileGroup::GetStructure @ 0x821E0DB8 | size: 0xC */
rage::parStructure* gdStatsProfileGroup::GetStructure() const {
    return g_pStatsProfileGroupStructure;
}

/** gdStatsProfileGroup::RegisterStructure @ 0x821E12D0 | size: 0x178. The parser makes objects with 0x821E79B8. */
void gdStatsProfileGroup::RegisterStructure() {
    rage::parRegisterStructure<gdStatsProfileGroup>(
        g_pStatsProfileGroupStructure, "gdStatsProfileGroup", s_groupMembers,
        {offsetof(gdStatsProfileGroup, m_ints), offsetof(gdStatsProfileGroup, m_floats)});
}

/** gdStatsProfile::GetStructure @ 0x821E0EA0 | size: 0xC */
rage::parStructure* gdStatsProfile::GetStructure() const {
    return g_pStatsProfileStructure;
}

/** gdStatsProfile::RegisterStructure @ 0x821E1130 | size: 0x1A0. The parser makes objects with 0x821E7910. */
void gdStatsProfile::RegisterStructure() {
    s_values.m_structureName = g_pStatsProfileGroupStructure->m_name;
    s_character.m_structureName = g_pStatsProfileNamedGroupStructure->m_name;
    rage::parRegisterStructure<gdStatsProfile>(
        g_pStatsProfileStructure, "gdStatsProfile", s_profileMembers,
        {offsetof(gdStatsProfile, m_values), offsetof(gdStatsProfile, m_characters)});
}
