/**
 * char_view.hpp — attract screen and character viewer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The attract screen (char_view/attract_state.cpp) waits for a button behind
 * the title movie. The character viewer lets the player look at the characters
 * and their clothes; its parts are
 *   - the screen itself, pongCharViewContext and -State (char_view.cpp),
 *   - its settings from tune/charviewer/settings.xml (char_view_data.cpp),
 *   - its camera, charViewCS (char_view_camera.hpp),
 *   - its movie, hudCharViewScreen (hud_char_view.hpp).
 *
 * The attract classes are also declared, without members, in
 * game/match/pong_states.hpp; the two headers cannot be used together.
 */
#pragma once

#include <cstdint>

#include "game/data/xml_data_node.hpp"
#include "game/data/xml_tree.hpp"
#include "game/match/pong_context.hpp"

class hudCharViewScreen;
struct ControllerRecord;

// ─────────────────────────────────────────────────────────────────────────────
// Attract screen
// ─────────────────────────────────────────────────────────────────────────────

/** Context of the attract screen, 0x20 bytes.  [vtables @ 0x8205E0F4, sink 0x8205E158] */
class pongAttractContext : public pongContextBase, public pongMessageSink {
public:
    explicit pongAttractContext(pongStateBase* state) : m_pOwner(state) { RegisterMessageSink(this); }
    ~pongAttractContext() override = default;       // [0]  @ 0x823055A0, from the second base @ 0x82305A70
    void OnUpdate() override;                       // [16] @ 0x82305600
    void OnDraw() override;                         // [18] @ 0x82305790

    void Process(const pongMessage* message) override;    // sink [1] @ 0x82309FD0

    // the sink base is at +0x14
    pongStateBase* m_pOwner;                        // +0x18  the state that owns the context
    uint8_t m_isButtonPressed = 0;                  // +0x1C  also set by message 0x2019
};

/** [vtable @ 0x8205E0AC] */
class pongAttractState : public pongStateBase {
public:
    ~pongAttractState() override = default;         // [0]  @ 0x823083F8, leaves the context alone
    void onCreate(void* argument) override;           // [7]  @ 0x823057E8 (shared) (was OnCreate)
    void onDestroy() override;                      // [8]  @ 0x82306EA8 (shared) (was OnDestroy)
    void onEnterState(int previousState) override;  // [11] @ 0x823058E0 (was OnEnter)
    void onExitState(int nextState) override;       // [12] @ 0x823059A8 (was OnExit)
    const char* GetName() const override;           // [13] @ 0x82305A60
    void Init() override;                           // [14] @ 0x82305800

    pongAttractContext* m_pContext = nullptr;       // +0x08
};

// ─────────────────────────────────────────────────────────────────────────────
// Settings of the character viewer
// ─────────────────────────────────────────────────────────────────────────────

/** Camera height for one character, element CharSettings.  [vtable @ 0x820762F4] */
struct charViewCharData : public xmlDataNode {
    static constexpr uint32_t kTypeId = 0x825C2BC0;

    ~charViewCharData() override;                   // [0]  @ 0x821D05D8 (shared)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240B238
    void RegisterFields() override;                 // [21] @ 0x8240B280
    const char* GetTypeName() const override;       // [22] @ 0x8230A4F8 (was GetKey)

    char* m_name = nullptr;                         // +0x10  "Name"
    float m_maxHeightOffset = 0.0f;                 // +0x14  "MaxHeightOffset"
    float m_farViewHeightOffset = 0.0f;             // +0x18  "FarViewHeightOffset"
};

/** How one value of the camera moves, 0x30 bytes. */
struct CharViewAxis {
    enum Limit {
        kUnlimited = 0,
        kClamp = 1,     // slows down towards the limits and stops there
        kWrap = 2,      // continues at the other limit
    };

    float   m_farValue = 0.0f;       // +0x00  start value of the far view
    float   m_nearValue = 0.0f;      // +0x04  start value of the near view
    float   m_max = 1.0f;            // +0x08
    float   m_min = 0.0f;            // +0x0C
    float   m_zoomedMax = 1.0f;      // +0x10  limits at full zoom, used by the height only
    float   m_zoomedMin = 0.0f;      // +0x14
    float   m_initialSpeed = 0.0f;   // +0x18
    float   m_maxSpeed = 1.0f;       // +0x1C
    float   m_zoomedMaxSpeed = 1.0f; // +0x20  used by the height only
    float   m_friction = 1.0f;       // +0x24  the speed is multiplied by this every frame
    float   m_acceleration = 1.0f;   // +0x28
    int32_t m_limit = kUnlimited;    // +0x2C  Limit
};
static_assert(sizeof(CharViewAxis) == 0x30, "CharViewAxis");

/** The values a CharViewAxis describes. */
enum CharViewAxisIndex {
    CHAR_VIEW_ROTATION = 0,
    CHAR_VIEW_ZOOM = 1,         // distance of the camera
    CHAR_VIEW_HEIGHT = 2,       // 0 to 1 between the height limits
    CHAR_VIEW_OFFSET = 3,       // sideways
    CHAR_VIEW_FOV = 4,
    CHAR_VIEW_NEAR_CLIP = 5,
    CHAR_VIEW_FAR_CLIP = 6,
    CHAR_VIEW_AXIS_COUNT = 7,
};

/** Element Settings.  [vtable @ 0x8207635C] */
struct charViewData : public xmlDataNode {
    static constexpr uint32_t kTypeId = 0x825C2BC4;

    /** Heights of one character. */
    struct CharacterHeight {
        float m_maxHeightOffset;
        float m_farViewHeightOffset;
    };

    charViewData();                                 //      @ 0x8240B358
    ~charViewData() override;                       // [0]  @ 0x8240B530
    void PostLoadProperties() override;             // [2]  @ 0x8240B598 (was OnFieldsLoaded)
    void PostLoadChildren() override;               // [3]  @ 0x8240B5C0 (was OnChildrenLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240B310
    void RegisterFields() override;                 // [21] @ 0x8240B770
    const char* GetTypeName() const override;       // [22] @ 0x8231F408 (was GetKey)

    float m_lowResTimer = 0.0f;                     // +0x10  seconds before a character is loaded
    float m_highResTimer = 0.0f;                    // +0x14  the same for its detailed model
    int32_t m_drawCharacterStall = 0;               // +0x18  frames between the end of loading and drawing
    float m_viewTransTimer = 0.0f;                  // +0x1C  seconds between the far and near view
    float m_deadZone = 0.0f;                        // +0x20  of the sticks
    float m_minAudioMotorSpeed = 0.0f;              // +0x24  camera speed below which its sound stops
    CharViewAxis m_axes[CHAR_VIEW_AXIS_COUNT];      // +0x28
    int32_t m_character = 0;                        // +0x178  index of the character on the screen
    CharacterHeight** m_ppHeights = nullptr;        // +0x17C  one per character
    uint16_t m_heightCount = 0;                     // +0x180
    uint16_t m_heightCapacity = 0;                  // +0x182
};

// ─────────────────────────────────────────────────────────────────────────────
// Character viewer
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Context of the character viewer, 0x64 bytes.  [vtables @ 0x8205F1BC, sink 0x8205F224]
 *
 * The character is loaded twice: into the first player with a coarse model for
 * the far view, and after a pause into the second with a detailed one for the
 * near view.
 */
class pongCharViewContext : public pongContextBase, public pongMessageSink {
public:
    enum { SLOT_COUNT = 2 };
    enum View {
        VIEW_FAR = 0,
        VIEW_NEAR = 1,
        VIEW_ZOOMING_IN = 2,
        VIEW_ZOOMING_OUT = 3,
    };
    enum SlotState {
        SLOT_EMPTY = 0,
        SLOT_LOADED = 1,        // waits m_drawCharacterStall frames
        SLOT_READY = 2,
    };

    ~pongCharViewContext() override;                // [0]  @ 0x8230A600; second base @ 0x8230C788
    bool OnActivate() override;                     // [11] @ 0x8230A898
    bool OnDeactivate() override;                   // [12] @ 0x8230AB50
    void OnUpdate() override;                       // [16] @ 0x8230AC90
    void OnPostUpdate() override;                   // [17] @ 0x8230AF50
    void OnDraw() override;                         // [18] @ 0x8230C0A8
    virtual void Load();                            // [23] @ 0x8230A8F8

    void Process(const pongMessage* message) override;    // sink [1] @ 0x8230ABA8

    /** Starts the viewer with the character of the front end. @ 0x8230A6B0 */
    void Enter();

    // the sink base is at +0x14
    // The constructor leaves m_view, m_loadTimers, m_controller and m_stallFrames unset, as in the original. Enter sets
    // the first three, the timers through ChangeSelection, before the context runs; OnSlotLoaded sets m_stallFrames
    // before the slot becomes SLOT_LOADED, the only state in which it is read.
    int32_t m_view;                                 // +0x18  View
    int32_t m_slotStates[SLOT_COUNT] = {};          // +0x1C  SlotState
    float m_drawnRotations[SLOT_COUNT] = {};        // +0x24  rotation each player was last given
    hudCharViewScreen* m_pHud = nullptr;            // +0x2C
    float m_loadTimers[SLOT_COUNT];                 // +0x30  -1 when not running
    int32_t m_musicCharacter = -1;                  // +0x38  character whose music was started last
    int32_t m_character = -1;                       // +0x3C
    int32_t m_costume = -1;                         // +0x40
    int32_t m_controller;                           // +0x44
    int32_t m_stallFrames;                          // +0x48
    uint8_t m_isUnlockChanged = 0;                  // +0x4C  message 0x2028 arrived
    uint8_t m_isSlotVisible[SLOT_COUNT] = {};       // +0x4D
    XmlTree m_settingsTree;                         // +0x50
    charViewData* m_pSettings = nullptr;            // +0x60  belongs to the tree

private:
    bool IsSlotInView(int slot) const;              // expanded inline
    int FindCharacter(int step) const;              // @ 0x8230BCE8
    int FindCostume(int step) const;                // @ 0x8230BDB0
    void ChangeSelection(int step, bool costumeOnly, bool delayLoad);   // @ 0x8230BC00
    void HandleFarInput(const ControllerRecord* controller);            // @ 0x8230B138
    void HandleNearInput(const ControllerRecord* controller);           // @ 0x8230B3C0
    void FinishViewChange();                        // @ 0x8230B000
    void UpdateLoadTimers();                        // @ 0x8230B4F0
    void UpdateSlotState(int slot);                 // @ 0x8230B6E8
    void UpdateSlotPlayer(int slot);                // @ 0x8230B7D8
    void OnSlotLoaded(int slot);                    // @ 0x8230B960
    void StartIdleAnimation(int slot, bool isFirst);    // @ 0x8230BE80
    void Leave();                                   // @ 0x8230C400
};

/** [vtable @ 0x8205F174] */
class pongCharViewState : public pongStateBase {
public:
    ~pongCharViewState() override;                  // [0]  @ 0x8230C490
    void onCreate(void* argument) override;           // [7]  @ 0x823057E8 (shared) (was OnCreate)
    void onDestroy() override;                      // [8]  @ 0x82306EA8 (shared) (was OnDestroy)
    void onEnterState(int previousState) override;  // [11] @ 0x8230C5F8 (was OnEnter)
    void onExitState(int nextState) override;       // [12] @ 0x8230C6B0 (was OnExit)
    const char* GetName() const override;           // [13] @ 0x8230A4E8
    void Init() override;                           // [14] @ 0x8230C4F8

    pongCharViewContext* m_pContext = nullptr;      // +0x08
};
