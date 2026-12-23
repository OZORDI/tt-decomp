/**
 * ph_demo_world.hpp — phDemoWorld: a physics level with its simulator, the
 * objects in it, and a debug camera.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The game runs its match in one of these. Pointers are 32-bit addresses.
 */
#pragma once

#include "ph_field_access.hpp"
#include "ph_level.hpp"
#include "ph_update_object.hpp"
#include "ph_world.hpp"

class dcamPolarCam;

/** rage::phDemoWorld  [vtable @ 0x82056E40]. Slots are called through m_pVtable; slot 4 is empty. */
struct phDemoWorld {
    uint32_t m_pVtable;            // +0x00
    uint8_t  _pad04[0x0C];
    uint32_t m_pLevel;             // +0x10  phLevelNew
    uint32_t m_pSimulator;         // +0x14  phSimulator
    int32_t  m_collideTimeCount;   // +0x18  Update prints the average when this is 400
    float    m_collideTime;        // +0x1C
    int32_t  m_showsHelp;          // +0x20  DrawStats lists the keys if not 0
    uint8_t  _pad24[0x40];
    int32_t  m_unk64;              // +0x64  2
    uint8_t  m_unk68;              // +0x68  DrawStats draws nothing if set
    uint8_t  m_isCurrent;          // +0x69  this is g_physicsSystem
    uint8_t  m_unk6A;              // +0x6A  as m_unk68
    uint8_t  m_unk6B;              // +0x6B  DrawStats does nothing if 0
    uint8_t  m_unk6C;              // +0x6C
    uint8_t  m_unk6D;              // +0x6D
    uint8_t  m_unk6E;              // +0x6E
    uint8_t  m_unk6F;              // +0x6F
    uint8_t  m_unk70;              // +0x70
    uint8_t  m_canReset;           // +0x71  the help has the key for a reset
    uint8_t  _pad72[2];
    float    m_unk74;              // +0x74  the frame rate, as m_frameRate
    float    m_frameRate;          // +0x78  frames per second
    float    m_clockFrameTime;     // +0x7C  seconds
    float    m_simFrameTime;       // +0x80  seconds
    float    m_timeWarp;           // +0x84
    uint8_t  m_waitsForFrameTime;  // +0x88  EndFrame sleeps for the rest of m_clockFrameTime
    uint8_t  m_isPaused;           // +0x89
    uint8_t  m_runsOneStep;        // +0x8A  while paused; cleared when a frame is drawn
    uint8_t  m_usesCamera;         // +0x8B
    uint32_t m_pCamera;            // +0x8C  dcamPolarCam
    uint8_t  _pad90[0x10];
    uint8_t  m_wasReset;           // +0xA0
    uint8_t  _padA1[7];
    uint64_t m_frameEndTicks;      // +0xA8  time base at the end of the last frame
    int32_t  m_maxObjects;         // +0xB0
    int32_t  m_objectCount;        // +0xB4  used length of m_pObjects, which can have holes
    uint32_t m_pObjects;           // +0xB8  phDemoObject*[]
    int32_t  m_maxUpdateObjects;   // +0xBC
    int32_t  m_updateObjectCount;  // +0xC0
    uint32_t m_pUpdateObjects;     // +0xC4  objects whose slots 7 and 8 are called around the simulation
    uint8_t  _padC8[4];
    float    m_unkCC;              // +0xCC  8
    float    m_unkD0;              // +0xD0  30
    float    m_unkD4;              // +0xD4  1.54
    float    m_unkD8;              // +0xD8  1.15
    float    m_unkDC;              // +0xDC  1
    uint8_t  m_unkE0;              // +0xE0
    uint8_t  _padE1[3];
    uint32_t m_unkE4[3];           // +0xE4  the last one is a pointer
    uint8_t  _padF0[0x40];         // the game allocates 0x130 bytes

    static void InitPhysics();                                             // @ 0x8227E308
    phDemoWorld* Construct();                                              // @ 0x8227E360
    void Destruct();                                                       // @ 0x8227ECE0

    void Init(int maxNodes, int maxActive, int maxInstances, const phVec4* min, const phVec4* max);  // [0] @ 0x8227E920
    void Reset();                                                          // [1] @ 0x8227E810
    void BeginUpdate();                                                    // [2] @ 0x8227E548
    void Update();                                                         // [3] @ 0x8227E5C8
    void Simulate();                                                       // [5] @ 0x8227F378
    void EndFrame();                                                       // [6] @ 0x8227E468
    void DrawStats();                                                      // [7] @ 0x8227EF30

    void SetFrameRate(float framesPerSecond);                              // @ 0x8227E7B0
    void MakeCurrent();                                                    // @ 0x8227E660
    bool AddToSimulation(phDemoObject* object, uint32_t stays);            // @ 0x8227F580
    phDemoObject* CreateObject(const char* name, const phMat44* matrix, uint32_t unused, uint32_t stays,
                               void* instance);                            // @ 0x8227F5E8

    rage::phLevelNew* Level() const { return phGuestPtr<rage::phLevelNew>(m_pLevel); }
    rage::phSimulator* Simulator() const { return phGuestPtr<rage::phSimulator>(m_pSimulator); }
    dcamPolarCam* Camera() const { return phGuestPtr<dcamPolarCam>(m_pCamera); }
};
PH_CHECK_OFFSET(phDemoWorld, m_unk74, 0x74);
PH_CHECK_OFFSET(phDemoWorld, m_frameEndTicks, 0xA8);
PH_CHECK_OFFSET(phDemoWorld, m_unkE4, 0xE4);

/** Gives an object an archetype and a place. An object without an instance gets a new one. @ 0x8227D040 */
void phDemoObject_SetArchetype(phDemoObject* object, void* archetype, const phMat44* matrix);
