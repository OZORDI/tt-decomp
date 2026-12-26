/**
 * test_achievement_queue.cpp — checks the list of achievements and the queue, without Game Center
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 *
 *     test_achievements FOLDER      runs the checks; FOLDER is for its files
 *     test_achievements --list      prints id, identifier, points and name of each achievement
 */
#include "platform/apple/achievement_queue.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace {

int s_failureCount = 0;

#define CHECK(condition)                                                                \
    do {                                                                                \
        if (!(condition)) {                                                             \
            ++s_failureCount;                                                           \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);         \
        }                                                                               \
    } while (0)

/** Stands for GameKit. It answers at once, or when the test says so. */
class PretendedService final : public AchievementService {
public:
    enum Answer { ANSWER_YES, ANSWER_NO, ANSWER_LATER };

    void Report(const Achievement& achievement) override {
        m_reports.push_back(achievement.m_id);
        if (m_answer == ANSWER_LATER) {
            m_open.push_back(&achievement);
        } else {
            m_pQueue->OnReported(achievement, m_answer == ANSWER_YES);
        }
    }

    void RetryAfter(uint32_t seconds) override { m_retries.push_back(seconds); }

    void AnswerOpen(bool isAccepted) {
        std::vector<const Achievement*> open;
        open.swap(m_open);
        for (const Achievement* pAchievement : open) {
            m_pQueue->OnReported(*pAchievement, isAccepted);
        }
    }

    AchievementQueue* m_pQueue = nullptr;
    Answer m_answer = ANSWER_YES;
    std::vector<uint32_t> m_reports;
    std::vector<uint32_t> m_retries;
    std::vector<const Achievement*> m_open;
};

/** A start of the program: whatever is not in the file is forgotten afterwards. */
struct Start {
    explicit Start(const std::string& path) : m_queue(path, m_service) { m_service.m_pQueue = &m_queue; }

    void Add(std::vector<uint32_t> ids) { m_queue.Add(ids.data(), static_cast<uint32_t>(ids.size())); }

    PretendedService m_service;
    AchievementQueue m_queue;
};

using Ids = std::vector<uint32_t>;

std::string ReadFile(const std::string& path) {
    std::ifstream file(path);
    return std::string(std::istreambuf_iterator<char>(file), {});
}

/** What App Store Connect asks for: 100 points each, 1000 together, identifiers of at most 100 characters. */
void CheckList() {
    std::set<uint32_t> ids;
    std::set<std::string> identifiers;
    uint32_t points = 0;
    for (size_t i = 0; i < kAchievementCount; ++i) {
        const Achievement& achievement = g_achievements[i];
        const std::string identifier = achievementList_GetIdentifier(achievement);
        ids.insert(achievement.m_id);
        identifiers.insert(identifier);
        points += achievement.m_points;
        CHECK(i == 0 || g_achievements[i - 1].m_id < achievement.m_id);
        CHECK(achievementList_Find(achievement.m_id) == static_cast<int>(i));
        CHECK(achievement.m_points >= 1 && achievement.m_points <= 100);
        CHECK(identifier.size() <= 100);
        CHECK(identifier.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._") ==
              std::string::npos);
        CHECK(achievement.m_pName[0] != '\0');
    }
    CHECK(ids.size() == kAchievementCount);
    CHECK(identifiers.size() == kAchievementCount);
    CHECK(points == 1000);
    CHECK(achievementList_Find(0) == -1);
    CHECK(achievementList_Find(4) == -1);
    CHECK(achievementList_Find(35) == -1);
}

void CheckWithoutPlayer(const std::string& path) {
    {
        Start first(path);
        first.Add({13, 3, 13, 99});
        first.Add({3});
        CHECK(first.m_service.m_reports.empty());
        CHECK(first.m_queue.GetUnsentCount() == 2);
        CHECK(ReadFile(path) == "3\n13\n");
        CHECK(!std::filesystem::exists(path + ".new"));
    }
    {
        Start second(path);
        CHECK(second.m_queue.GetUnsentCount() == 2);
        second.Add({34});
        second.m_queue.SetPlayer("anna");
        CHECK(second.m_service.m_reports == (Ids{3, 13, 34}));
        CHECK(second.m_queue.GetUnsentCount() == 0);
        CHECK(!std::filesystem::exists(path));
        second.Add({3, 13});
        CHECK(second.m_service.m_reports.size() == 3);
        second.m_queue.SetPlayer("zoe");    // has not earned them yet
        second.Add({3});
        CHECK(second.m_service.m_reports == (Ids{3, 13, 34, 3}));
    }
    Start third(path);
    third.m_queue.SetPlayer("anna");
    CHECK(third.m_service.m_reports.empty());
}

/** What the service has of the player already is not sent again, but the next player gets it. */
void CheckKnown(const std::string& path) {
    Start start(path);
    start.Add({3, 7, 8});
    const Ids known = {3, 8, 99, 20};
    start.m_queue.SetPlayer("anna", known.data(), static_cast<uint32_t>(known.size()));
    CHECK(start.m_service.m_reports == (Ids{7}));
    CHECK(!std::filesystem::exists(path));
    start.Add({3, 20});
    CHECK(start.m_service.m_reports == (Ids{7}));
    start.m_queue.SetPlayer("zoe");
    start.Add({20});
    CHECK(start.m_service.m_reports == (Ids{7, 20}));
}

void CheckErrors(const std::string& path) {
    {
        Start start(path);
        start.m_service.m_answer = PretendedService::ANSWER_NO;
        start.m_queue.SetPlayer("anna");
        start.Add({7, 8});
        CHECK(start.m_service.m_reports == (Ids{7, 8}));
        CHECK(start.m_service.m_retries == (Ids{30}));      // one for both
        CHECK(ReadFile(path) == "7\n8\n");
        for (int i = 0; i < 9; ++i) {
            start.m_queue.Retry();
        }
        CHECK(start.m_service.m_retries == (Ids{30, 60, 120, 240, 480, 960, 1800, 1800, 1800, 1800}));
    }
    Start next(path);
    next.m_queue.SetPlayer("anna");
    CHECK(next.m_service.m_reports == (Ids{7, 8}));
    CHECK(next.m_queue.GetUnsentCount() == 0);
}

void CheckLateAnswers(const std::string& path) {
    Start start(path);
    start.m_service.m_answer = PretendedService::ANSWER_LATER;
    start.m_queue.SetPlayer("anna");
    start.Add({20});
    start.Add({20});
    start.m_queue.Retry();
    CHECK(start.m_service.m_reports == (Ids{20}));          // it is on its way
    CHECK(ReadFile(path) == "20\n");                        // and not lost if the program ends now
    start.m_queue.SetPlayer("");
    start.m_service.AnswerOpen(false);
    start.m_queue.Retry();
    CHECK(start.m_service.m_reports == (Ids{20}));          // nobody is signed in
    start.m_service.m_answer = PretendedService::ANSWER_YES;
    start.m_queue.SetPlayer("anna");
    CHECK(start.m_service.m_reports == (Ids{20, 20}));
    CHECK(start.m_queue.GetUnsentCount() == 0);
}

void CheckDamagedFile(const std::string& path) {
    std::ofstream(path) << "what\n\n-1\n12 5\n99999999999\n4\n 21 \r\n22";
    Start start(path);
    start.m_queue.SetPlayer("anna");
    CHECK(start.m_service.m_reports == (Ids{21, 22}));
}

void CheckThreads(const std::string& path) {
    Start start(path);
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; ++i) {
        threads.emplace_back([&start] {
            for (const Achievement& achievement : g_achievements) {
                start.m_queue.Add(&achievement.m_id, 1);
            }
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }
    CHECK(start.m_queue.GetUnsentCount() == kAchievementCount);
    start.m_queue.SetPlayer("anna");
    CHECK(start.m_service.m_reports.size() == kAchievementCount);
    CHECK(!std::filesystem::exists(path));
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::printf("usage: %s FOLDER | --list\n", argv[0]);
        return 2;
    }
    if (std::strcmp(argv[1], "--list") == 0) {
        for (const Achievement& achievement : g_achievements) {
            std::printf("%u,%s,%u,%s\n", achievement.m_id, achievementList_GetIdentifier(achievement).c_str(),
                        achievement.m_points, achievement.m_pName);
        }
        return 0;
    }
    const std::string folder = std::string(argv[1]) + "/achievement_test";
    std::filesystem::remove_all(folder);
    CheckList();
    CheckWithoutPlayer(folder + "/players/unsent.txt");     // the folder does not exist yet
    CheckKnown(folder + "/known.txt");
    CheckErrors(folder + "/errors.txt");
    CheckLateAnswers(folder + "/late.txt");
    CheckDamagedFile(folder + "/damaged.txt");
    CheckThreads(folder + "/threads.txt");
    std::filesystem::remove_all(folder);
    std::printf(s_failureCount == 0 ? "achievements: all checks passed\n" : "achievements: %d checks failed\n",
                s_failureCount);
    return s_failureCount == 0 ? 0 : 1;
}
