/**
 * achievement_queue.cpp — achievements on their way to Game Center
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. An achievement stays in the file until the service has accepted it. The file has one id per
 * line and belongs to no player: what is earned while nobody is signed in goes to the next one who is.
 */
#include "platform/apple/achievement_queue.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>

namespace {

constexpr uint32_t kFirstRetrySeconds = 30;
constexpr uint32_t kLongestRetrySeconds = 30 * 60;

uint32_t GetRetryTime(uint32_t failureCount) {
    uint32_t seconds = kFirstRetrySeconds;
    for (uint32_t i = 1; i < failureCount && seconds < kLongestRetrySeconds; ++i) {
        seconds *= 2;
    }
    return std::min(seconds, kLongestRetrySeconds);
}

}  // namespace

AchievementQueue::AchievementQueue(std::string path, AchievementService& service)
    : m_path(std::move(path)), m_service(service) {
    Load();
}

void AchievementQueue::Load() {
    std::ifstream file(m_path);
    std::string line;
    while (std::getline(file, line)) {
        unsigned int id = 0;
        char rest = '\0';
        const int index = std::sscanf(line.c_str(), "%u %c", &id, &rest) == 1 ? achievementList_Find(id) : -1;
        if (index >= 0) {
            m_unsent.set(static_cast<size_t>(index));
        }
    }
}

/** Writes a new file and puts it in the place of the old one, so that a crash leaves one of the two. */
void AchievementQueue::Save() const {
    std::error_code error;
    if (m_unsent.none()) {
        std::filesystem::remove(m_path, error);
        return;
    }
    const std::filesystem::path path(m_path);
    std::filesystem::create_directories(path.parent_path(), error);
    const std::string newPath = m_path + ".new";
    std::ofstream file(newPath, std::ios::trunc);
    for (size_t i = 0; i < kAchievementCount; ++i) {
        if (m_unsent[i]) {
            file << g_achievements[i].m_id << '\n';
        }
    }
    file.close();
    if (!file.fail()) {
        std::filesystem::rename(newPath, path, error);
    }
    if (file.fail() || error) {
        std::fprintf(stderr, "[host] unsent achievements could not be stored in \"%s\"\n", m_path.c_str());
    }
}

void AchievementQueue::Add(const uint32_t* pIds, uint32_t count) {
    {
        const std::lock_guard lock(m_mutex);
        const Set old = m_unsent;
        for (uint32_t i = 0; i < count; ++i) {
            const int index = achievementList_Find(pIds[i]);
            if (index < 0) {
                std::fprintf(stderr, "[host] the game has no achievement %u\n", pIds[i]);
            } else if (!m_sent[static_cast<size_t>(index)]) {
                m_unsent.set(static_cast<size_t>(index));
            }
        }
        if (m_unsent == old) {
            return;
        }
        Save();
    }
    Send();
}

void AchievementQueue::SetPlayer(const std::string& player, const uint32_t* pKnownIds, uint32_t knownCount) {
    {
        const std::lock_guard lock(m_mutex);
        if (player == m_player) {
            return;
        }
        m_player = player;
        m_sent.reset();
        m_failureCount = 0;
        for (uint32_t i = 0; i < knownCount; ++i) {
            const int index = achievementList_Find(pKnownIds[i]);
            if (index >= 0) {
                m_sent.set(static_cast<size_t>(index));
            }
        }
        if ((m_unsent & m_sent).any()) {
            m_unsent &= ~m_sent;
            Save();
        }
    }
    Send();
}

void AchievementQueue::Send() {
    Set chosen;
    {
        const std::lock_guard lock(m_mutex);
        if (m_player.empty()) {
            return;
        }
        chosen = m_unsent & ~m_onTheWay;
        m_onTheWay |= chosen;
    }
    // One by one: GameKit refuses a whole list for one achievement that App Store Connect does not know.
    for (size_t i = 0; i < kAchievementCount; ++i) {
        if (chosen[i]) {
            m_service.Report(g_achievements[i]);
        }
    }
}

void AchievementQueue::OnReported(const Achievement& achievement, bool isAccepted) {
    const size_t index = static_cast<size_t>(&achievement - g_achievements);
    uint32_t retrySeconds = 0;
    {
        const std::lock_guard lock(m_mutex);
        m_onTheWay.reset(index);
        if (isAccepted) {
            m_unsent.reset(index);
            m_sent.set(index);
            m_failureCount = 0;
            Save();
        } else if (!m_isRetryPlanned) {     // the others that fail with it are part of the same try
            m_isRetryPlanned = true;
            retrySeconds = GetRetryTime(++m_failureCount);
        }
    }
    if (retrySeconds > 0) {
        m_service.RetryAfter(retrySeconds);
    }
}

void AchievementQueue::Retry() {
    {
        const std::lock_guard lock(m_mutex);
        m_isRetryPlanned = false;
    }
    Send();
}

uint32_t AchievementQueue::GetUnsentCount() const {
    const std::lock_guard lock(m_mutex);
    return static_cast<uint32_t>(m_unsent.count());
}
