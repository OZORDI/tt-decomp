/**
 * gd_unlock_mgr.hpp — what every profile has unlocked
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "../match/pong_context.hpp"
#include "../save/mc_file_segment.hpp"
#include "gd_unlock_data.hpp"
#include "gd_unlock_group.hpp"

/** Saved use count of a rule with a limit.  [vtable @ 0x82042340], 0x28 bytes */
class gdUnlockProfileRule {
public:
    gdUnlockProfileRule() { m_name[0] = '\0'; }
    virtual rage::parStructure* GetStructure() const;       // [0] @ 0x821EDCA8
    static void RegisterStructure();                        //     @ 0x821EDE70

    char m_name[0x20];              // +0x04
    int32_t m_useCount = 0;         // +0x24
};

/** Saved state of an item.  [vtable @ 0x8204234C], 0x30 bytes */
class gdUnlockProfileItem {
public:
    gdUnlockProfileItem() { m_name[0] = '\0'; }
    virtual rage::parStructure* GetStructure() const;       // [0] @ 0x821EDCB8
    static void RegisterStructure();                        //     @ 0x821EDFE8

    int32_t m_group = 0;            // +0x04
    char m_name[0x20];              // +0x08
    bool m_bLocked = false;         // +0x28
    bool m_bByRule = false;         // +0x29
    bool m_reservedFlag = false;    // +0x2A  not saved, purpose unknown
    bool m_bInTournament = false;   // +0x2B
    int32_t m_dialogId;             // +0x2C  not initialised in the original
};

/** Saved form of the unlocks of one profile.  [vtable @ 0x8203CE2C], 0x18 bytes */
class gdUnlockProfile {
public:
    virtual ~gdUnlockProfile() {}                           // [0] @ 0x821C7798 (body 0x821C7728)
    virtual rage::parStructure* GetStructure() const;       // [1] @ 0x821C7788
    static void RegisterStructure();                        //     @ 0x821EDCC8

    xmlArray<gdUnlockProfileRule*> m_rules;     // +0x04
    xmlArray<gdUnlockProfileItem*> m_items;     // +0x0C
    /**
     * Cleared when the profile is reset during a match: nothing can be unlocked
     * for it until the front end is entered again.
     */
    bool m_bCanUnlock = true;                   // +0x14
};

/** rage::atSingleton<gdUnlockMgr>, object at *0x8271A34C  [vtable @ 0x8203D004] */
class gdUnlockMgr : public mcFileSegment, public msgMsgSink {
public:
    gdUnlockMgr();                                          //     @ 0x821EE178
    ~gdUnlockMgr() override {}                              // [0] @ 0x821EE338 (body 0x821CAB08); of atSingleton @ 0x821CAAA0; second base @ 0x821CAD68; second base @ 0x821EFB68
    void StoreProfile(int controller) override;             // [1] @ 0x821EF7B0
    void RestoreProfile(int controller) override;           // [2] @ 0x821EF958
    int AddProfileTo(rage::parRTStructure* list, int controller) override;     // [3] @ 0x821EF718
    void Process(const pongMessage* message) override;    // sink [1] @ 0x821EF0D0

    /** Reads the rules and items and makes room for them in the profiles. @ 0x821EE388 */
    void Load();
    /** Locks everything again for one controller. @ 0x821EE6B8 */
    void ResetProfile(int controller);

    /** Both are false for names that do not exist and while the cheat for everything is on. */
    bool IsLockedForAll(int group, const char* name) const;             // @ 0x821EE630
    bool IsLocked(int controller, int group, const char* name) const;   // @ 0x821EE7D0

    /** @ 0x821EE848 — `isForced` ignores cheats and m_bCanUnlock. */
    void Unlock(int controller, int group, const char* name, int dialogId, bool isForced);
    void UnlockGroup(int controller, int group);                        // @ 0x821EFA98

    /** Unlocks what the players have earned. `event` is a gdUnlockEvent. @ 0x821EE9F8 */
    void Update(int event);
    /** Starts a new match: nothing is new any more. @ 0x821EE8F0 */
    void ClearNew();

    /** Items unlocked since the last match began, in the groups that are announced. */
    int GetUpdateCount(int controller) const;                           // @ 0x821EEFE0
    int CountNewItems(int controller) const;                            // @ 0x821EFAF8

    gdUnlockGroupData* GetGroup(int group) const { return m_data.m_groups[group]; }

    gdUnlockDataMgr m_data;         // +0x08
    gdUnlockProfile m_profiles[4];  // +0x5C
    bool m_bCheating;               // +0xBC  a cheat that stops the unlocking is on

private:
    void UpdateGroup(int event, int controller, int player, gdUnlockGroupData* group);      // @ 0x821EEB48
    bool UpdateItem(int event, int controller, int player, gdUnlockItemData* item);         // @ 0x821EECA0
    bool IsRuleFulfilled(int event, const gdUnlockRuleData* rule, int controller, int player) const;    // @ 0x821EEF20
    void OnAchievementsLoaded(int controller);                                              // @ 0x821EF4A8
};

extern gdUnlockMgr* g_pUnlockMgr;  // @ 0x8271A34C  unlock manager

/** A cheat of the front end. */
struct CheatState {
    bool m_bEntered;                    // +0x00
    bool m_bAllowsUnlocks;              // +0x01
    int32_t m_sequence;                 // +0x04  of the buttons, a position in ControllerSequences::m_entries
};
/** Places in the table, after the names of the sequences that turn them on. */
enum Cheat : int32_t {
    kCheatIdUnlockAllItems = 0,
    CHEAT_VINTAGE_AUDIO = 1,
    CHEAT_NO_BALL_SPIN = 2,
    kCheatIdBigCrowds = 3,
    kCheatIdSmallCrowds = 4,
    CHEAT_SILHOUETTE_MODE = 5,
    CHEAT_BIG_BALL = 6,
    CHEAT_KNOW_YOUR_ENEMY = 7,          // the gamertags are also shown without a network match
    CHEAT_HOT_N_SWEATY = 8,
    CHEAT_COMET = 9,
    CHEAT_NO_HUD = 10,
    CHEAT_AI_BATTLE = 11,               // the computer always plays at the level AllStar
    kCheatCount = 12,
};
extern CheatState g_cheatStates[kCheatCount];               // @ 0x825C5EC8
