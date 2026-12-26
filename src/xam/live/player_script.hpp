/**
 * player_script.hpp - players without a server, for checks of the menus
 * Rockstar Presents Table Tennis
 *
 * TT_PLAYERS="1500:Anna,2000:-,ask:Zoe" signs players in and out at these pictures: "-" is nobody, and "ask" is what comes
 * out of the sign-in screen, which stays open for two seconds.
 */
#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "xam/live/player.h"

namespace xlive {

class PlayerScript {
public:
    static PlayerScript& Get();

    bool IsUsed() const { return !m_entries.empty(); }
    /** Returns how often the player has changed. */
    uint32_t Update();
    bool GetPlayer(livePlayer* player);
    bool Ask();
    bool IsAsking();

private:
    struct Entry {
        std::string m_name;
        uint32_t m_picture = 0;
        bool m_isAnswer = false;
        bool m_isDone = false;
    };

    PlayerScript();
    void SignInLocked(const std::string& name);

    std::vector<Entry> m_entries;
    std::mutex m_mutex;                 // for the rest
    std::string m_name;                 // empty: nobody
    uint32_t m_changeCount = 0;
    bool m_isAsking = false;
    uint32_t m_answerPicture = 0;
};

}  // namespace xlive
