/**
 * gd_cutscene.hpp — cut scene scripts and cut scene animations, as read from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * tune/cutscene holds a list of scripts, the scripts themselves and one file
 * for each character or camera animation. Offsets and slot numbers are those
 * of the original. The classes that play a script are in pong_cutscene.hpp.
 */
#pragma once

#include <cstdint>

#include "game/data/xml_node_types.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// Camera shots of an animation
// ─────────────────────────────────────────────────────────────────────────────

/** A shot that follows a character, with one version for each side of the table.  [vtable @ 0x82076CE4] */
struct gdCSCharCamShotName : public xmlDataNode {
    static constexpr uint32_t kTypeId = 0x825C2B84;

    ~gdCSCharCamShotName() override;                // [0]  @ 0x8240FBA8 (shared)
    void PostLoadProperties() override;             // [2]  @ 0x8240C5C0 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240C420
    void RegisterFields() override;                 // [21] @ 0x8240C510
    const char* GetTypeName() const override;       // [22] @ 0x8240C468 (was GetKey)

    int32_t m_weight = 1;                   // +0x10  "Weight"
    bool    m_isEnabled = true;             // +0x14  "Enable"
    char*   m_shotNamePosZ = nullptr;       // +0x18  "ShotNamePosZ"
    char*   m_shotNameNegZ = nullptr;       // +0x1C  "ShotNameNegZ"
    int32_t m_shotPosZ = 0;                 // +0x20  positions in the "CutScene" shot set
    int32_t m_shotNegZ = 0;                 // +0x24
};

/** Several such shots, shown one after the other.  [vtable @ 0x82065284] */
struct gdCSCharCamShotNameSeq : public gdCSCharCamShotName {
    static constexpr uint32_t kTypeId = 0x825C2B88;

    ~gdCSCharCamShotNameSeq() override { m_shots.Clear(); }    // [0]  @ 0x823469A8, body 0x8240C800
    void PostLoadProperties() override;             // [2]  @ 0x8240C878 (was OnFieldsLoaded)
    void PostLoadChildren() override;               // [3]  @ 0x8240C8C0 (was OnChildrenLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240C6F0
    const char* GetTypeName() const override;       // [22] @ 0x8240C748 (was GetKey)

    xmlArray<gdCSCharCamShotName*> m_shots;        // +0x28
};

/** A shot that does not depend on a character.  [vtable @ 0x82077024] */
struct gdCSCamAnimShotName : public xmlDataNode {
    static constexpr uint32_t kTypeId = 0x825C2B78;

    ~gdCSCamAnimShotName() override;                // [0]  @ 0x8240DCB8 (shared)
    void PostLoadProperties() override;             // [2]  @ 0x8240DDC0 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240DBC0
    void RegisterFields() override;                 // [21] @ 0x8240DD18
    const char* GetTypeName() const override;       // [22] @ 0x8240DC08 (was GetKey)

    int32_t m_weight = 1;                   // +0x10  "Weight"
    bool    m_isEnabled = true;             // +0x14  "Enable"
    char*   m_shotName = nullptr;           // +0x18  "ShotName"
    float   m_timeOffset = 0.0f;            // +0x1C  "TimeOffset"
    int32_t m_shot = 0;                     // +0x20  position in the "CutScene" shot set
};

/** Several such shots, shown one after the other.  [vtable @ 0x820651B4] */
struct gdCSCamAnimShotNameSeq : public gdCSCamAnimShotName {
    static constexpr uint32_t kTypeId = 0x825C2B7C;

    ~gdCSCamAnimShotNameSeq() override { m_shots.Clear(); }    // [0]  @ 0x82346958, body 0x8240DFC8
    void PostLoadProperties() override;             // [2]  @ 0x8240E038 (was OnFieldsLoaded)
    void PostLoadChildren() override;               // [3]  @ 0x8240E080 (was OnChildrenLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240DEB8
    const char* GetTypeName() const override;       // [22] @ 0x8240DF10 (was GetKey)

    xmlArray<gdCSCamAnimShotName*> m_shots;        // +0x24
};

// ─────────────────────────────────────────────────────────────────────────────
// Animations. One is picked at random, by weight, each time a scene plays.
// ─────────────────────────────────────────────────────────────────────────────

/** The camera shots to choose from for a CamAnim action.  [vtable @ 0x8206521C] */
struct gdCSCamAnimNames : public xmlDataNode {
    static constexpr uint32_t kTypeId = 0x825C2B80;

    ~gdCSCamAnimNames() override {                  // [0]  @ 0x82346908, body 0x8240E240
        m_shots.Clear();
        m_isShotUsed.Clear();
    }
    void PostLoadChildren() override;               // [3]  @ 0x8240E2D8 (was OnChildrenLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240E150
    void RegisterFields() override {}               // [21]
    const char* GetTypeName() const override;       // [22] @ 0x8240E198 (was GetKey)

    /** Null when no shot qualifies. @ 0x8240E3D8 */
    gdCSCamAnimShotName* FindRandShot(bool noRepeat);

    xmlArray<gdCSCamAnimShotName*> m_shots;        // +0x10
    xmlArray<bool> m_isShotUsed;                   // +0x18
};

/** One animation of a character, with the camera shots that go with it.  [vtable @ 0x82076D4C] */
struct gdCSCharAnimData : public xmlDataNode {
    static constexpr uint32_t kTypeId = 0x825C2B8C;
    static constexpr float kNoPosition = -1001.0f;

    gdCSCharAnimData() {                            // @ 0x8240CA50
        for (int i = 0; i < 3; ++i) {
            m_position[i] = kNoPosition;
            m_orientation[i] = 0.0f;
        }
    }
    ~gdCSCharAnimData() override;                   // [0]  @ 0x8240CAE0, body 0x8240CB30
    void PostLoadProperties() override;             // [2]  @ 0x8240CD00 (was OnFieldsLoaded)
    void PostLoadChildren() override;               // [3]  @ 0x8240CDE8 (was OnChildrenLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240C990
    void RegisterFields() override;                 // [21] @ 0x8240CBD0
    const char* GetTypeName() const override;       // [22] @ 0x8240C9D8 (was GetKey)

    /** Null when no shot qualifies. @ 0x8240CF30 */
    gdCSCharCamShotName* FindRandShot(bool noRepeat);

    char*   m_fileName = nullptr;           // +0x10  "FileName"
    bool    m_isEnabled = true;             // +0x14  "Enable"
    alignas(16) float m_position[4];        // +0x20  "Position"
    float   m_orientation[4];               // +0x30  "Orientation", degrees about x, y and z
    float   m_timeOffset = 0.0f;            // +0x40  "TimeOffset"
    int32_t m_weight = 1;                   // +0x44  "Weight"
    float   m_emoteMin = -1.0f;             // +0x48  "EmoteMin"  only used while the emotion of the
    float   m_emoteMax = 1.0f;              // +0x4C  "EmoteMax"  character is in this range
    bool    m_isEmotionIgnored = false;     // +0x50  "IgnoreEmotion"
    xmlArray<gdCSCharCamShotName*> m_shots;        // +0x54
    xmlArray<bool> m_isShotUsed;                   // +0x5C
};

/** The animations to choose from for a CharAnim action.  [vtable @ 0x82076DB4] */
struct gdCSCharAnimNames : public xmlDataNode {
    static constexpr uint32_t kTypeId = 0x825C2B90;

    ~gdCSCharAnimNames() override {                 // [0]  @ 0x8240D230, body 0x8240D280
        m_anims.Clear();
        m_isInEmotionRange.Clear();
        m_isAnimUsed.Clear();
    }
    void PostLoadChildren() override;               // [3]  @ 0x8240D340 (was OnChildrenLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240D130
    void RegisterFields() override {}               // [21]
    const char* GetTypeName() const override;       // [22] @ 0x8240D178 (was GetKey)

    /**
     * Picks an animation that fits the emotion of a player's character and is
     * not the one the other character has. Null when none qualifies.
     * @ 0x8240D4A8
     */
    gdCSCharAnimData* FindRandAnimData(int playerId, bool noRepeat);

    xmlArray<gdCSCharAnimData*> m_anims;           // +0x10
    xmlArray<bool> m_isInEmotionRange;             // +0x18
    xmlArray<bool> m_isAnimUsed;                   // +0x20
    int32_t m_lastAnim = -1;                        // +0x28
};

/** Reads the file of an animation into memory. False if that failed. @ 0x823464D0 */
bool LoadCutSceneAnimation(const char* fileName);

/** The contents of an animation file that was loaded before, or null. @ 0x82348878 */
XmlTree* const* FindCutSceneAnimation(const char* fileName);

/** Makes the empty list of animation files. @ 0x82346C60 */
void CreateCutSceneAnimations(int bucketCount);

/** Deletes the animation files that were read. Inlined in pongShell::DestroyStates. */
void DeleteCutSceneAnimations();

/** Forgets the animation files, without deleting what was read. @ 0x823469F8 */
void ForgetCutSceneAnimations();

/** Clears the name of the last character animation. Expanded inline when a scene starts. */
void ResetLastCharacterAnimation();

// ─────────────────────────────────────────────────────────────────────────────
// The list of scripts
// ─────────────────────────────────────────────────────────────────────────────

/** Root of the list.  [vtable @ 0x820779DC] */
struct gdCutSceneNames : public xmlDataNode {
    static constexpr uint32_t kTypeId = 0x825C2B14;

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240E5F8
    void RegisterFields() override {}               // [21]
    const char* GetTypeName() const override;       // [22] @ 0x8240E640 (was GetKey)
};

/** One script and the message that starts it.  [vtable @ 0x82077A44] */
struct gdCSNameData : public xmlDataNode {
    static constexpr uint32_t kTypeId = 0x825C2B18;

    ~gdCSNameData() override;                       // [0]  @ 0x821D0168 (shared)
    void PostLoadProperties() override;             // [2]  @ 0x8240E828 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240E6D8
    void RegisterFields() override;                 // [21] @ 0x8240E7B8
    const char* GetTypeName() const override;       // [22] @ 0x8240E720 (was GetKey)

    char*    m_fileName = nullptr;          // +0x10  "FileName"
    char*    m_triggerMessage = nullptr;    // +0x14  "TriggerMsg"
    uint16_t m_triggerMessageId = 0;        // +0x18
};

// ─────────────────────────────────────────────────────────────────────────────
// Scripts. Every element is an action; the children of the first four and of
// Else are actions as well.
// ─────────────────────────────────────────────────────────────────────────────

/** Base of the actions of a script. */
struct gdCSActionData : public xmlDataNode {
    static constexpr uint32_t kTypeId = 0x825C2B1C;

    bool IsType(uint32_t typeId) const override;
    void RegisterFields() override;                 // [21] @ 0x8240E8D0, used by the ones without other fields

    bool m_isEndDependent = true;           // +0x10  "EndDependent": the parent waits for this action
};

/** Root of a script.  [vtable @ 0x82077AAC] */
struct gdCutSceneData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B20;

    ~gdCutSceneData() override;                     // [0]  @ 0x8240E948 (shared)
    void PostLoadProperties() override;             // [2]  @ 0x8240EA10 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240E8F0
    void RegisterFields() override;                 // [21] @ 0x8240E9A8
    const char* GetTypeName() const override;       // [22] @ 0x82347030 (was GetKey)

    char*    m_skipMessage = nullptr;       // +0x14  "SkipMsg"
    int32_t  m_skippableBy = -1;            // +0x18  "SkippableBy"  player index, -1: any
    uint16_t m_skipMessageId = 0;           // +0x1C
};

/** Plays its children at the same time.  [vtable @ 0x8206549C] */
struct gdCSActionDoTogetherData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B24;

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240EA78
    const char* GetTypeName() const override;       // [22] @ 0x823470D8 (was GetKey)
};

/** Plays its children one after the other.  [vtable @ 0x82065504] */
struct gdCSActionDoInOrderData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B28;

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240EAD0
    const char* GetTypeName() const override;       // [22] @ 0x82347170 (was GetKey)
};

/** Repeats its children.  [vtable @ 0x82077B14] */
struct gdCSActionLoopData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B2C;

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240EB28
    void RegisterFields() override;                 // [21] @ 0x8240EB80
    const char* GetTypeName() const override;       // [22] @ 0x82347208 (was GetKey)

    int32_t m_numTimes = -1;                // +0x14  "NumTimes"  negative: forever
};

/** Plays its children if a condition holds, and those of its Else otherwise.  [vtable @ 0x82077B7C] */
struct gdCSActionIfData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B30;

    enum Condition {
        kUnknownCondition = -1,             // counts as true
        kFocusPlayer = 0,
        kIsServer = 1,
        kWinPoint = 2,
        kLosePoint = 3,
        kRandom = 4,
        kGameType = 5,
        kArenaType = 6,
        kConditionCount,
    };
    enum GameType {
        kExhibition = 1,
        kTournament = 3,
    };
    enum ArenaType {
        kUnknownArena = -1,
        kNonArena = 0,
        kArena = 1,
    };

    ~gdCSActionIfData() override;                   // [0]  @ 0x8240EC40
    void PostLoadProperties() override;             // [2]  @ 0x8240ED80 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240EBE8
    void RegisterFields() override;                 // [21] @ 0x8240ECB0
    const char* GetTypeName() const override;       // [22] @ 0x823472A8 (was GetKey)

    char*   m_conditionName = nullptr;      // +0x14  "Condition"
    int32_t m_playerId = -1;                // +0x18  "PlayerID"
    int32_t m_percent = -1;                 // +0x1C  "Percent"
    char*   m_gameTypeName = nullptr;       // +0x20  "GameType"
    char*   m_arenaTypeName = nullptr;      // +0x24  "ArenaType"
    int32_t m_condition = kUnknownCondition;    // +0x28
    int32_t m_gameType = 0;                 // +0x2C
    int32_t m_arenaType = kUnknownArena;    // +0x30
};

/** What an If does when its condition fails.  [vtable @ 0x8206556C] */
struct gdCSActionElseData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B50;

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240F0A0
    const char* GetTypeName() const override;       // [22] @ 0x82347360 (was GetKey)
};

/** [vtable @ 0x82077BE4] */
struct gdCSActionWaitData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B54;

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240F0F8
    void RegisterFields() override;                 // [21] @ 0x8240F150
    const char* GetTypeName() const override;       // [22] @ 0x823473F8 (was GetKey)

    float m_time = 1.0f;                    // +0x14  "Time"  seconds
};

/** Shows camera shots.  [vtable @ 0x82077C4C] */
struct gdCSActionCamAnimData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B58;

    ~gdCSActionCamAnimData() override;              // [0]  @ 0x8240E948 (shared)
    void PostLoadProperties() override;             // [2]  @ 0x8240F2A0 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240F1B8
    void RegisterFields() override;                 // [21] @ 0x8240F210
    const char* GetTypeName() const override;       // [22] @ 0x82347498 (was GetKey)

    char* m_fileName = nullptr;             // +0x14  "FileName"
    bool  m_isNoRepeat = true;              // +0x18  "NoRepeat"
};

/** Animates a character.  [vtable @ 0x82077CB4] */
struct gdCSActionCharAnimData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B5C;

    ~gdCSActionCharAnimData() override;             // [0]  @ 0x8240DCB8 (shared)
    void PostLoadProperties() override;             // [2]  @ 0x8240F450 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240F310
    void RegisterFields() override;                 // [21] @ 0x8240F368
    const char* GetTypeName() const override;       // [22] @ 0x82347538 (was GetKey)

    int32_t m_playerId = -1;                // +0x14  "PlayerID"
    char*   m_fileName = nullptr;           // +0x18  "FileName"
    bool    m_isCameraUsed = true;          // +0x1C  "UseCamera"
    bool    m_isNoRepeatAnim = true;        // +0x1D  "NoRepeatAnim"
    bool    m_isNoRepeatCam = true;         // +0x1E  "NoRepeatCam"
};

/** Shows or hides a character.  [vtable @ 0x82077D1C] */
struct gdCSActionCharVisibleData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B60;

    void PostLoadProperties() override;             // [2]  @ 0x8240F5C0 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240F4D8
    void RegisterFields() override;                 // [21] @ 0x8240F530
    const char* GetTypeName() const override;       // [22] @ 0x823475E8 (was GetKey)

    int32_t m_playerId = -1;                // +0x14  "PlayerID"
    bool    m_isVisible = true;             // +0x18  "Visible"
};

/** [vtable @ 0x82077D84] */
struct gdCSActionPlayAudioData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B64;

    enum AudioEventType {
        kMusic = 0,
        kIntroAnnouncement = 1,
    };

    ~gdCSActionPlayAudioData() override;            // [0]  @ 0x8240F9A0 (shared)
    void PostLoadProperties() override;             // [2]  @ 0x8240F6F0 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240F608
    void RegisterFields() override;                 // [21] @ 0x8240F660
    const char* GetTypeName() const override;       // [22] @ 0x82347688 (was GetKey)

    char*   m_audioEventTypeName = nullptr; // +0x14  "AudioEventType"
    char*   m_audioEventName = nullptr;     // +0x18  "AudioEvent"
    int32_t m_audioEventType = kMusic;      // +0x1C
    int32_t m_musicCue = 0;                 // +0x20  7 for "LevelIntro", the only name there is
};

/** Starts an animation of the level.  [vtable @ 0x82065434] */
struct gdCSActionLvlAnimData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B68;

    ~gdCSActionLvlAnimData() override;              // [0]  @ 0x8240E948 (shared)
    void PostLoadProperties() override;             // [2]  @ 0x8240F8D8 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240F818
    void RegisterFields() override;                 // [21] @ 0x8240F870
    const char* GetTypeName() const override;       // [22] @ 0x82347730 (was GetKey)

    char* m_animName = nullptr;             // +0x14  "AnimName"
};

/** Animates a bystander of the level.  [vtable @ 0x82077DEC] */
struct gdCSActionLvlAmbAnimData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B6C;

    ~gdCSActionLvlAmbAnimData() override;           // [0]  @ 0x8240F9A0 (shared)
    void PostLoadProperties() override;             // [2]  @ 0x8240FAA0 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240F948
    void RegisterFields() override;                 // [21] @ 0x8240FA08
    const char* GetTypeName() const override;       // [22] @ 0x823477C8 (was GetKey)

    char* m_ambName = nullptr;              // +0x14  "AmbName"
    char* m_animName = nullptr;             // +0x18  "AnimName"
    bool  m_isImmediate = true;             // +0x1C  "Immediate"
};

/** Animates a bystander that belongs to a character.  [vtable @ 0x82077E54] */
struct gdCSActionCharAmbAnimData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B70;

    ~gdCSActionCharAmbAnimData() override;          // [0]  @ 0x8240FBA8 (shared)
    void PostLoadProperties() override;             // [2]  @ 0x8240FCC8 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240FB50
    void RegisterFields() override;                 // [21] @ 0x8240FC10
    const char* GetTypeName() const override;       // [22] @ 0x82347868 (was GetKey)

    int32_t m_playerId = -1;                // +0x14  "PlayerID"
    char*   m_ambName = nullptr;            // +0x18  "AmbName"
    char*   m_animName = nullptr;           // +0x1C  "AnimName"
    bool    m_isImmediate = true;           // +0x20  "Immediate"
};

/** [vtable @ 0x82077EBC] */
struct gdCSActionShowAllAmbientsData : public gdCSActionData {
    static constexpr uint32_t kTypeId = 0x825C2B74;

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240FD90
    void RegisterFields() override;                 // [21] @ 0x8240FDE8
    const char* GetTypeName() const override;       // [22] @ 0x82347910 (was GetKey)

    // The original compiler does not use the tail padding of the base class.
    alignas(4) bool m_isShown = true;       // +0x14  "Show"
};
