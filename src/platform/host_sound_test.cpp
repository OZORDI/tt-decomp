/**
 * host_sound_test.cpp — lets the sounds of a match play without a match
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A match needs characters, and their files cannot be used yet. With TT_SOUND_TEST=1 this
 * takes the first level with a crowd as soon as the menu is there, loads the sound banks of its match and plays: the ball
 * on the table at eight places around the listener, the noise of the hall, two reactions of the crowd and the announcer.
 * The log tells when each one starts, so that a recording (TT_SOUND_FILE) can be compared with the banks.
 */

#include "platform/host_sound_test.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>

#include "game/audio/pong_ambience_player.hpp"
#include "game/audio/pong_announcer.hpp"
#include "game/audio/pong_audio_data.hpp"
#include "game/audio/pong_audio_manager.hpp"
#include "game/audio/pong_music_player.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/ball/pong_ball_audio.hpp"
#include "game/ball/pong_ball_internal.hpp"
#include "graphics/fx_ambient_mgr.hpp"
#include "graphics/fx_crowd.hpp"
#include "rage/audio/aud_control.hpp"

extern gmBallNode* g_activeBallNodePtr;  // @ 0x82606570

namespace {

constexpr float kHeight = 1.0f;    // of the listener and the ball, above the table

struct Place {
    const char* m_pName;
    float       m_x;
    float       m_z;
};
constexpr Place kPlaces[] = {
    {"left", -3.0f, 0.0f},         {"right", 3.0f, 0.0f},      {"front", 0.0f, -3.0f},         {"behind", 0.0f, 3.0f},
    {"front left", -2.0f, -2.0f},  {"behind right", 2.0f, 2.0f}, {"front, 10 m", 0.0f, -10.0f}, {"front, 14 m", 0.0f, -14.0f},
};
constexpr int kPlaceCount = static_cast<int>(sizeof(kPlaces) / sizeof(kPlaces[0]));

pongAudioManager* GetAudio() {
    return static_cast<pongAudioManager*>(g_pAudioManager);
}

float GetSeconds() {
    static const auto s_start = std::chrono::steady_clock::now();
    return std::chrono::duration<float>(std::chrono::steady_clock::now() - s_start).count();
}

/** The listener looks along -Z, with X to the right. */
void PlaceListener() {
    rage::audMatrix matrix = {};
    matrix.m_aAxes[0].x = 1.0f;
    matrix.m_aAxes[1].y = 1.0f;
    matrix.m_aAxes[2].z = 1.0f;
    matrix.m_position.y = kHeight;
    rage::audListener::Add(matrix, nullptr);
}

/** The sounds depend on the size of the crowd, which comes with a level. This one has no spectators. */
void MakeCrowd() {
    alignas(fxCrowdManager) static uint8_t s_memory[sizeof(fxCrowdManager)];
    static aRandomizer s_order(1, false);
    auto* const pCrowd = reinterpret_cast<fxCrowdManager*>(s_memory);
    pCrowd->m_moods[0] = kCrowdNone;
    pCrowd->m_size = 1;
    pCrowd->m_pArchetypeOrder = &s_order;
    pCrowd->m_pUnusedOrder = &s_order;
    GetAmbientManager()->m_pCrowd = pCrowd;
}

bool LoadBanks() {
    for (int32_t level = 0; level < g_pLevelDataManager->m_levelCount; ++level) {
        if (g_pLevelDataManager->GetLevel(level)->m_bHasCrowd) {
            g_pGameData->m_level = level;
            MakeCrowd();
            pongAudioManager* const pAudio = GetAudio();
            pAudio->m_pMusicPlayer->Stop();
            pAudio->UnloadMatchBanks(true);
            pAudio->LoadMatchBanks();
            pAudio->m_isInFrontend = false;
            pAudio->m_isInGame = true;
            std::fprintf(stderr, "[sound] level %d: %s, %s, %s\n", level, pAudio->m_stageBankName, pAudio->m_ambienceBankName,
                         pAudio->m_levelBankName);
            return true;
        }
    }
    std::fprintf(stderr, "[sound] no level has a crowd\n");
    return false;
}

void HitTable(const Place& place) {
    constexpr float kHardImpact = 1.0f;
    pongBallAudio* const pBallAudio = phGuestPtr<pongBallInstance>(g_activeBallNodePtr->m_pInstance)->m_pAudio;
    const vec3 position = {place.m_x, kHeight, place.m_z, 0.0f};
    pBallAudio->m_tableContacts = 0;
    pBallAudio->m_contactFrame = -1000;
    const bool hasSound = pBallAudio->PreImpact(kHardImpact, BALL_HIT_TABLE, &position, 0);
    std::fprintf(stderr, "[sound] %.2f s: ball, %s%s\n", GetSeconds(), place.m_pName, hasSound ? "" : ", without a sound");
}

/** One step of the test; false after the last one. */
bool Play(int step) {
    if (step < kPlaceCount) {
        HitTable(kPlaces[step]);
        return true;
    }
    pongAudioManager* const pAudio = GetAudio();
    switch (step - kPlaceCount) {
    case 0:
        pAudio->m_pAmbiencePlayer->Start();
        std::fprintf(stderr, "[sound] %.2f s: noise of the hall\n", GetSeconds());
        return true;
    case 4:
        pAudio->m_pAmbiencePlayer->React(kCheerLarge, 1, 0.0f);
        std::fprintf(stderr, "[sound] %.2f s: the crowd cheers\n", GetSeconds());
        return true;
    case 10:
        pAudio->m_pAnnouncer->SayMatchIntroduction();
        std::fprintf(stderr, "[sound] %.2f s: the announcer\n", GetSeconds());
        return true;
    case 18:
        std::fprintf(stderr, "[sound] %.2f s: end\n", GetSeconds());
        return false;
    default:
        return true;
    }
}

}  // namespace

void hostSoundTest_Update() {
    constexpr int kFirstFrame = 1000;        // the menu is there
    constexpr float kSecondsPerStep = 1.0f;
    static bool isActive = std::getenv("TT_SOUND_TEST") != nullptr;
    static int frame = 0;
    static int step = 0;
    static float nextTime = 0.0f;
    if (!isActive || ++frame < kFirstFrame) {
        return;
    }
    if (frame == kFirstFrame) {
        isActive = g_activeBallNodePtr != nullptr && LoadBanks();
        nextTime = GetSeconds() + 3.0f;    // for the banks
        return;
    }
    PlaceListener();
    if (GetSeconds() >= nextTime) {
        nextTime += kSecondsPerStep;
        isActive = Play(step++);
    }
}
