/**
 * pong_cutscene.hpp — the actions of a cut scene while it plays
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each element of a script (gd_cutscene.hpp) becomes one of these objects. A
 * parent passes what happens to it on to its children; the containers differ
 * in which children they pass it to. Slot numbers are those of the original
 * vtables. The names of the methods are not known, except Play.
 */
#pragma once

#include <cstdint>

#include "game/gd_cutscene.hpp"

struct pongMessage;

/** pongCSAction — vtable @ 0x82065674, 0x10 bytes. */
class pongCSAction {
public:
    enum Type {
        kCutScene = 0,
        kDoTogether = 1,
        kDoInOrder = 2,
        kLoop = 3,
        kIf = 4,
        kElse = 5,
        kWait = 6,
        kCamAnim = 7,
        kCharAnim = 8,
        kCharVisible = 9,
        kPlayAudio = 10,
        kLvlAnim = 11,
        kLvlAmbAnim = 12,
        kCharAmbAnim = 13,
        kShowAllAmbients = 14,
    };

    pongCSAction() = default;
    pongCSAction(const pongCSAction&) = delete;
    pongCSAction& operator=(const pongCSAction&) = delete;
    virtual ~pongCSAction();                                // [0]  @ 0x8234ACA0

    virtual void Init();                                    // [1]  @ 0x82348930  back to the state after construction
    virtual void SetData(gdCSActionData* data);             // [2]  @ 0x8239CA28
    virtual void Load();                                    // [3]  @ 0x82348980  creates the children, loads animations
    virtual void SelectAnimations();                        // [4]  @ 0x82349200  for the characters and level of the match
    virtual void Reset();                                   // [5]  @ 0x82349258
    virtual void Play();                                    // [6]  @ 0x82349318
    virtual void Update(float elapsed);                     // [7]  @ 0x823492B0
    virtual bool IsFinished();                              // [8]  @ 0x82349370
    virtual void OnMessage(const pongMessage* message);     // [9]  @ 0x823493F8
    virtual Type GetType() const = 0;                       // [10]
    virtual void DeleteChildren();                          // [11] @ 0x82349458
    virtual void ClearData();                               // [12] @ 0x82349510

    gdCSActionData* m_pActionData = nullptr;    // +0x04
    pongCSAction**  m_ppChildren = nullptr;     // +0x08
    uint16_t        m_childCount = 0;           // +0x0C
    uint16_t        m_childCapacity = 0;        // +0x0E
};

/**
 * An action with settings of its own: SetData also stores them at +0x10. The
 * original has no such class, but the same code (0x82349520) in each of them.
 */
template <typename Data>
class pongCSActionWithData : public pongCSAction {
public:
    void SetData(gdCSActionData* data) override {           // [2]  @ 0x82349520
        m_pActionData = data;
        m_pData = static_cast<Data*>(data);
    }

    Data* m_pData = nullptr;                    // +0x10
};

/**
 * What the actions without children have in common. As above, each of them
 * overrides the methods with the same empty function.
 */
template <typename Data>
class pongCSLeafAction : public pongCSActionWithData<Data> {
public:
    void Load() override {}                                 // [3]
    void SelectAnimations() override {}                     // [4]
    void Reset() override {}                                // [5]
    void Update(float) override {}                          // [7]
    bool IsFinished() override { return true; }             // [8]  @ 0x8210CBD0
    void OnMessage(const pongMessage*) override {}          // [9]
};

/** pongCutScene — vtable @ 0x820656B0, 0x1C bytes. Plays its children at the same time, until it is skipped. */
class pongCutScene final : public pongCSActionWithData<gdCutSceneData> {
public:
    void Reset() override;                                  // [5]  @ 0x82349A78
    bool IsFinished() override;                             // [8]  @ 0x82349530
    void OnMessage(const pongMessage* message) override;    // [9]  @ 0x82349558
    Type GetType() const override { return kCutScene; }     // [10] @ 0x8210CAF8
    void ClearData() override;                              // [12] @ 0x82349668

    gdCSNameData* m_pNameData = nullptr;        // +0x14
    bool          m_isSkipped = false;          // +0x18
};

/** pongCSActionDoTogether — vtable @ 0x820656EC, 0x10 bytes. What the base class does. */
class pongCSActionDoTogether final : public pongCSAction {
public:
    Type GetType() const override { return kDoTogether; }   // [10] @ 0x8210CBD0
};

/** pongCSActionDoInOrder — vtable @ 0x82065728, 0x14 bytes. Plays one child after the other. */
class pongCSActionDoInOrder final : public pongCSAction {
public:
    void Reset() override;                                  // [5]  @ 0x82349680
    void Play() override;                                   // [6]  @ 0x823496B8
    void Update(float elapsed) override;                    // [7]  @ 0x823496E8
    bool IsFinished() override;                             // [8]  @ 0x82349798
    void OnMessage(const pongMessage* message) override;    // [9]  @ 0x823497C8
    Type GetType() const override { return kDoInOrder; }    // [10] @ 0x8210CC08
    void ClearData() override;                              // [12] @ 0x823497F8

    int32_t m_currentChild = 0;                 // +0x10
};

/** pongCSActionLoop — vtable @ 0x82065764, 0x18 bytes. */
class pongCSActionLoop final : public pongCSActionWithData<gdCSActionLoopData> {
public:
    void Reset() override;                                  // [5]  @ 0x82349808
    void Play() override;                                   // [6]  @ 0x82349840
    void Update(float elapsed) override;                    // [7]  @ 0x82349868
    bool IsFinished() override;                             // [8]  @ 0x82349998
    Type GetType() const override { return kLoop; }         // [10] @ 0x8210CC40
    void ClearData() override;                              // [12] @ 0x823499E0

    int32_t m_timesPlayed = 0;                  // +0x14  not counted in an endless loop

private:
    /** False once all rounds are over, and always for a loop of 0 rounds. */
    bool IsPlaying() const { return m_pData->m_numTimes < 0 || m_timesPlayed < m_pData->m_numTimes; }
};

/** pongCSActionIf — vtable @ 0x820657A0, 0x1C bytes. */
class pongCSActionIf final : public pongCSActionWithData<gdCSActionIfData> {
public:
    void Load() override;                                   // [3]  @ 0x823499F0
    void Reset() override;                                  // [5]  @ 0x82349A78, shared with pongCutScene
    void Play() override;                                   // [6]  @ 0x82349AB0
    void Update(float elapsed) override;                    // [7]  @ 0x82349CF8
    bool IsFinished() override;                             // [8]  @ 0x82349DA8
    void OnMessage(const pongMessage* message) override;    // [9]  @ 0x82349E70
    Type GetType() const override { return kIf; }           // [10] @ 0x8210CC58
    void ClearData() override;                              // [12] @ 0x82349668, shared with pongCutScene

    pongCSAction* m_pElse = nullptr;            // +0x14  one of the children, or null
    bool          m_isElseChosen = false;       // +0x18

private:
    void PlayBranch(bool condition);                        // @ 0x82349F18
};

/** pongCSActionElse — vtable @ 0x820657DC, 0x10 bytes. What the base class does. */
class pongCSActionElse final : public pongCSAction {
public:
    Type GetType() const override { return kElse; }         // [10] @ 0x8210CC70
};

/** pongCSActionWait — vtable @ 0x82065818, 0x18 bytes. */
class pongCSActionWait final : public pongCSLeafAction<gdCSActionWaitData> {
public:
    void Reset() override;                                  // [5]  @ 0x82349FC0
    void Play() override;                                   // [6]  same function
    void Update(float elapsed) override;                    // [7]  @ 0x82349FD0
    bool IsFinished() override;                             // [8]  @ 0x82349FE0
    Type GetType() const override { return kWait; }         // [10] @ 0x8210CCA8
    void ClearData() override;                              // [12] @ 0x8234A020

    float m_elapsed = 0.0f;                     // +0x14
};

/** pongCSActionCamAnim — vtable @ 0x82065854, 0x20 bytes. Shows one camera shot or a sequence of them. */
class pongCSActionCamAnim final : public pongCSLeafAction<gdCSActionCamAnimData> {
public:
    void Load() override;                                   // [3]  @ 0x8234A038
    void SelectAnimations() override;                       // [4]  @ 0x8234A108
    void Reset() override;                                  // [5]  @ 0x8234A1C0
    void Play() override;                                   // [6]  @ 0x8234A1D0
    void Update(float elapsed) override;                    // [7]  @ 0x8234A2F8
    bool IsFinished() override;                             // [8]  @ 0x8234A420
    Type GetType() const override { return kCamAnim; }      // [10] @ 0x8210CCE0

    gdCSCamAnimNames*       m_pShots = nullptr;     // +0x14  what to choose from
    gdCSCamAnimShotNameSeq* m_pSequence = nullptr;  // +0x18  the sequence that is shown, or null
    int32_t                 m_sequenceShot = 0;     // +0x1C  position in it
};

/** pongCSActionCharAnim — vtable @ 0x82065890, 0x24 bytes. Animates a character and shows it with the camera. */
class pongCSActionCharAnim final : public pongCSLeafAction<gdCSActionCharAnimData> {
public:
    void Load() override;                                   // [3]  @ 0x8234A4B8
    void SelectAnimations() override;                       // [4]  @ 0x8234A590
    void Reset() override;                                  // [5]  @ 0x8234A648
    void Play() override;                                   // [6]  @ 0x8234A660
    void Update(float elapsed) override;                    // [7]  @ 0x8234A9A0
    bool IsFinished() override;                             // [8]  @ 0x8234AAF8
    void OnMessage(const pongMessage* message) override;    // [9]  @ 0x8234AB28
    Type GetType() const override { return kCharAnim; }     // [10] @ 0x8210CCF8
    void ClearData() override;                              // [12] @ 0x8234ABB0

    bool                    m_isAnimationDone = false;  // +0x14
    gdCSCharAnimNames*      m_pAnims = nullptr;         // +0x18  what to choose from
    gdCSCharCamShotNameSeq* m_pSequence = nullptr;      // +0x1C  the sequence of shots that is shown, or null
    int32_t                 m_sequenceShot = 0;         // +0x20  position in it
};

/** pongCSActionCharVisible — vtable @ 0x820658CC, 0x14 bytes. */
class pongCSActionCharVisible final : public pongCSLeafAction<gdCSActionCharVisibleData> {
public:
    void Play() override;                                   // [6]  @ 0x8234ABC8
    Type GetType() const override { return kCharVisible; }  // [10] @ 0x8210CD30
};

/** pongCSActionPlayAudio — vtable @ 0x82065908, 0x14 bytes. */
class pongCSActionPlayAudio final : public pongCSLeafAction<gdCSActionPlayAudioData> {
public:
    void Play() override;                                   // [6]  @ 0x8234AC28
    Type GetType() const override { return kPlayAudio; }    // [10] @ 0x8210CD68
};

/** pongCSActionLvlAnim — vtable @ 0x82065944, 0x14 bytes. */
class pongCSActionLvlAnim final : public pongCSLeafAction<gdCSActionLvlAnimData> {
public:
    void Play() override;                                   // [6]  @ 0x8234AC88
    Type GetType() const override { return kLvlAnim; }      // [10] @ 0x82348860
};

/** pongCSActionLvlAmbAnim — vtable @ 0x82065980, 0x14 bytes. */
class pongCSActionLvlAmbAnim final : public pongCSLeafAction<gdCSActionLvlAmbAnimData> {
public:
    void Play() override;                                   // [6]  @ 0x8234AD10
    Type GetType() const override { return kLvlAmbAnim; }   // [10] @ 0x8216EB20
};

/** pongCSActionCharAmbAnim — vtable @ 0x820659BC, 0x14 bytes. */
class pongCSActionCharAmbAnim final : public pongCSLeafAction<gdCSActionCharAmbAnimData> {
public:
    void Play() override;                                   // [6]  @ 0x8234AD98
    Type GetType() const override { return kCharAmbAnim; }  // [10] @ 0x82348868
};

/** pongCSActionShowAllAmbients — vtable @ 0x820659F8, 0x14 bytes. */
class pongCSActionShowAllAmbients final : public pongCSLeafAction<gdCSActionShowAllAmbientsData> {
public:
    void Play() override;                                       // [6]  @ 0x8234AE88
    Type GetType() const override { return kShowAllAmbients; }  // [10] @ 0x82348870
};
