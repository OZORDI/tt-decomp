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

const char kNamedGroupName[] = "gdStatsProfileNamedGroup";
const char kGroupName[] = "gdStatsProfileGroup";

// gdStatsProfileNamedGroup
rage::parMemberStringData s_nameMember =
    rage::parStringMember("Name", offsetof(gdStatsProfileNamedGroup, m_name), 0x20);
rage::parMemberSimpleData s_namedInt = rage::parSimpleMember("Item", 0, rage::PAR_MEMBER_INT);
rage::parMemberArrayData s_namedInts =
    rage::parArrayMember<int32_t>("Ints", offsetof(gdStatsProfileNamedGroup, m_ints), &s_namedInt);
rage::parMemberSimpleData s_namedFloat = rage::parSimpleMember("Item", 0, rage::PAR_MEMBER_FLOAT);
rage::parMemberArrayData s_namedFloats =
    rage::parArrayMember<float>("Floats", offsetof(gdStatsProfileNamedGroup, m_floats), &s_namedFloat);
rage::parMemberData* const s_namedGroupMembers[] = {&s_nameMember, &s_namedInts, &s_namedFloats, nullptr};

// gdStatsProfileGroup
rage::parMemberSimpleData s_int = rage::parSimpleMember("Item", 0, rage::PAR_MEMBER_INT);
rage::parMemberArrayData s_ints =
    rage::parArrayMember<int32_t>("Ints", offsetof(gdStatsProfileGroup, m_ints), &s_int);
rage::parMemberSimpleData s_float = rage::parSimpleMember("Item", 0, rage::PAR_MEMBER_FLOAT);
rage::parMemberArrayData s_floats =
    rage::parArrayMember<float>("Floats", offsetof(gdStatsProfileGroup, m_floats), &s_float);
rage::parMemberData* const s_groupMembers[] = {&s_ints, &s_floats, nullptr};

// gdStatsProfile
rage::parMemberStructData s_values =
    rage::parStructMember("NonCharacterStats", offsetof(gdStatsProfile, m_values), kGroupName);
rage::parMemberStructData s_character = rage::parStructMember("Item", 0, kNamedGroupName);
/** The parser sets the number of elements with 0x821E7908, which goes to 0x821E7AD0. */
rage::parMemberArrayData s_characters = rage::parArrayMember<gdStatsProfileNamedGroup>(
    "CharacterStats", offsetof(gdStatsProfile, m_characters), &s_character);
rage::parMemberData* const s_profileMembers[] = {&s_values, &s_characters, nullptr};

}  // namespace

/** gdStatsProfileNamedGroup::GetStructure @ 0x821E0D48 | size: 0xC */
rage::parStructure* gdStatsProfileNamedGroup::GetStructure() const {
    return g_pStatsProfileNamedGroupStructure;
}

/** gdStatsProfileNamedGroup::RegisterStructure @ 0x821E1448 | size: 0x168. The parser makes objects with 0x821E7A40. */
void gdStatsProfileNamedGroup::RegisterStructure() {
    rage::parRegisterStructure<gdStatsProfileNamedGroup>(g_pStatsProfileNamedGroupStructure, kNamedGroupName,
                                                         s_namedGroupMembers);
}

/** gdStatsProfileGroup::GetStructure @ 0x821E0DB8 | size: 0xC */
rage::parStructure* gdStatsProfileGroup::GetStructure() const {
    return g_pStatsProfileGroupStructure;
}

/** gdStatsProfileGroup::RegisterStructure @ 0x821E12D0 | size: 0x178. The parser makes objects with 0x821E79B8. */
void gdStatsProfileGroup::RegisterStructure() {
    rage::parRegisterStructure<gdStatsProfileGroup>(g_pStatsProfileGroupStructure, kGroupName, s_groupMembers);
}

/** gdStatsProfile::GetStructure @ 0x821E0EA0 | size: 0xC */
rage::parStructure* gdStatsProfile::GetStructure() const {
    return g_pStatsProfileStructure;
}

/** gdStatsProfile::RegisterStructure @ 0x821E1130 | size: 0x1A0. The parser makes objects with 0x821E7910. */
void gdStatsProfile::RegisterStructure() {
    rage::parRegisterStructure<gdStatsProfile>(g_pStatsProfileStructure, "gdStatsProfile", s_profileMembers);
}
