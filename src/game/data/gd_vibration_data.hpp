/**
 * gd_vibration_data.hpp — vibration of the controllers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * An XML file describes effects: the strength of each motor over time. Events
 * from the same file start an effect when a game message is sent.
 */
#pragma once

#include <cstdint>

#include "game/msg_event_handler.hpp"
#include "rage/data/dat_base.hpp"
#include "xml_node_types.hpp"

enum gdVibMotor : int32_t {
    VIB_MOTOR_LEFT = 0,     // the original treats it as a switch: on or off
    VIB_MOTOR_RIGHT = 1,
    VIB_MOTOR_COUNT = 2,
};

/** Strength at one time.  [vtable @ 0x8204A104], 0x18 bytes */
struct gdVibSample : public xmlDataNode {
    float m_time = 0.0f;                    // +0x10  "Time", seconds
    float m_magnitude = 0.0f;               // +0x14  "Magnitude", 0 to 1

    void PostLoadProperties() override;             // [2]  @ 0x8220E8F8
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8220E840
    void AddValues() override;                 // [21] @ 0x8220E888
    const char* GetTypeName() const override;       // [22] @ 0x8220E7A0
};

/** Strength of one motor over time.  [vtable @ 0x8204A16C], 0x1C bytes */
struct gdVibActuator : public xmlDataNode {
    int32_t m_motor = VIB_MOTOR_COUNT;      // +0x10  "Type", a gdVibMotor
    xmlArray<gdVibSample*> m_samples;       // +0x14  in the order of their times

    ~gdVibActuator() override {}                    // [0]  @ 0x8220E940
    void PostLoadChildren() override;               // [3]  @ 0x8220EBD8
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8220EB70
    void AddValues() override;                 // [21] @ 0x8220EBB8
    const char* GetTypeName() const override;       // [22] @ 0x8220EAD0

    /** 0 after the last sample. @ 0x8220E9A8 */
    float GetMagnitude(float time) const;
    float GetDuration() const { return m_samples.m_count != 0 ? m_samples[m_samples.m_count - 1]->m_time : 0.0f; }
};

/** [vtable @ 0x8204A1D4], 0x1C bytes */
struct gdVibEffect : public xmlDataNode {
    gdVibActuator* m_pActuators[VIB_MOTOR_COUNT] = {};  // +0x10
    char* m_pName = nullptr;                // +0x18  "Name"

    ~gdVibEffect() override { rage_free(m_pName); }     // [0]  @ 0x8240DCB8
    void PostLoadChildren() override;               // [3]  @ 0x8220EE28
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8220EDC0
    void AddValues() override;                 // [21] @ 0x8220EE08
    const char* GetTypeName() const override;       // [22] @ 0x8220ED28
};

/** Starts an effect when a message is sent.  [vtable @ 0x8204A244], 0x24 bytes */
struct gdVibEvent : public msgEvent {
    char* m_pEffectName = nullptr;          // +0x18  "EffectName"
    const gdVibEffect* m_pEffect = nullptr; // +0x1C
    int32_t m_effectIndex;                  // +0x20

    ~gdVibEvent() override { rage_free(m_pEffectName); }    // [0] @ 0x8220F8B0
    void PostLoadProperties() override;             // [2]  @ 0x8220FB18
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8220FA50
    void AddValues() override;                 // [21] @ 0x8220FAA8
    const char* GetTypeName() const override;       // [22] @ 0x8220F9B0
    void Fire(const pongMessage* message) override; // [23] @ 0x8220F918
};

/** The motors of one controller.  [vtable @ 0x8204A0F4], 0x1C bytes */
class gdVibrator : public rage::datBase {
public:
    explicit gdVibrator(int32_t controller) : m_controller(controller) {}
    ~gdVibrator() override {}               // [0] @ 0x823083F8, shared code

    void Update();                          // @ 0x8220F5C8
    /** Expanded inline in the original. */
    void Stop();
    /** Also true if no effect runs. @ 0x8220F820 */
    bool IsFinished() const __asm__("_ValidateControllerVibration");
    bool IsEnabled() const;                 // expanded inline
    /** Expanded inline in the original. */
    void SetMotor(int motor, float magnitude);

    bool m_bPulse = false;                  // +0x04  m_pulse is wanted for one frame
    float m_pulse[VIB_MOTOR_COUNT] = {};    // +0x08
    const gdVibEffect* m_pEffect = nullptr; // +0x10
    float m_time = 0.0f;                    // +0x14  since the effect started
    int32_t m_controller;                   // +0x18
};

/** Object at *0x8271A3A8  [vtable @ 0x8204A238], 0x30 bytes */
class gdVibMgr : public rage::datBase {
public:
    enum { kControllerCount = 4 };

    gdVibMgr();                             //     @ 0x8220EEA8
    ~gdVibMgr() override;                   // [0] @ 0x8220EF98 (body 0x8220EFE8); of atSingleton @ 0x821CA3F0

    void AddNodeTypes();                    // @ 0x8220F0A8
    /** Reads vibration.xml. Expanded inline in gdGameData::Load. */
    void Load();
    void Update();                          // expanded inline in the original
    void StopAll();                         // @ 0x8220F208
    /** Turns the right motor on for a frame, for a person whose controller is free. The second argument is not read. @ 0x8220F3A0 */
    void PulseForPlayer(int player, int, float strength);
    /** Frees the arrays; the objects stay in the document. @ 0x8220F290 */
    void Clear();
    /** False if vibration is off or an effect is running. @ 0x8220F480 */
    bool Start(int controller, const gdVibEffect* effect);
    /** Null if there is none with this name. @ 0x8220F550 */
    const gdVibEffect* FindEffect(const char* name) const;

    XmlTree m_tree;                         // +0x04
    xmlArray<gdVibEffect*> m_effects;       // +0x14
    gdVibrator* m_pVibrators[kControllerCount];     // +0x1C
    msgEventHandler* m_pEventHandler = nullptr;     // +0x2C  the first one of the document
};

extern gdVibMgr* g_pVibMgr;                 // @ 0x8271A3A8
