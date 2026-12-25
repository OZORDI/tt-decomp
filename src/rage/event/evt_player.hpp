/**
 * evt_player.hpp — events of the engine (rage::evtInstance): what a type of event does, sets of events that happen at
 * once, timelines with events that have a start and an end, and the player that runs either
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Structures have the layout of the original, with 32-bit pointers.
 */
#pragma once

#include "physics/ph_bound_layout.hpp"
#include "physics/ph_resource.hpp"

extern void* rage_Alloc(uint32_t size);  // @ 0x820DEC88

// rage::evtParameterListLayout
extern "C" uint32_t g_collisionEventParameters[5];  // @ 0x82617DC4
extern "C" uint32_t g_breakEventParameters[5];      // @ 0x82617DB0

namespace rage {

inline constexpr uint32_t kVtableEventSet = 0x8204DA44;

/** A callback, the same as phFunctor. */
struct evtFunctionLayout {
    uint32_t m_pFunction;       // +0x00
    uint32_t m_functionRest;    // +0x04  room for a pointer to a member function
    uint32_t m_pObject;         // +0x08
    uint32_t m_pInvoke;         // +0x0C  gets the address of this and calls the function
};
static_assert(sizeof(evtFunctionLayout) == 0x10, "evtFunctionLayout");

/** What one type of event does. Its virtual functions 0, 1 and 2 start, update and stop an event. */
struct evtTypeLayout {
    uint32_t m_pVtable;                    // +0x00
    uint8_t  m_reservedAfterVtable[0x20];  // +0x04  purpose unknown
    char     m_name[0x20];                 // +0x24
    evtFunctionLayout m_create;            // +0x44  makes an event
    evtFunctionLayout m_place;             // +0x54  constructs an event in a resource
};
static_assert(sizeof(evtTypeLayout) == 0x64, "evtTypeLayout");

/** rage::evtInstance [vtable @ 0x8204DA90; slot 3, 0x82221E80, returns the type at *0x826064E8] */
struct evtInstanceLayout {
    enum Flags : uint16_t { kPlaysForward = 1 << 0, kPlaysBackward = 1 << 1 };

    uint32_t m_pVtable;             // +0x00
    float    m_start;               // +0x04
    float    m_end;                 // +0x08
    uint32_t m_pType;               // +0x0C  evtTypeLayout; may be null
    uint32_t m_typeNameHash;        // +0x10
    uint16_t m_flags;               // +0x14
    uint8_t  m_reservedAfterFlags;  // +0x16  purpose unknown
    uint8_t  m_reservedAtEnd;       // +0x17  purpose unknown
};
static_assert(sizeof(evtInstanceLayout) == 0x18, "evtInstanceLayout");

/** rage::evtSet [vtable @ 0x8204DA44]: events that happen at once. */
struct evtSetLayout {
    uint32_t m_pVtable;                // +0x00
    uint32_t m_pEvents;                // +0x04  evtInstanceLayout**
    uint16_t m_count;                  // +0x08
    uint16_t m_capacity;               // +0x0A
    uint32_t m_reservedAfterCapacity;  // +0x0C  purpose unknown
    uint32_t m_reservedBeforeLast;     // +0x10  purpose unknown
    uint32_t m_reservedAtEnd;          // +0x14  purpose unknown
};
static_assert(sizeof(evtSetLayout) == 0x18, "evtSetLayout");

struct evtTimelineLayout {
    uint32_t m_pEvents;    // +0x00  evtInstanceLayout**, by their start
    uint16_t m_count;      // +0x04
    uint16_t m_capacity;   // +0x06
    uint32_t m_pByEnd;     // +0x08  int32_t*: indices of the events, the last end first
};

/** An array of rage::atAny (see rage/memory/holder.h); each holder belongs to the array. */
struct phAnyArrayLayout {
    uint32_t m_pItems;     // +0x00  their number is in the word before them
    uint16_t m_count;      // +0x04
    uint16_t m_capacity;   // +0x06
};
static_assert(sizeof(phAnyArrayLayout) == 0x08, "phAnyArrayLayout");

/** The parameters that all events of one kind of player get. */
struct evtParameterListLayout {
    phAnyArrayLayout m_parameters;       // +0x00
    uint32_t m_reservedAfterParameters;  // +0x08  purpose unknown
    uint32_t m_pPlaces;                  // +0x0C  int32_t*: places in m_parameters; named by its use
    uint16_t m_placeCount;               // +0x10
    uint16_t m_placeCapacity;            // +0x12
};
static_assert(sizeof(evtParameterListLayout) == 0x14, "evtParameterListLayout");

/** Runs an event set or a timeline and holds the parameters for its events. */
struct evtPlayerLayout {
    enum Direction : int32_t { kForward = 0, kStill = 1, kBackward = 2 };

    /** An event between its start and its end. */
    struct Active {
        uint32_t m_pEvent;    // +0x00
        uint32_t m_data;      // +0x04  belongs to the type of the event
    };

    phAnyArrayLayout m_parameters;      // +0x00
    uint32_t m_pParameterSource;        // +0x08  phAnyArrayLayout that m_parameters was copied from
    uint32_t m_pTimeline;               // +0x0C  used if there is no set
    uint32_t m_pSet;                    // +0x10
    Active   m_active[20];              // +0x14
    int32_t  m_activeCount;             // +0xB4
    float    m_time;                    // +0xB8
    int32_t  m_direction;               // +0xBC  kStill only before the first time
    int32_t  m_nextEvent;               // +0xC0  first event of the timeline that is not over
    uint32_t m_reservedAfterNextEvent;  // +0xC4  purpose unknown
    uint8_t  m_isPlaying;               // +0xC8
    uint8_t  m_reservedAfterIsPlaying;  // +0xC9
    uint8_t  m_reservedBeforeLast;      // +0xCA
    uint8_t  m_reservedAtEnd;           // +0xCB
};
static_assert(sizeof(evtPlayerLayout) == 0xCC, "evtPlayerLayout");

/** What the functions of an event type get besides the event. */
struct evtUpdateLayout {
    float    m_previousTime;     // +0x00
    float    m_time;             // +0x04
    float    m_previousPhase;    // +0x08  0 at the start of the event, 1 at its end
    float    m_phase;            // +0x0C
    uint32_t m_pPlayer;          // +0x10
    uint32_t m_data;             // +0x14  of the event; may be changed
};
static_assert(sizeof(evtUpdateLayout) == 0x18, "evtUpdateLayout");

// ── Types ───────────────────────────────────────────────────────────────────

const char*    evtType_GetName(const evtTypeLayout* type);      // @ 0x82221E68
evtTypeLayout* evtType_FindByName(const char* name);            // @ 0x82221D60
evtTypeLayout* evtType_FindByHash(uint32_t nameHash);           // @ 0x82221DE0

// ── Events and sets ─────────────────────────────────────────────────────────

evtInstanceLayout* evtInstance_Create(const void* element);                        // @ 0x82220B48
void  evtInstance_CopyFrom(evtInstanceLayout* event, const evtInstanceLayout* from);  // slot 2 @ 0x82221E90
void  evtInstancePointer_ResourceConstruct(uint32_t* pointer);                     // @ 0x82220C00
void  evtSet_ResourceConstruct(evtSetLayout* set, const grcResourceMap* map);      // @ 0x82220978
/** Adds copies of the events of another set, and takes its other values. The old array is not freed. */
void  evtSet_CopyFrom(evtSetLayout* set, const evtSetLayout* from);                // @ 0x82220838
void  evtSet_Destructor(evtSetLayout* set);                                        // @ 0x82220A80
void* evtSet_Delete(evtSetLayout* set, uint32_t flags);                            // slot 0 @ 0x822207E8
void  evtSetPointer_ResourceConstruct(uint32_t* pointer);                          // @ 0x8211C9E8

// ── Player ──────────────────────────────────────────────────────────────────

void* phAnyArray_DeleteItems(void* items, int flags);                               // @ 0x821240F8
void evtParameterList_Destructor(evtParameterListLayout* list);                    // @ 0x82124020
void phAny_Assign(uint32_t* any, const uint32_t* from);                            // @ 0x82123FA8

void evtPlayer_ResourceConstruct(evtPlayerLayout* player, const grcResourceMap* map);  // @ 0x82124080
void evtPlayer_CopyParameters(evtPlayerLayout* player, const phAnyArrayLayout* source);  // @ 0x82221C30
void evtPlayer_SetEventSet(evtPlayerLayout* player, evtSetLayout* set);            // @ 0x82220E08

/** Starts at `time`, with the events that are on at that time. */
void evtPlayer_Play(evtPlayerLayout* player, float time, bool forward);            // @ 0x82220E70
/** Goes to `time`, forward or backward, and runs all events in between. Starts if it does not play yet. */
void evtPlayer_Update(evtPlayerLayout* player, float time);                        // @ 0x82221410
/** Goes to `time` and stops all events. */
void evtPlayer_Stop(evtPlayerLayout* player, float time);                          // @ 0x82221110
/** Starts, updates and stops each event of the set. */
void evtPlayer_PlayAtOnce(evtPlayerLayout* player);                                // @ 0x82221338

// ── Inlined in the original ─────────────────────────────────────────────────

inline const phAnyArrayLayout* evtPlayer_CollisionParameters() {
    return reinterpret_cast<const phAnyArrayLayout*>(g_collisionEventParameters);
}

inline const phAnyArrayLayout* evtPlayer_BreakParameters() {
    return reinterpret_cast<const phAnyArrayLayout*>(g_breakEventParameters);
}

/** Constructor, inlined in the original. It leaves m_reservedAtEnd as it is. */
inline void evtSet_Init(evtSetLayout* set) {
    set->m_pVtable = kVtableEventSet;
    set->m_pEvents = 0;
    set->m_count = 0;
    set->m_capacity = 0;
    set->m_reservedAfterCapacity = 0;
    set->m_reservedBeforeLast = 0;
}

inline evtSetLayout* evtSet_Create() {
    evtSetLayout* set = static_cast<evtSetLayout*>(rage_Alloc(sizeof(evtSetLayout)));
    if (set != nullptr) {
        evtSet_Init(set);
    }
    return set;
}

/** Constructor, but for the parameters. */
inline void evtPlayer_Init(evtPlayerLayout* player) {
    player->m_parameters.m_pItems = 0;
    player->m_parameters.m_count = 0;
    player->m_parameters.m_capacity = 0;
    player->m_pTimeline = 0;
    player->m_pSet = 0;
    player->m_activeCount = 0;
    player->m_time = 0.0f;
    player->m_direction = evtPlayerLayout::kStill;
    player->m_isPlaying = 0;
    player->m_reservedAfterIsPlaying = 0;
    player->m_reservedBeforeLast = 0;
    player->m_reservedAtEnd = 0;
}

inline void evtPlayer_Destroy(evtPlayerLayout* player) {
    if (player->m_parameters.m_capacity != 0 && player->m_parameters.m_pItems != 0) {
        phAnyArray_DeleteItems(phGuestPtr<void>(player->m_parameters.m_pItems), 3);
    }
}

} // namespace rage
