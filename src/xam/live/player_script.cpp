/**
 * player_script.cpp - players without a server, for checks of the menus
 * Rockstar Presents Table Tennis
 */
#include "xam/live/player_script.hpp"

#include <cstdio>
#include <cstdlib>
#include <sstream>

#include "platform/host_renderer.hpp"

namespace xlive {

PlayerScript& PlayerScript::Get() {
    static PlayerScript& s_script = *new PlayerScript;
    return s_script;
}

PlayerScript::PlayerScript() {
    const char* const pText = std::getenv("TT_PLAYERS");
    std::istringstream text(pText != nullptr ? pText : "");
    for (std::string part; std::getline(text, part, ',');) {
        const size_t colon = part.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        Entry entry;
        const std::string time = part.substr(0, colon);
        entry.m_name = part.substr(colon + 1);
        entry.m_isAnswer = time == "ask";
        entry.m_picture = static_cast<uint32_t>(std::atoi(time.c_str()));
        m_entries.push_back(entry);
    }
}

void PlayerScript::SignInLocked(const std::string& name) {
    const std::string next = name == "-" ? "" : name;
    if (next != m_name) {
        m_name = next;
        ++m_changeCount;
        std::fprintf(stderr, "[live] a check: %s\n", m_name.empty() ? "nobody is signed in" : "a player is signed in");
    }
}

uint32_t PlayerScript::Update() {
    const uint32_t picture = hostRenderer_GetPictureNumber();
    const std::lock_guard lock(m_mutex);
    for (Entry& entry : m_entries) {
        if (!entry.m_isDone && !entry.m_isAnswer && picture >= entry.m_picture) {
            entry.m_isDone = true;
            SignInLocked(entry.m_name);
        }
    }
    if (m_isAsking && picture >= m_answerPicture) {
        for (const Entry& entry : m_entries) {
            if (entry.m_isAnswer) {
                SignInLocked(entry.m_name);
            }
        }
        m_isAsking = false;
    }
    return m_changeCount;
}

bool PlayerScript::GetPlayer(livePlayer* pPlayer) {
    constexpr uint64_t kKind = 0x0009000000000000;      // of an account on Xbox Live

    const std::lock_guard lock(m_mutex);
    uint64_t hash = 0xCBF29CE484222325;                 // FNV-1a: the same id for the same name
    for (const char c : m_name) {
        hash = (hash ^ static_cast<uint8_t>(c)) * 0x100000001B3;
    }
    pPlayer->m_xuid = kKind | (hash & 0xFFFFFFFFFFFF);
    pPlayer->m_isOnline = true;
    std::snprintf(pPlayer->m_name, sizeof(pPlayer->m_name), "%s", m_name.c_str());
    return !m_name.empty();
}

bool PlayerScript::Ask() {
    constexpr uint32_t kOpenPictures = 120;

    const std::lock_guard lock(m_mutex);
    for (const Entry& entry : m_entries) {
        if (entry.m_isAnswer) {
            m_answerPicture = hostRenderer_GetPictureNumber() + kOpenPictures;
            m_isAsking = true;
            return true;
        }
    }
    return false;
}

bool PlayerScript::IsAsking() {
    const std::lock_guard lock(m_mutex);
    return m_isAsking;
}

}  // namespace xlive
