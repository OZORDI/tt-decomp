/**
 * gd_options_data.cpp — options of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * TODO: the descriptions of the two saved classes for rage::par, made when
 * the program starts @ 0x82211780 and 0x82211978.
 */

#include "gd_options_data.hpp"

#include <cstddef>

#include "rage/par_register.hpp"
#include <strings.h>

#include "gd_unlock_internal.hpp"
#include "gd_vibration_data.hpp"
#include "rage/sys_param.hpp"

sysParam PARAM_musicvol("musicvol");            // @ 0x825CB5C0
sysParam PARAM_sfxvol("sfxvol");                // @ 0x825CB5D4
sysParam PARAM_speechvol("speechvol");          // @ 0x825CB5E8
sysParam PARAM_announcervol("announcervol");    // @ 0x825CB5FC
sysParam PARAM_crowdvol("crowdvol");            // @ 0x825CB610
sysParam PARAM_language("language");            // @ 0x825CB624

rage::parStructure* g_pOptionsValuesStructure;          // @ 0x826064D4
rage::parStructure* g_pProfileOptionsValuesStructure;   // @ 0x826064D8

extern void PostGameMessage(int messageId, int targets, int count, void* arguments);    // @ 0x8225E6E0
extern "C" uint32_t XGetLanguage();                                             // @ 0x82585CFC
/** The gamer's choice in the settings of the console. @ 0x82369F18 */

namespace {

enum Message {
    MESSAGE_PROFILE_LOADED = 0x2013,        // carries a controller
    MESSAGE_VIBRATION_CHANGED = 0x2014,     // the same
};
const int kMessageTargets = 0x80;

/** What XGetLanguage returns. */
enum ConsoleLanguage {
    XC_LANGUAGE_GERMAN = 3,
    XC_LANGUAGE_FRENCH = 4,
    XC_LANGUAGE_SPANISH = 5,
    XC_LANGUAGE_ITALIAN = 6,
};

constexpr rage::parMemberSimpleData IntOption(const char* name) {
    return rage::parSimpleMember(name, rage::PAR_MEMBER_INT);
}

constexpr rage::parMemberSimpleData BoolOption(const char* name) {
    return rage::parSimpleMember(name, rage::PAR_MEMBER_BOOL);
}

rage::parMemberSimpleData s_difficulty = IntOption("Difficulty");                  // @ 0x825C5C80
rage::parMemberSimpleData s_pointsPerGame = IntOption("PointsPerGame");            // @ 0x825C5C90
rage::parMemberSimpleData s_gamesPerMatch = IntOption("GamesPerMatch");            // @ 0x825C5CA0
rage::parMemberSimpleData s_pointsPerServe = IntOption("PointsPerServe");          // @ 0x825C5CB0
rage::parMemberSimpleData s_speakers = IntOption("Speakers");                      // @ 0x825C5CC0
rage::parMemberSimpleData s_musicVolume = IntOption("MusicVol");                   // @ 0x825C5CD0
rage::parMemberSimpleData s_sfxVolume = IntOption("SfxVol");                       // @ 0x825C5CE0
rage::parMemberSimpleData s_speechVolume = IntOption("SpeechVol");                 // @ 0x825C5CF0
rage::parMemberSimpleData s_announcerVolume = IntOption("AnnouncerVol");           // @ 0x825C5D00
rage::parMemberSimpleData s_crowdVolume = IntOption("CrowdVol");                   // @ 0x825C5D10
rage::parMemberSimpleData s_brightness = IntOption("Brightness");                  // @ 0x825C5D20
rage::parMemberSimpleData s_helpTips = BoolOption("ShowTips");                     // @ 0x825C5D30
rage::parMemberSimpleData s_inlineCamera = BoolOption("EnableInlineCamera");       // @ 0x825C5D40
rage::parMemberSimpleData s_singlePlayerCamera = IntOption("SinglePlayerCamera");  // @ 0x825C5D50
rage::parMemberSimpleData s_multiPlayerCamera = IntOption("MultiPlayerCamera");    // @ 0x825C5D60
rage::parMemberData* const s_optionsMembers[] = {        // @ 0x825C5D70
    &s_difficulty, &s_pointsPerGame, &s_gamesPerMatch, &s_pointsPerServe, &s_speakers, &s_musicVolume,
    &s_sfxVolume, &s_speechVolume, &s_announcerVolume, &s_crowdVolume, &s_brightness, &s_helpTips,
    &s_inlineCamera, &s_singlePlayerCamera, &s_multiPlayerCamera, nullptr,
};

rage::parMemberSimpleData s_controllerConfig = IntOption("ControllerConfig");                         // @ 0x825C5DB0
rage::parMemberSimpleData s_autoFocus = BoolOption("AutoFocus");                                      // @ 0x825C5DC0
rage::parMemberData* const s_profileOptionsMembers[] = {&s_controllerConfig, &s_autoFocus, nullptr};  // @ 0x825C5DD0

/** 10 without the parameter. */
int32_t GetVolume(const sysParam& parameter) {
    int volume = 10;
    parameter.Get(volume);
    return volume;
}

int32_t GetLanguage() {
    const char* const name = PARAM_language.GetValue() != nullptr ? PARAM_language.GetValue() : "en";
    if (strcasecmp(name, "es") == 0) {
        return gdOptionsValues::LANGUAGE_SPANISH;
    }
    if (strcasecmp(name, "jp") == 0) {
        return gdOptionsValues::LANGUAGE_JAPANESE;
    }
    switch (XGetLanguage()) {
        case XC_LANGUAGE_GERMAN:
            return gdOptionsValues::LANGUAGE_GERMAN;
        case XC_LANGUAGE_FRENCH:
            return gdOptionsValues::LANGUAGE_FRENCH;
        case XC_LANGUAGE_SPANISH:
            return gdOptionsValues::LANGUAGE_SPANISH;
        case XC_LANGUAGE_ITALIAN:
            return gdOptionsValues::LANGUAGE_ITALIAN;
        default:
            return gdOptionsValues::LANGUAGE_ENGLISH;
    }
}

template <typename Values>
void AddValuesTo(rage::parRTStructure* list, Values& values) {
    rage::parMember* const member = list->AddStructure("OPTIONS", values.GetStructure());
    member->GetMemberData().m_offset = reinterpret_cast<uintptr_t>(&values);
}

}  // namespace

/** gdOptionsValues::GetStructure @ 0x82211770 | size: 0xC */
rage::parStructure* gdOptionsValues::GetStructure() const {
    return g_pOptionsValuesStructure;
}

/** gdProfileOptionsValues::GetStructure @ 0x82211760 | size: 0xC */
rage::parStructure* gdProfileOptionsValues::GetStructure() const {
    return g_pProfileOptionsValuesStructure;
}

/** gdOptionsValues::RegisterStructure @ 0x82211780 | size: 0x1F8. The parser makes objects with 0x82212018. */
void gdOptionsValues::RegisterStructure() {
    rage::parRegisterStructure<gdOptionsValues>(
        g_pOptionsValuesStructure, "gdOptionsValues", s_optionsMembers,
        {offsetof(gdOptionsValues, m_difficulty), offsetof(gdOptionsValues, m_pointsPerGame),
         offsetof(gdOptionsValues, m_gamesPerMatch), offsetof(gdOptionsValues, m_pointsPerServe),
         offsetof(gdOptionsValues, m_speakers),
         offsetof(gdOptionsValues, m_volumes[gdOptionsValues::VOLUME_MUSIC]),
         offsetof(gdOptionsValues, m_volumes[gdOptionsValues::VOLUME_SFX]),
         offsetof(gdOptionsValues, m_volumes[gdOptionsValues::VOLUME_SPEECH]),
         offsetof(gdOptionsValues, m_volumes[gdOptionsValues::VOLUME_ANNOUNCER]),
         offsetof(gdOptionsValues, m_volumes[gdOptionsValues::VOLUME_CROWD]),
         offsetof(gdOptionsValues, m_brightness), offsetof(gdOptionsValues, m_bHelpTips),
         offsetof(gdOptionsValues, m_bInlineCamera), offsetof(gdOptionsValues, m_singlePlayerCamera),
         offsetof(gdOptionsValues, m_multiPlayerCamera)});
}

/** gdProfileOptionsValues::RegisterStructure @ 0x82211978 | size: 0x178. The parser makes objects with 0x822120D8. */
void gdProfileOptionsValues::RegisterStructure() {
    rage::parRegisterStructure<gdProfileOptionsValues>(
        g_pProfileOptionsValuesStructure, "gdProfileOptionsValues", s_profileOptionsMembers,
        {offsetof(gdProfileOptionsValues, m_controllerConfig), offsetof(gdProfileOptionsValues, m_bAutoFocus)});
}

/** gdOptionsData::gdOptionsData @ 0x82211AF0 | size: 0x2F0 */
gdOptionsData::gdOptionsData() {
    RegisterMessageSink(this);
    m_values.m_volumes[gdOptionsValues::VOLUME_MUSIC] = GetVolume(PARAM_musicvol);
    m_values.m_volumes[gdOptionsValues::VOLUME_SFX] = GetVolume(PARAM_sfxvol);
    m_values.m_volumes[gdOptionsValues::VOLUME_SPEECH] = GetVolume(PARAM_speechvol);
    m_values.m_volumes[gdOptionsValues::VOLUME_ANNOUNCER] = GetVolume(PARAM_announcervol);
    m_values.m_volumes[gdOptionsValues::VOLUME_CROWD] = GetVolume(PARAM_crowdvol);
    m_values.m_language = GetLanguage();
}

/** gdOptionsData::AddProfileTo @ 0x82211F58 | size: 0xC0 */
int gdOptionsData::AddProfileTo(rage::parRTStructure* list, int controller) {
    if (controller == kProfileCount) {
        AddValuesTo(list, m_values);
    } else {
        AddValuesTo(list, m_profiles[controller]);
    }
    return 0;
}

/** gdOptionsData::OnMessage @ 0x82211DE0 | size: 0x178 */
void gdOptionsData::OnMessage(const pongMessage* message) {
    if (message->m_id != MESSAGE_PROFILE_LOADED) {
        return;
    }
    int controller = 0;
    Message_ReadArguments(message, "i", &controller);
    if (static_cast<uint32_t>(controller) >= kProfileCount) {
        return;
    }
    const pongLiveManager::Gamer* const gamer = &g_pLiveManager->m_gamers[controller];
    if (gamer == nullptr || !gamer->IsSignedIn()) {
        return;
    }
    const bool vibration = gamer->m_settings.IsVibrationWanted();
    if (vibration == m_profiles[controller].m_bVibration) {
        return;
    }
    if (!vibration) {
        g_pVibMgr->m_pVibrators[controller]->Stop();
    }
    g_pOptionsData->m_profiles[controller].m_bVibration = vibration;
    PostGameMessage(MESSAGE_VIBRATION_CHANGED, kMessageTargets, 1, &controller);
}
