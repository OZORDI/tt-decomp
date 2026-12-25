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

namespace rage {
class dcamPolarCam;
}
using rage::dcamPolarCam;

/** phDemoWorld  [vtable @ 0x82056E40] */
class phDemoWorld {
public:
    static void InitPhysics();                                             // @ 0x8227E308

    phDemoWorld();                                                         // @ 0x8227E360
    ~phDemoWorld();                                                        // @ 0x8227ECE0, not virtual

    virtual void Init(int maxNodes, int maxActive, int maxInstances, const phVec4* min, const phVec4* max);  // [0] @ 0x8227E920
    virtual void Reset();                                                  // [1] @ 0x8227E810
    virtual void BeginUpdate();                                            // [2] @ 0x8227E548
    virtual void Update();                                                 // [3] @ 0x8227E5C8
    /** Empty; named after its only caller, which calls it after Update. */
    virtual void OnUpdated() {}                                            // [4] @ 0x8240E6D0, shared code
    virtual void Simulate();                                               // [5] @ 0x8227F378
    virtual void EndFrame();                                               // [6] @ 0x8227E468
    virtual void DrawStats();                                              // [7] @ 0x8227EF30

    void SetFrameRate(float framesPerSecond);                              // @ 0x8227E7B0
    void MakeCurrent();                                                    // @ 0x8227E660
    bool AddToSimulation(phDemoObject* object, uint32_t stays);            // @ 0x8227F580
    phDemoObject* CreateObject(const char* name, const phMat44* matrix, uint32_t unused, uint32_t stays,
                               rage::phInst* instance);                         // @ 0x8227F5E8

    rage::phLevelNew* Level() const { return phGuestPtr<rage::phLevelNew>(m_pLevel); }
    rage::phSimulator* Simulator() const { return phGuestPtr<rage::phSimulator>(m_pSimulator); }
    dcamPolarCam* Camera() const { return phGuestPtr<dcamPolarCam>(m_pCamera); }

    uint8_t  m_reservedAtStart[0x0C];  // +0x04  never touched, purpose unknown
    uint32_t m_pLevel = 0;         // +0x10  phLevelNew
    uint32_t m_pSimulator = 0;     // +0x14  phSimulator
    int32_t  m_collideTimeCount;   // +0x18  Update prints the average when this is 400
    float    m_collideTime;        // +0x1C
    int32_t  m_showsHelp;          // +0x20  DrawStats lists the keys if not 0
    uint8_t  m_reservedAfterShowsHelp[0x40];  // +0x24  never touched, purpose unknown
    int32_t  m_reservedBeforeHidesStats;  // +0x64  2; nothing reads it, purpose unknown
    uint8_t  m_hidesStats;         // +0x68  named by its use: DrawStats draws nothing if set
    uint8_t  m_isCurrent;          // +0x69  this is g_physicsSystem
    uint8_t  m_suppressesStats;    // +0x6A  named by its use, which is the same as that of m_hidesStats
    uint8_t  m_showsStats;         // +0x6B  DrawStats does nothing if 0
    uint8_t  m_reservedFlags[5];   // +0x6C  all 1; pongGameContext::Load clears the first two. Nothing reads them, purpose unknown
    uint8_t  m_canReset;           // +0x71  the help has the key for a reset
    float    m_reservedFrameRate;  // +0x74  the same as m_frameRate; nothing reads it, purpose unknown
    float    m_frameRate;          // +0x78  frames per second
    float    m_clockFrameTime;     // +0x7C  seconds
    float    m_simFrameTime;       // +0x80  seconds
    float    m_timeWarp;           // +0x84
    uint8_t  m_waitsForFrameTime;  // +0x88  EndFrame sleeps for the rest of m_clockFrameTime
    uint8_t  m_isPaused;           // +0x89
    uint8_t  m_runsOneStep;        // +0x8A  while paused; cleared when a frame is drawn
    uint8_t  m_usesCamera;         // +0x8B
    uint32_t m_pCamera;            // +0x8C  dcamPolarCam
    uint8_t  m_reservedAfterCamera[0x10];  // +0x90  never touched, purpose unknown
    uint8_t  m_wasReset;           // +0xA0
    uint64_t m_frameEndTicks;      // +0xA8  time base at the end of the last frame
    int32_t  m_maxObjects;         // +0xB0
    int32_t  m_objectCount;        // +0xB4  used length of m_pObjects, which can have holes
    uint32_t m_pObjects;           // +0xB8  phDemoObject*[]
    int32_t  m_maxUpdateObjects;   // +0xBC
    int32_t  m_updateObjectCount;  // +0xC0
    uint32_t m_pUpdateObjects;     // +0xC4  objects whose slots 7 and 8 are called around the simulation
    uint8_t  m_reservedAfterUpdateObjects[4];  // +0xC8  never touched, purpose unknown
    float    m_reservedNumbers[5];  // +0xCC  8, 30, 1.54, 1.15 and 1; nothing reads them, purpose unknown
    uint8_t  m_reservedFlagAfterNumbers;  // +0xE0  only cleared, purpose unknown
    uint32_t m_reservedWords[2];   // +0xE4  only cleared, purpose unknown
    uint32_t m_pReservedMemory;    // +0xEC  the destructor releases it, but nothing sets it; purpose unknown
    uint8_t  m_reservedAtEnd[0x40];  // +0xF0  never touched; the game allocates 0x130 bytes
};
PH_CHECK_OFFSET32(phDemoWorld, m_reservedFrameRate, 0x74);
PH_CHECK_OFFSET32(phDemoWorld, m_frameEndTicks, 0xA8);
PH_CHECK_OFFSET32(phDemoWorld, m_reservedWords, 0xE4);
static_assert(sizeof(void*) != 4 || sizeof(phDemoWorld) == 0x130, "phDemoWorld");

extern phDemoWorld* g_physicsSystem;  // @ 0x82606568  the current phDemoWorld
