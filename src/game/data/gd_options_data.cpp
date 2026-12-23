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
extern bool pongLiveManager_IsGamerSignedIn(const void* gamer);    // @ 0x823695A8
/** The gamer's choice in the settings of the console. @ 0x82369F18 */
extern bool pongLiveManager_IsVibrationWanted(const void* profileSettings);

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

rage::parMemberSimpleData IntOption(const char* name, uintptr_t offset) {
    return rage::parSimpleMember(name, offset, rage::PAR_MEMBER_INT);
}

rage::parMemberSimpleData VolumeOption(const char* name, int volume) {
    return IntOption(name, offsetof(gdOptionsValues, m_volumes) + volume * sizeof(int32_t));
}

rage::parMemberSimpleData s_difficulty = IntOption("Difficulty", offsetof(gdOptionsValues, m_difficulty));
rage::parMemberSimpleData s_pointsPerGame = IntOption("PointsPerGame", offsetof(gdOptionsValues, m_pointsPerGame));
rage::parMemberSimpleData s_gamesPerMatch = IntOption("GamesPerMatch", offsetof(gdOptionsValues, m_gamesPerMatch));
rage::parMemberSimpleData s_pointsPerServe =
    IntOption("PointsPerServe", offsetof(gdOptionsValues, m_pointsPerServe));
rage::parMemberSimpleData s_speakers = IntOption("Speakers", offsetof(gdOptionsValues, m_speakers));
rage::parMemberSimpleData s_musicVolume = VolumeOption("MusicVol", gdOptionsValues::VOLUME_MUSIC);
rage::parMemberSimpleData s_sfxVolume = VolumeOption("SfxVol", gdOptionsValues::VOLUME_SFX);
rage::parMemberSimpleData s_speechVolume = VolumeOption("SpeechVol", gdOptionsValues::VOLUME_SPEECH);
rage::parMemberSimpleData s_announcerVolume = VolumeOption("AnnouncerVol", gdOptionsValues::VOLUME_ANNOUNCER);
rage::parMemberSimpleData s_crowdVolume = VolumeOption("CrowdVol", gdOptionsValues::VOLUME_CROWD);
rage::parMemberSimpleData s_brightness = IntOption("Brightness", offsetof(gdOptionsValues, m_brightness));
rage::parMemberSimpleData s_helpTips =
    rage::parSimpleMember("ShowTips", offsetof(gdOptionsValues, m_bHelpTips), rage::PAR_MEMBER_BOOL);
rage::parMemberSimpleData s_inlineCamera =
    rage::parSimpleMember("EnableInlineCamera", offsetof(gdOptionsValues, m_bInlineCamera), rage::PAR_MEMBER_BOOL);
rage::parMemberSimpleData s_singlePlayerCamera =
    IntOption("SinglePlayerCamera", offsetof(gdOptionsValues, m_singlePlayerCamera));
rage::parMemberSimpleData s_multiPlayerCamera =
    IntOption("MultiPlayerCamera", offsetof(gdOptionsValues, m_multiPlayerCamera));
rage::parMemberData* const s_optionsMembers[] = {
    &s_difficulty, &s_pointsPerGame, &s_gamesPerMatch, &s_pointsPerServe, &s_speakers, &s_musicVolume,
    &s_sfxVolume, &s_speechVolume, &s_announcerVolume, &s_crowdVolume, &s_brightness, &s_helpTips,
    &s_inlineCamera, &s_singlePlayerCamera, &s_multiPlayerCamera, nullptr,
};

rage::parMemberSimpleData s_controllerConfig =
    IntOption("ControllerConfig", offsetof(gdProfileOptionsValues, m_controllerConfig));
rage::parMemberSimpleData s_autoFocus =
    rage::parSimpleMember("AutoFocus", offsetof(gdProfileOptionsValues, m_bAutoFocus), rage::PAR_MEMBER_BOOL);
rage::parMemberData* const s_profileOptionsMembers[] = {&s_controllerConfig, &s_autoFocus, nullptr};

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

/** gdOptionsValues::RegisterStructure @ 0x82211780 | size: 0x1F8 */
void gdOptionsValues::RegisterStructure() {
    rage::parRegisterStructure<gdOptionsValues>(g_pOptionsValuesStructure, "gdOptionsValues", s_optionsMembers);
}

/** gdProfileOptionsValues::RegisterStructure @ 0x82211978 | size: 0x178 */
void gdProfileOptionsValues::RegisterStructure() {
    rage::parRegisterStructure<gdProfileOptionsValues>(g_pProfileOptionsValuesStructure, "gdProfileOptionsValues",
                                                       s_profileOptionsMembers);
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
    const LiveManagerUnlocks::Gamer* const gamer = &g_pLiveManager->m_gamers[controller];
    if (gamer == nullptr || !pongLiveManager_IsGamerSignedIn(gamer)) {
        return;
    }
    const bool vibration = pongLiveManager_IsVibrationWanted(gamer->m_settings);
    if (vibration == m_profiles[controller].m_bVibration) {
        return;
    }
    if (!vibration) {
        g_pVibMgr->m_pVibrators[controller]->Stop();
    }
    g_pOptionsData->m_profiles[controller].m_bVibration = vibration;
    PostGameMessage(MESSAGE_VIBRATION_CHANGED, kMessageTargets, 1, &controller);
}
