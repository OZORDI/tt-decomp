/**
 * motion_controls.cpp — the setting Motion Controls and its file
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. For checks, the variable TT_MOTION sets it for one run: 0 or 1. It is not saved then.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/motion_controls.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>

#include "game/match/pong_context.hpp"
#include "game/pong_shell.hpp"
#include "platform/host_files.h"

namespace motion {

namespace {

std::atomic<bool> s_isOn{false};
std::atomic<bool> s_isNew{false};
bool              s_isForOneRun = false;
std::once_flag    s_isLoaded;

std::string GetPath() {
    return std::string(hostFiles_GetSavedDataFolder()) + "/controls.txt";
}

void Load() {
    if (const char* const pText = std::getenv("TT_MOTION")) {
        s_isForOneRun = true;
        s_isOn = std::atoi(pText) != 0;
        return;
    }
    if (std::FILE* const pFile = std::fopen(GetPath().c_str(), "r")) {
        int value = 0;
        if (std::fscanf(pFile, "motion=%d", &value) == 1) {
            s_isOn = value != 0;
        }
        std::fclose(pFile);
    }
}

}  // namespace

bool IsOn() {
    std::call_once(s_isLoaded, Load);
    return s_isOn;
}

void Set(bool isOn) {
    std::call_once(s_isLoaded, Load);
    if (s_isOn.exchange(isOn) != isOn) {
        s_isNew = true;
    }
}

void Save() {
    if (!s_isNew.exchange(false) || s_isForOneRun) {
        return;
    }
    std::FILE* const pFile = std::fopen(GetPath().c_str(), "w");
    if (pFile == nullptr) {
        std::fprintf(stderr, "[input] the controls cannot be saved in %s\n", GetPath().c_str());
        return;
    }
    std::fprintf(pFile, "motion=%d\n", s_isOn ? 1 : 0);
    std::fclose(pFile);
}

bool IsWanted() {
    return IsOn() && g_pShell != nullptr && g_pShell->m_currentState == GAME_STATE_GAME;
}

}  // namespace motion

#endif  // TT_PLATFORM_APPLE
