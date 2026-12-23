/**
 * ph_demo_world.cpp — phDemoWorld: set-up, the steps of a frame, and the text
 * that shows its state.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_demo_world.hpp"

#include "ph_archetype.hpp"
#include "ph_constraint_solver.hpp"
#include "ph_contact_groups.hpp"
#include "ph_heap.hpp"

#include "game/camera/camera_viewport.hpp"
#include "game/camera/dcam_polar_cam.hpp"
#include "graphics/grc_font.hpp"
#include "rage/at_pool.hpp"
#include "rage/sys_param.hpp"

#include <new>
#if !defined(__PPC__)
#include <chrono>
#endif

extern "C" {
void nop_8240E6D0(const char* format, ...);                        // @ 0x8240E6D0
char* rage_snprintf(char* text, size_t size, const char* format, ...);  // @ 0x820C0B40
void XGetVideoMode(void* mode);                                    // @ 0x82585F0C
void* rage_Alloc(uint32_t size);                                   // @ 0x820DEC88
void Sleep(uint32_t milliseconds);                                 // @ 0x82566C80
extern float g_kTicksPerSec;                                       // @ 0x8202D9A4  milliseconds per tick of the time base
}
void  phInst_SetArchetype(void* instance, void* archetype);  // @ 0x822C9030
void  phOctree_AllocateSearch();                        // @ 0x8229A0E0

extern void*        g_physicsSystem;        // @ 0x82606568  the current phDemoWorld
extern uint8_t      g_unk8260656C;          // @ 0x8260656C
extern void*        g_phSimulatorPtr;       // @ 0x825F5BD0
extern void*        g_phContactGroupsPtr;   // @ 0x825F5BD4
extern void*        g_pPhLevel;             // @ 0x826065E4  the current level
extern void*        g_pHudOverlay;          // @ 0x825EBAA0  the current cameraViewport
extern void*        g_pongMatchTiming;      // @ 0x8271A2E8
sysParam g_optionRealTime("realTime");  // @ 0x825CBA20
extern float        g_frameTimer[];         // @ 0x825CAEB8  frame clock
extern float        g_phNearlyStillDistance;  // @ 0x825C48E0
extern int32_t      g_screenWidth;          // @ 0x825C9014
extern int32_t      g_screenHeight;         // @ 0x825C9018
extern rage::phArchetypeMgr* g_phArchetypeMgr;  // @ 0x826065EC

namespace rage {
void* phInst_Construct(void* object);                                  // @ 0x822C8F70
void  phSimulator_UpdateInstances(phSimulator* simulator, float timeStep);  // @ 0x822C1CB0 (was phSimulator_1CB0_p45)
}

// For bound types that the physics library does not know, see ph_bound_load.cpp.
namespace rage { struct ResourceMap; }
using grcResourceMap = rage::ResourceMap;
void* phMorphGeometry_CreateByName(const char* typeName);                               // @ 0x82345D08
bool  phOptionalBound_ResourceConstruct(void* self, const grcResourceMap* map);         // @ 0x82345C88
extern rage::phFunctor g_phBoundCreateByName;      // @ 0x8261A710
extern rage::phFunctor g_phBoundPlaceUnknownType;  // @ 0x8261A720

namespace {

const uint32_t kDemoWorldVtable = 0x82056E40;
const uint32_t kInstanceSize = 0x50;
const int kMaxConstraintRows = 93;
const int kMaxPointConstraints = 12;
const int kPointConstraintSize = 0xB0;
const int kCollideTimeSamples = 400;

/** Time base register of the processor. */
uint64_t ReadTicks() {
#if defined(__PPC__)
    uint64_t ticks = 0;
    __asm__ volatile("mftb %L0" : "+r"(ticks));  // one instruction reads all 64 bits on this processor
    return ticks;
#else
    using Ticks = std::chrono::duration<int64_t, std::ratio<1, 49875000>>;
    return static_cast<uint64_t>(
        std::chrono::duration_cast<Ticks>(std::chrono::steady_clock::now().time_since_epoch()).count());
#endif
}

float GetDisplayRefreshRate() {
    struct {
        uint8_t m_unk00[0x14];
        float   m_refreshRate;  // +0x14
        uint8_t m_unk18[0x18];
    } videoMode;
    XGetVideoMode(&videoMode);
    return videoMode.m_refreshRate;
}

/** The frame clock at 0x825CAEB8. */
struct FrameClock {
    float    m_unk00[2];
    float    m_frameTime;        // +0x08
    float    m_frameRate;        // +0x0C
    float    m_unk10[2];
    float    m_unk18;            // +0x18  a frame rate
    float    m_unk1C;            // +0x1C  a frame time
    float    m_unk20[3];
    uint32_t m_isFixed;          // +0x2C  the frame time does not follow the real time
    uint8_t  m_unk30;
    uint8_t  m_unk31;            // +0x31
    uint8_t  m_unk32[2];
    uint32_t m_unk34;            // +0x34  0 for real time
};
PH_CHECK_OFFSET(FrameClock, m_unk34, 0x34);

FrameClock& Clock() {
    return *reinterpret_cast<FrameClock*>(g_frameTimer);
}

/** Every frame lasts equally long. */
void SetFixedFrameRate(float framesPerSecond) {
    FrameClock& clock = Clock();
    clock.m_unk18 = framesPerSecond;
    clock.m_isFixed = 1;
    clock.m_unk34 = 1;
    const float frameTime = 1.0f / framesPerSecond;
    clock.m_unk1C = frameTime;
    clock.m_frameTime = frameTime;
    clock.m_frameRate = 1.0f / frameTime;
}

/** Calls `function` with each object of an array that can have holes. */
template <class Function> void ForEachObject(const int32_t& count, const uint32_t& array, Function function) {
    for (int i = 0; i < count; i++) {
        void* object = phGuestPtr(phGuestPtr<uint32_t>(array)[i]);
        if (object != nullptr) {
            function(object);
        }
    }
}

bool IsInLevel(const void* object) {
    const void* instance = PointerAt(object, 0x14);
    return FieldAt<uint16_t>(instance, 8) != rage::kInvalidLevelIndex;
}

/** An empty level. The original has this constructor inlined. */
rage::phLevelNew* CreateLevel() {
    rage::phLevelNew* level = phGuestPtr<rage::phLevelNew>(phHeap_Allocate(sizeof(rage::phLevelNew)));
    if (level != nullptr) {
        FieldAt<uint8_t>(level, 0x0C) = 0;
        level->m_maxInstances = 0;
        level->m_maxActive = 0;
        level->m_instanceCount = 0;
        level->m_activeCount = 0;
        level->m_inactiveCount = 0;
        level->m_fixedCount = 0;
        level->m_pStates = 0;
        level->m_isFrozen = 0;
        FieldAt<uint32_t>(level, 0x04) = 0;
        FieldAt<uint32_t>(level, 0x08) = 0;
        level->m_pVtable = 0x82059894;
        level->m_keepNodes = 0;
        level->m_min = phSplat(0.0f);
        level->m_max = phSplat(0.0f);
        level->m_splitCount = 5;
        level->m_halfWidth = 0.0f;
        level->m_mergeCount = 4;
        level->m_pEntries = 0;
        level->m_pFreeIndices = 0;
        level->m_pActiveColliders = 0;
        level->m_pActiveIndices = 0;
        level->m_maxNodes = 0;
        level->m_nodeCount = 0;
        level->m_pNodes = 0;
        level->m_pFreeNodes = 0;
    }
    return level;
}

} // namespace

// ── Set-up ──────────────────────────────────────────────────────────────────

/** phDemoWorld::InitPhysics (game_E308) @ 0x8227E308 | size: 0x58 — what all worlds share */
void phDemoWorld::InitPhysics() {
    rage::phArchetypeMgr::Create();
    Clock().m_unk31 = 1;
    g_unk8260656C = 1;
    g_physicsSystem = nullptr;
    phOctree_AllocateSearch();
}

/** phDemoWorld::Construct (game_E360) @ 0x8227E360 | size: 0x104 — runs at the refresh rate of the display */
phDemoWorld* phDemoWorld::Construct() {
    m_pVtable = kDemoWorldVtable;
    m_frameEndTicks = ReadTicks();
    m_showsHelp = 0;
    m_unk70 = 1;
    m_unk6E = 1;
    m_unk6F = 1;
    m_canReset = 1;
    m_unk64 = 2;
    m_isPaused = 0;
    m_usesCamera = 1;
    m_unk6A = 0;
    m_unk68 = 0;
    SetFrameRate(GetDisplayRefreshRate());

    m_waitsForFrameTime = 1;
    m_pObjects = 0;
    m_pUpdateObjects = 0;
    m_pLevel = 0;
    m_unkCC = 8.0f;
    m_maxObjects = -1;
    m_objectCount = -1;
    m_maxUpdateObjects = -1;
    m_updateObjectCount = -1;
    m_unkD0 = 30.0f;
    m_pSimulator = 0;
    m_unkE0 = 0;
    m_unkE4[0] = 0;
    m_unkE4[1] = 0;
    m_unkD4 = 1.54f;
    m_unkE4[2] = 0;
    m_unk6B = 1;
    m_unk6C = 1;
    m_unk6D = 1;
    m_unkD8 = 1.15f;
    m_collideTimeCount = 0;
    m_unkDC = 1.0f;
    m_collideTime = 0.0f;
    return this;
}

/**
 * phDemoWorld::Init (phDemoWorld_vfn_0) @ 0x8227E920 | size: 0x3BC | slot 0
 *
 * Makes the level for the space between `min` and `max`, the simulator, the
 * array of objects and the camera. Also sets the functions that make the bounds
 * the physics library does not know.
 */
void phDemoWorld::Init(int maxNodes, int maxActive, int maxInstances, const phVec4* min, const phVec4* max) {
    rage::phLevelNew* level = CreateLevel();
    level->SetExtents(min, max);
    level->m_maxInstances = static_cast<uint16_t>(maxInstances);
    level->m_maxActive = static_cast<uint16_t>(maxActive);
    level->m_maxNodes = static_cast<uint16_t>(maxNodes);
    phGuestVCall<2>(level);
    m_pLevel = AddressOf(level);

    rage::phSimulator* simulator = phGuestPtr<rage::phSimulator>(phHeap_Allocate(sizeof(rage::phSimulator)));
    m_pSimulator = simulator != nullptr ? AddressOf(simulator->Construct()) : 0;
    FieldAt<uint16_t>(Simulator(), 0x2E) = 8;
    Simulator()->Init(level, maxActive);
    g_phNearlyStillDistance = 0.001f;
    g_phConstraintSolver.Construct(kMaxConstraintRows);

    m_objectCount = 0;
    m_maxObjects = maxInstances;
    m_pObjects = phHeap_Allocate(phHeap_ArraySize(maxInstances, sizeof(uint32_t)));
    for (int i = 0; i < m_maxObjects; i++) {
        phGuestPtr<uint32_t>(m_pObjects)[i] = 0;
    }

    void* memory = phGuestPtr(phHeap_Allocate(sizeof(dcamPolarCam)));
    dcamPolarCam* camera = memory != nullptr ? new (memory) dcamPolarCam : nullptr;
    m_pCamera = AddressOf(camera);
    camera->SetPolar({0.0f, 0.0f, 0.0f, 0.0f}, 3.0f, 3.12f, 0.3f);
    camera->m_target = {0.0f, 2.333f, -6.0f, 0.0f};  // w is not set in the original

    rage::phContactGroups* contacts = Simulator()->Contacts();
    void* pool = phGuestPtr(phHeap_Allocate(0x14));
    if (pool != nullptr) {
        new (pool) rage::atPoolBase(kPointConstraintSize, kMaxPointConstraints);
    }
    contacts->m_pConstraintPool = AddressOf(pool);
    contacts->m_pConstraints = phHeap_Allocate(kMaxPointConstraints * sizeof(uint32_t));
    contacts->m_constraintCount = 0;

    g_phBoundCreateByName = rage::phMakeFunctor(&phMorphGeometry_CreateByName);
    g_phBoundPlaceUnknownType = rage::phMakeFunctor(&phOptionalBound_ResourceConstruct);
}

/** phDemoWorld::SetFrameRate (game_E7B0) @ 0x8227E7B0 | size: 0x60 */
void phDemoWorld::SetFrameRate(float framesPerSecond) {
    m_unk74 = framesPerSecond;
    m_frameRate = framesPerSecond;
    m_timeWarp = 1.0f;
    m_clockFrameTime = 1.0f / framesPerSecond;
    m_simFrameTime = 1.0f / framesPerSecond;
    if (m_isCurrent) {
        SetFixedFrameRate(1.0f / m_clockFrameTime);
    }
}

/**
 * phDemoWorld::MakeCurrent (game_E660) @ 0x8227E660 | size: 0x14C
 *
 * Sets the globals of the physics library to this world, and the frame clock to
 * its frame rate. With the option "realTime" the clock follows the real time.
 */
void phDemoWorld::MakeCurrent() {
    phDemoWorld* previous = static_cast<phDemoWorld*>(g_physicsSystem);
    if (previous == this) {
        return;
    }
    if (previous != nullptr && previous->m_isCurrent) {
        previous->m_isCurrent = 0;
        g_physicsSystem = nullptr;
    }

    if (g_optionRealTime.IsSet()) {
        const float refreshRate = GetDisplayRefreshRate();
        Clock().m_unk18 = 60.0f;
        Clock().m_unk34 = 0;
        Clock().m_unk1C = refreshRate != 0.0f ? 1.0f / refreshRate : 0.0f;
        FieldAt<uint32_t>(g_pongMatchTiming, 0x38) = 0;
    } else {
        SetFixedFrameRate(m_frameRate);
        FieldAt<uint32_t>(g_pongMatchTiming, 0x38) = 1;
    }

    g_phSimulatorPtr = Simulator();
    if (Simulator()->m_pContacts != 0) {
        g_phContactGroupsPtr = Simulator()->Contacts();
    }
    g_physicsSystem = this;
    m_isCurrent = 1;
    g_pPhLevel = Level();
}

/** Deletes the objects that belong to the world, and the array. */
static void DeleteObjects(int32_t count, uint32_t objects) {
    if (objects == 0) {
        return;
    }
    for (int i = 0; i < count; i++) {
        auto* const object = phGuestPtr<phDemoObject>(phGuestPtr<uint32_t>(objects)[i]);
        if (object != nullptr && object->m_unk84) {
            phGuestVCall<2>(object, 1);
        }
    }
    phHeap_Free(objects);
}

/** phDemoWorld::~phDemoWorld (atSingleton_ECE0_h) @ 0x8227ECE0 | size: 0x24C — not virtual; the caller frees the memory */
void phDemoWorld::Destruct() {
    if (m_isCurrent) {
        m_isCurrent = 0;
        g_physicsSystem = nullptr;
    }
    rage_free(phGuestPtr(m_unkE4[2]));
    m_unkE4[2] = 0;
    g_phConstraintSolver.Destruct();

    phGuestVCall<3>(Level());
    if (m_pLevel != 0) {
        phGuestVCall<0>(Level(), 1);
    }
    m_pLevel = 0;
    if (m_pSimulator != 0) {
        phGuestVCall<0>(Simulator(), 1);
    }
    m_pSimulator = 0;
    DeleteObjects(m_objectCount, m_pObjects);
    DeleteObjects(m_updateObjectCount, m_pUpdateObjects);
}

/** phDemoWorld::Reset (phDemoWorld_vfn_1) @ 0x8227E810 | size: 0x10C | slot 1 — puts all objects back to where they were */
void phDemoWorld::Reset() {
    phGuestVCall<1>(Level());

    rage::phSimulator* simulator = Simulator();
    simulator->m_skipsPreUpdate = 1;
    if (simulator->m_pContacts != 0) {
        simulator->Contacts()->Clear();
    }
    simulator->m_inactiveTestCount = 0;
    simulator->m_firstTestCount = 0;

    const auto reset = [this](void* object) { phGuestVCall<3>(object, Level(), Simulator()); };
    ForEachObject(m_objectCount, m_pObjects, reset);
    ForEachObject(m_updateObjectCount, m_pUpdateObjects, reset);
    m_wasReset = 1;
    if (m_isPaused) {
        m_runsOneStep = 1;
    }
}

// ── Objects ─────────────────────────────────────────────────────────────────

/** phDemoObject_SetArchetype (pongNetMessageHolder_D040) @ 0x8227D040 | size: 0x10C */
void phDemoObject_SetArchetype(phDemoObject* object, void* archetype, const phMat44* matrix) {
    phMat44& resetMatrix = *reinterpret_cast<phMat44*>(object->m_resetMatrix);
    resetMatrix = *matrix;
    if (object->m_pInstance == 0) {
        void* instance = rage_Alloc(kInstanceSize);
        object->m_pInstance = instance != nullptr ? AddressOf(rage::phInst_Construct(instance)) : 0;
    }
    void* instance = phGuestPtr(object->m_pInstance);
    phInst_SetArchetype(instance, archetype);
    FieldAt<phMat44>(instance, 0x10) = resetMatrix;
    const uint16_t levelIndex = FieldAt<uint16_t>(instance, 8);
    if (levelIndex != rage::kInvalidLevelIndex) {
        phGuestVCall<11>(g_pPhLevel, uint32_t(levelIndex));
    }
}

/** phDemoWorld::AddToSimulation (game_F580) @ 0x8227F580 | size: 0x68 — false if the level is full */
bool phDemoWorld::AddToSimulation(phDemoObject* object, uint32_t stays) {
    Simulator()->AddInstance(phGuestPtr<rage::phInst>(object->m_pInstance), stays);
    if (!IsInLevel(object)) {
        return false;
    }
    object->m_updateMode = PH_UPDATE_ADD;
    return true;
}

/**
 * phDemoWorld::CreateObject (game_F5E8) @ 0x8227F5E8 | size: 0xBC
 *
 * Adds an object with the archetype and the drawable that have this name.
 * Without `instance` the object gets a new one.
 */
phDemoObject* phDemoWorld::CreateObject(const char* name, const phMat44* matrix, uint32_t /*unused*/, uint32_t stays,
                                        void* instance) {
    phDemoObject* object = phDemoWorld_AddObject(this);
    rage::phArchetype* archetype = g_phArchetypeMgr->Get(name);
    if (instance == nullptr) {
        phDemoObject_SetArchetype(object, archetype, matrix);
    } else {
        if (archetype == nullptr) {
            return nullptr;
        }
        phInst_SetArchetype(instance, archetype);
        phDemoObject_SetInstance(object, instance, matrix);
    }
    AddToSimulation(object, stays);
    phDemoObject_Load(object, name);
    return object;
}

// ── Frame ───────────────────────────────────────────────────────────────────

/** phDemoWorld::BeginUpdate (phDemoWorld_vfn_2) @ 0x8227E548 | size: 0x7C | slot 2 */
void phDemoWorld::BeginUpdate() {
    m_wasReset = 0;
    ForEachObject(m_updateObjectCount, m_pUpdateObjects, [](void* object) {
        if (IsInLevel(object)) {
            phGuestVCall<8>(object);
        }
    });
}

/** phDemoWorld::Update (phDemoWorld_vfn_3) @ 0x8227E5C8 | size: 0x94 | slot 3 — the camera also moves during a pause */
void phDemoWorld::Update() {
    if (!m_isPaused || m_runsOneStep) {
        phGuestVCall<5>(this);
    }
    if (m_usesCamera) {
        Camera()->Update(Clock().m_frameTime);
    }
}

/** phDemoWorld::Simulate (phDemoWorld_vfn_5) @ 0x8227F378 | size: 0x144 | slot 5 */
void phDemoWorld::Simulate() {
    const bool isDone = (phGuestVCall<1, uint32_t>(Simulator(), Clock().m_frameTime) & 0xFF) != 0;
    rage::phSimulator_UpdateInstances(Simulator(), Clock().m_frameTime);
    if (!isDone) {
        ForEachObject(m_updateObjectCount, m_pUpdateObjects, [](void* object) {
            if (IsInLevel(object)) {
                phGuestVCall<7>(object);
            }
        });
    }

    if (m_collideTimeCount == kCollideTimeSamples) {
        nop_8240E6D0("Average Collide Time (from phDemoWorld): %f", static_cast<double>(m_collideTime * 0.0025f));
        const int32_t tests = FieldAt<int32_t>(Level(), 0x04);
        const int32_t hits = FieldAt<int32_t>(Level(), 0x08);
        nop_8240E6D0("Sphere Tests : %d / %d (%f)", hits, tests,
                     static_cast<double>(static_cast<float>(hits) / static_cast<float>(tests)));
        m_collideTime = 0.0f;
        m_collideTimeCount = 0;
    }
}

/** phDemoWorld::EndFrame (phDemoWorld_vfn_6) @ 0x8227E468 | size: 0xE0 | slot 6 */
void phDemoWorld::EndFrame() {
    if (m_usesCamera) {
        static_cast<cameraViewport*>(g_pHudOverlay)->SetCameraMatrix(Camera()->GetMatrix());
    }
    phGuestVCall<7>(this);
    if (m_waitsForFrameTime) {
        const int64_t ticks = static_cast<int64_t>(ReadTicks() - m_frameEndTicks);
        const float elapsed = static_cast<float>(ticks) * g_kTicksPerSec;
        const int32_t milliseconds = static_cast<int32_t>(m_clockFrameTime * 1000.0f - elapsed + 0.5f);
        if (milliseconds > 0) {
            Sleep(milliseconds + 1);
        }
    }
    m_frameEndTicks = ReadTicks();
}

/** phDemoWorld::DrawStats (phDemoWorld_vfn_7) @ 0x8227EF30 | size: 0x444 | slot 7 */
void phDemoWorld::DrawStats() {
    if (!m_unk6B) {
        return;
    }
    if (!m_unk6A && !m_unk68) {
        const float x = 5.0f;
        const float lineHeight = 10.0f;
        const auto draw = [](float left, float y, const char* text) {
            g_pGrcFont->Draw(left, y, 0.0f, g_pGrcFont->m_color, 1.0f, 1.0f, text);
        };

        draw(x, 10.0f, "Display Help:     ?");
        draw(x, 10.0f, "Cycle Stats Page: ?");  // over the first line, as in the original
        if (m_showsHelp != 0) {
            float y = 20.0f;
            draw(x, y, "Cycle Draw Mode:  ?");
            if (m_canReset) {
                y = 30.0f;
                draw(x, y, "Reset:            ?");
            }
            y += lineHeight;  // leaves a line free
            const char* const keys[] = {"Draw Debug:       ?", "Awaken All:       ?", nullptr,
                                        "Rotate Left:      ?", "Rotate Right:     ?", "Rotate Up:        ?",
                                        "Rotate Down:      ?", "Zoom in:          ?", "Zoom out:         ?"};
            for (const char* key : keys) {
                y += lineHeight;
                if (key != nullptr) {
                    draw(x, y, key);
                }
            }
        }

        const float left = static_cast<float>(g_screenWidth) - 200.0f;
        float y = static_cast<float>(g_screenHeight) - 80.0f;
        const auto print = [&](const char* format, float value) {
            char text[100];
            rage_snprintf(text, sizeof text, format, static_cast<double>(value));
            draw(left, y, text);
            y += lineHeight;
        };
        print("FPS: %6.2f", m_frameRate);
        print("clock msec/f: %6.3f", m_clockFrameTime * 1000.0f);
        print("sim msec/f:   %6.3f", m_simFrameTime * 1000.0f);
        print("timewarp:         %6.3f", m_timeWarp);
        if (m_isPaused) {
            draw(left, y, "Paused");
        }
    }
    m_runsOneStep = 0;
}
