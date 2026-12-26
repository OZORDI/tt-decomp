/**
 * evt_player.cpp — events of the engine: types, sets, and the player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "platform/host_address.h"
#include "rage/event/evt_player.hpp"

#include "physics/ph_heap.hpp"
#include "rage/par_tree.hpp"

extern "C" void rage_free(void* ptr);  // @ 0x820C00C0
extern "C" void rage_DebugLog(const char* format, ...);

// @ 0x8271A370. The image reads it at four places (8211BBC8, 82122DFC, 82221D68, 82221E00) and has no direct write to it, so it
// seems to stay null in the shipped game; a write through another base address is not excluded.
extern "C" uint32_t g_pEventTypes;

namespace rage {

uint32_t ComputeHash(const char* text);  // @ 0x8223A818

static constexpr uint32_t kVtableDatBase = 0x820276C4;
static constexpr uint32_t kVtableEventInstance = 0x8204DA90;

// =============================================================================
// Types
// =============================================================================

struct evtTypeArrayLayout {
    uint32_t m_pTypes;     // +0x00  evtTypeLayout**
    uint16_t m_count;      // +0x04
    uint16_t m_capacity;   // +0x06
};

static evtTypeLayout* GetType(const evtTypeArrayLayout* types, int index) {
    return phGuestPtr<evtTypeLayout>(phGuestPtr<const uint32_t>(types->m_pTypes)[index]);
}

/** @ 0x82221E68 | size: 0x14 */
const char* evtType_GetName(const evtTypeLayout* type) {
    return type != nullptr ? type->m_name : nullptr;
}

/** @ 0x82221D60 | size: 0x7C */
evtTypeLayout* evtType_FindByName(const char* name) {
    const evtTypeArrayLayout* types = phGuestPtr<const evtTypeArrayLayout>(g_pEventTypes);
    for (int i = 0; i < types->m_count; i++) {
        if (strcmp(GetType(types, i)->m_name, name) == 0) {
            return GetType(types, i);
        }
    }
    return nullptr;
}

/** @ 0x82221DE0 | size: 0x84 */
evtTypeLayout* evtType_FindByHash(uint32_t nameHash) {
    const evtTypeArrayLayout* types = phGuestPtr<const evtTypeArrayLayout>(g_pEventTypes);
    const int count = types->m_count;
    for (int i = 0; i < count; i++) {
        if (ComputeHash(GetType(types, i)->m_name) == nameHash) {
            return GetType(types, i);
        }
    }
    return nullptr;
}

// =============================================================================
// Events and sets
// =============================================================================

/** Makes an event of no type for an element of a file. @ 0x82220B48 | size: 0xB4 */
evtInstance* evtInstance_Create(const void* element) {
    const parAttribute* type = static_cast<const parElement*>(element)->FindAttribute("type");
    rage_DebugLog("Couldn't find registered type %s", type->GetString());
    // The original asks for 0x20 bytes.
    evtInstance* event = phGuestPtr<evtInstance>(phHeap_Allocate(0x20));
    if (event == nullptr) {
        return nullptr;
    }
    // m_typeNameHash stays as it is.
    event->m_pVtable = kVtableEventInstance;
    event->m_start = 0.0f;
    event->m_end = 0.0f;
    event->m_pType = 0;
    event->m_flags = 0xF;
    event->m_reservedAfterFlags = 0;
    event->m_reservedAtEnd = 0;
    return event;
}

static evtTypeLayout* s_instanceType = nullptr;  // @ 0x826064E8

/**
 * evtInstance_GetClassType @ 0x82221E80 | size: 0xC
 *
 * The type that belongs to the class of the event. The base class has none: nothing in the game sets it.
 */
evtTypeLayout* evtInstance_GetClassType(const evtInstance*) {
    return s_instanceType;
}

/** @ 0x82221E90 | size: 0x3C */
void evtInstance_CopyFrom(evtInstance* event, const evtInstance* from) {
    event->m_start = from->m_start;
    event->m_end = from->m_end;
    event->m_pType = from->m_pType;
    event->m_typeNameHash = from->m_typeNameHash;
    event->m_flags = from->m_flags;
    event->m_reservedAfterFlags = from->m_reservedAfterFlags;
    event->m_reservedAtEnd = from->m_reservedAtEnd;
}

/** Places a pointer to an event of the base class and the event, or makes it null. @ 0x82220C00 | size: 0x13C */
void evtInstancePointer_ResourceConstruct(uint32_t* pointer) {
    if (!phResource_IsLoading(pointer)) {
        *pointer = 0;
        return;
    }
    phResource_Fixup(pointer, grcResourceMap::GetCurrent());
    grcResourceMap::GetCurrent();
    if (*pointer != 0) {
        evtInstance* event = phGuestPtr<evtInstance>(*pointer);
        event->m_pVtable = kVtableEventInstance;
        event->m_pType = phGuestAddress(evtType_FindByHash(event->m_typeNameHash));
    }
}

/** Constructor for a set in a resource. @ 0x82220978 | size: 0x104 */
void evtSet_ResourceConstruct(evtSet* set, const grcResourceMap* map) {
    set->m_pVtable = kVtableEventSet;
    phResource_Fixup(&set->m_pEvents, map);
    set->m_reservedAfterCapacity = 0;
    set->m_reservedBeforeLast = 0;
    for (int i = 0; i < set->m_count; i++) {
        phResource_Fixup(phGuestPtr<uint32_t>(set->m_pEvents) + i, map);
        evtInstance* event = phGuestPtr<evtInstance>(phGuestPtr<uint32_t>(set->m_pEvents)[i]);
        evtTypeLayout* type = evtType_FindByHash(event->m_typeNameHash);
        typedef void (*PlaceFunction)(evtFunctionLayout*, evtInstance*, const grcResourceMap*);
        reinterpret_cast<PlaceFunction>(HostPointer(type->m_place.m_pInvoke))(&type->m_place, event, map);
        event->m_pType = phGuestAddress(type);
        event->m_typeNameHash = ComputeHash(type->m_name);
    }
}

/** Places a pointer to an event set and the set, or makes it null. @ 0x8211C9E8 | size: 0x130 */
void evtSetPointer_ResourceConstruct(uint32_t* pointer) {
    if (!phResource_IsLoading(pointer)) {
        *pointer = 0;
        return;
    }
    phResource_Fixup(pointer, grcResourceMap::GetCurrent());
    const grcResourceMap* map = grcResourceMap::GetCurrent();
    if (*pointer != 0) {
        evtSet_ResourceConstruct(phGuestPtr<evtSet>(*pointer), map);
    }
}

/**
 * The original does not set m_count to 0 first, so it writes past the array if the set has events already.
 * @ 0x82220838 | size: 0x13C
 */
void evtSet_CopyFrom(evtSet* set, const evtSet* from) {
    const uint16_t capacity = from->m_count;
    uint32_t* events = nullptr;
    if (capacity != 0) {
        events = static_cast<uint32_t*>(rage_Alloc(capacity * sizeof(uint32_t)));
        for (int i = 0; events != nullptr && i < capacity; i++) {
            evtInstancePointer_ResourceConstruct(&events[i]);
        }
    }
    set->m_pEvents = phGuestAddress(events);
    set->m_capacity = capacity;

    typedef evtInstance* (*Create)(evtFunctionLayout*);
    for (int i = 0; i < from->m_count; i++) {
        const uint32_t* const source = &phGuestPtr<const uint32_t>(from->m_pEvents)[i];
        evtTypeLayout* const type = phGuestPtr<evtTypeLayout>(phGuestPtr<const evtInstance>(*source)->m_pType);
        const Create create = reinterpret_cast<Create>(HostPointer(type->m_create.m_pInvoke));
        evtInstance* const event = create(&type->m_create);
        event->m_pType = phGuestAddress(type);
        event->m_typeNameHash = ComputeHash(type->m_name);
        phGuestVCall<2>(event, phGuestPtr<const evtInstance>(*source));
        phGuestPtr<uint32_t>(set->m_pEvents)[set->m_count++] = phGuestAddress(event);
    }
    set->m_reservedAfterCapacity = from->m_reservedAfterCapacity;
    set->m_reservedBeforeLast = from->m_reservedBeforeLast;
    set->m_reservedAtEnd = from->m_reservedAtEnd;
}

/** @ 0x82220A80 | size: 0xC8 */
void evtSet_Destructor(evtSet* set) {
    set->m_pVtable = kVtableEventSet;
    for (int i = 0; i < set->m_count; i++) {
        const uint32_t event = phGuestPtr<const uint32_t>(set->m_pEvents)[i];
        if (event != 0) {
            phGuestVCall<0>(phGuestPtr<void>(event), 1);
        }
    }
    if (set->m_capacity != 0 && set->m_pEvents != 0) {
        phHeap_Free(set->m_pEvents);
    }
    set->m_pVtable = kVtableDatBase;
}

/** @ 0x822207E8 | size: 0x50 */
void* evtSet_Delete(evtSet* set, uint32_t flags) {
    evtSet_Destructor(set);
    if ((flags & 1) != 0) {
        rage_free(set);
    }
    return set;
}

// =============================================================================
// Player: construction
// =============================================================================

/** Deletes the holders and the block of an array, which starts with their number. @ 0x821240F8 | size: 0x6C */
void* phAnyArray_DeleteItems(void* items, int /*flags*/) {
    uint32_t* holders = static_cast<uint32_t*>(items);
    uint32_t* block = holders - 1;
    for (int i = static_cast<int>(*block) - 1; i >= 0; i--) {
        if (holders[i] != 0) {
            phGuestVCall<0>(phGuestPtr<void>(holders[i]), 1);
        }
    }
    rage_free(block);
    return block;
}

/** @ 0x82124020 | size: 0x5C */
void evtParameterList_Destructor(evtParameterListLayout* list) {
    if (list->m_placeCapacity != 0) {
        rage_free(phGuestPtr<void>(list->m_pPlaces));
    }
    if (list->m_parameters.m_capacity != 0 && list->m_parameters.m_pItems != 0) {
        phAnyArray_DeleteItems(phGuestPtr<void>(list->m_parameters.m_pItems), 3);
    }
}

/** Makes `any` hold a copy of what `from` holds. @ 0x82123FA8 | size: 0x78 */
void phAny_Assign(uint32_t* any, const uint32_t* from) {
    const uint32_t copy = *from != 0 ? phGuestVCall<2, uint32_t>(phGuestPtr<void>(*from)) : 0;
    const uint32_t old = *any;
    *any = copy;
    if (old != 0) {
        phGuestVCall<0>(phGuestPtr<void>(old), 1);
    }
}

/**
 * Copies the parameters and remembers where they are from. @ 0x82221C30 | size: 0x128
 * An array of another size is replaced; the original does not free the old one.
 */
void evtPlayer_CopyParameters(evtPlayerLayout* player, const phAnyArrayLayout* source) {
    phAnyArrayLayout& parameters = player->m_parameters;
    const uint32_t count = source->m_count;
    if (parameters.m_count == count) {
        if (parameters.m_capacity == 0) {
            parameters.m_capacity = 0;
            parameters.m_pItems = 0;
        }
        parameters.m_count = 0;
    } else {
        uint32_t* block = count != 0 ? static_cast<uint32_t*>(rage_Alloc(count * 4 + 4)) : nullptr;
        uint32_t* items = nullptr;
        if (block != nullptr) {
            block[0] = count;
            items = block + 1;
            memset(items, 0, count * 4);
        }
        parameters.m_pItems = phGuestAddress(items);
        parameters.m_capacity = static_cast<uint16_t>(count);
    }

    for (int i = 0; i < source->m_count; i++) {
        uint32_t* item = phGuestPtr<uint32_t>(parameters.m_pItems) + parameters.m_count;
        parameters.m_count++;
        phAny_Assign(item, phGuestPtr<const uint32_t>(source->m_pItems) + i);
    }
    player->m_pParameterSource = phGuestAddress(source);
}

/** Selects a set and goes to its start. @ 0x82220E08 | size: 0x64 */
void evtPlayer_SetEventSet(evtPlayerLayout* player, evtSet* set) {
    if (player->m_isPlaying != 0) {
        evtPlayer_Stop(player, player->m_time);
    }
    player->m_pSet = phGuestAddress(set);
    player->m_time = 0.0f;
    player->m_direction = evtPlayerLayout::kForward;
    player->m_nextEvent = 0;
    player->m_reservedAfterIsPlaying = 0;
}

/** Constructor of the player for collisions in a resource. @ 0x82124080 | size: 0x74 */
void evtPlayer_ResourceConstruct(evtPlayerLayout* player, const grcResourceMap* /*map*/) {
    evtPlayer_Init(player);
    evtPlayer_CopyParameters(player, evtPlayer_CollisionParameters());
}

// =============================================================================
// Player: running
// =============================================================================

/** Gives a new event to its type and remembers what it wants to keep. @ 0x822219C0 | size: 0x70 */
void evtPlayer_StartEvent(evtPlayerLayout* player, const evtInstance* event, evtUpdateLayout* update) {
    evtPlayerLayout::Active* active = &player->m_active[player->m_activeCount];
    player->m_activeCount++;
    active->m_pEvent = phGuestAddress(event);
    update->m_data = 0;
    phGuestVCall<0>(phGuestPtr<void>(event->m_pType), event, update);
    active->m_data = update->m_data;
}

/** The place of an event in the list, or the number of events in it. */
static int FindActive(const evtPlayerLayout* player, const evtInstance* event) {
    int i = 0;
    while (i < player->m_activeCount && player->m_active[i].m_pEvent != phGuestAddress(event)) {
        i++;
    }
    return i;
}

/** Updates an event; starts it if it is not on. @ 0x82221A30 | size: 0x11C */
void evtPlayer_UpdateEvent(evtPlayerLayout* player, const evtInstance* event, evtUpdateLayout* update) {
    int index = FindActive(player, event);
    if (index >= player->m_activeCount) {
        evtPlayer_StartEvent(player, event, update);
        index = FindActive(player, event);
    }
    evtPlayerLayout::Active* active = &player->m_active[index];
    update->m_data = active->m_data;
    phGuestVCall<1>(phGuestPtr<void>(event->m_pType), event, update);
    active->m_data = update->m_data;
}

/** Stops an event that is on and takes it out of the list. @ 0x82221B50 | size: 0xE0 */
void evtPlayer_StopEvent(evtPlayerLayout* player, const evtInstance* event, evtUpdateLayout* update) {
    const int index = FindActive(player, event);
    // For an event that is not on the original reads from address 4.
    update->m_data = player->m_active[index].m_data;
    phGuestVCall<2>(phGuestPtr<void>(event->m_pType), event, update);
    for (int i = index; i < player->m_activeCount; i++) {
        player->m_active[i] = player->m_active[i + 1];
    }
    player->m_activeCount--;
}

static int SetCount(const evtPlayerLayout* player) {
    return phGuestPtr<const evtSet>(player->m_pSet)->m_count;
}

static const evtInstance* SetEvent(const evtPlayerLayout* player, int index) {
    const evtSet* set = phGuestPtr<const evtSet>(player->m_pSet);
    return phGuestPtr<const evtInstance>(phGuestPtr<const uint32_t>(set->m_pEvents)[index]);
}

/** An event of the timeline, in the order for the direction. */
static const evtInstance* TimelineEvent(const evtPlayerLayout* player, int direction, int index) {
    const evtTimelineLayout* timeline = phGuestPtr<const evtTimelineLayout>(player->m_pTimeline);
    if (direction != evtPlayerLayout::kForward) {
        index = phGuestPtr<const int32_t>(timeline->m_pByEnd)[index];
    }
    return phGuestPtr<const evtInstance>(phGuestPtr<const uint32_t>(timeline->m_pEvents)[index]);
}

/** Moves on over the events of the timeline that are over at `time`. @ 0x82220D40 | size: 0xC4 */
void evtPlayer_SkipEvents(evtPlayerLayout* player, int direction, float time) {
    const evtTimelineLayout* timeline = phGuestPtr<const evtTimelineLayout>(player->m_pTimeline);
    if (direction == evtPlayerLayout::kForward) {
        while (player->m_nextEvent < timeline->m_count &&
               !(TimelineEvent(player, direction, player->m_nextEvent)->m_end >= time)) {
            player->m_nextEvent++;
        }
    } else if (direction == evtPlayerLayout::kBackward) {
        while (player->m_nextEvent < timeline->m_count &&
               !(TimelineEvent(player, direction, player->m_nextEvent)->m_start <= time)) {
            player->m_nextEvent++;
        }
    }
}

/** Where `time` is in an event, from 0 to 1. */
static float Phase(const evtInstance* event, float time) {
    if (time <= event->m_start) {
        return 0.0f;
    }
    if (time >= event->m_end) {
        return 1.0f;
    }
    return (time - event->m_start) / (event->m_end - event->m_start);
}

static bool PlaysInDirection(const evtInstance* event, int direction) {
    return (direction == evtPlayerLayout::kForward && (event->m_flags & evtInstance::kPlaysForward) != 0) ||
           (direction == evtPlayerLayout::kBackward && (event->m_flags & evtInstance::kPlaysBackward) != 0);
}

static evtUpdateLayout MakeUpdate(const evtPlayerLayout* player, float previousTime, float time) {
    return {previousTime, time, 0.0f, 0.0f, phGuestAddress(player), 0};
}

typedef void (*EventFunction)(evtPlayerLayout*, const evtInstance*, evtUpdateLayout*);

/** Calls a function for each event of the timeline that is on at `time`. */
static void ForEventsAt(evtPlayerLayout* player, float time, EventFunction function, evtUpdateLayout* update) {
    const evtTimelineLayout* timeline = phGuestPtr<const evtTimelineLayout>(player->m_pTimeline);
    for (int i = player->m_nextEvent; i < timeline->m_count; i++) {
        const evtInstance* event = TimelineEvent(player, player->m_direction, i);
        if (event->m_pType == 0) {
            continue;
        }
        if ((player->m_direction == evtPlayerLayout::kForward && event->m_start > time) ||
            (player->m_direction == evtPlayerLayout::kBackward && event->m_end < time)) {
            break;
        }
        if (PlaysInDirection(event, player->m_direction) && event->m_start < time && event->m_end > time) {
            update->m_previousPhase = Phase(event, time);
            update->m_phase = update->m_previousPhase;
            function(player, event, update);
        }
    }
}

/** @ 0x82220E70 | size: 0x2A0 */
void evtPlayer_Play(evtPlayerLayout* player, float time, bool forward) {
    if (player->m_isPlaying != 0) {
        evtPlayer_Stop(player, player->m_time);
    }
    player->m_time = time;
    player->m_isPlaying = 1;
    player->m_direction = forward ? evtPlayerLayout::kForward : evtPlayerLayout::kBackward;
    player->m_nextEvent = 0;
    if (player->m_pTimeline != 0) {
        evtPlayer_SkipEvents(player, player->m_direction, time);
    }

    if (player->m_pSet != 0) {
        evtUpdateLayout update = MakeUpdate(player, 0.0f, 0.0f);
        for (int i = 0; i < SetCount(player); i++) {
            evtPlayer_StartEvent(player, SetEvent(player, i), &update);
        }
    } else {
        evtUpdateLayout update = MakeUpdate(player, time, time);
        ForEventsAt(player, time, evtPlayer_StartEvent, &update);
    }
}

/** @ 0x82221110 | size: 0x228. The phase is that of playing forward, even if it plays backward. */
void evtPlayer_Stop(evtPlayerLayout* player, float time) {
    if (player->m_isPlaying == 0) {
        return;
    }
    if (time != player->m_time) {
        evtPlayer_Update(player, time);
    }
    if (player->m_pSet != 0) {
        evtUpdateLayout update = MakeUpdate(player, 1.0f, 1.0f);
        for (int i = 0; i < SetCount(player); i++) {
            evtPlayer_StopEvent(player, SetEvent(player, i), &update);
        }
    } else {
        evtUpdateLayout update = MakeUpdate(player, time, time);
        ForEventsAt(player, time, evtPlayer_StopEvent, &update);
    }
    player->m_isPlaying = 0;
}

/** The time stands still: updates an event that is on. */
static void UpdateStill(evtPlayerLayout* player, const evtInstance* event, evtUpdateLayout* update) {
    if (event->m_end > update->m_previousTime && event->m_start < update->m_time) {
        update->m_previousPhase = Phase(event, update->m_previousTime);
        update->m_phase = Phase(event, update->m_time);
        if (PlaysInDirection(event, player->m_direction)) {
            evtPlayer_UpdateEvent(player, event, update);
        }
    }
}

/** An event without a length. */
static void RunAtOnce(evtPlayerLayout* player, const evtInstance* event, evtUpdateLayout* update) {
    update->m_previousPhase = 0.0f;
    update->m_phase = 1.0f;
    evtPlayer_StartEvent(player, event, update);
    evtPlayer_UpdateEvent(player, event, update);
    evtPlayer_StopEvent(player, event, update);
}

static void UpdateForward(evtPlayerLayout* player, const evtInstance* event, evtUpdateLayout* update) {
    const float previousTime = update->m_previousTime;
    const float time = update->m_time;
    if (event->m_start == event->m_end) {
        if (event->m_start > previousTime && event->m_start <= time) {
            RunAtOnce(player, event, update);
        }
        return;
    }
    update->m_previousPhase = Phase(event, previousTime);
    update->m_phase = Phase(event, time);
    if (event->m_start >= previousTime && event->m_start < time) {
        evtPlayer_StartEvent(player, event, update);
    }
    if (event->m_end > previousTime && event->m_start < time) {
        evtPlayer_UpdateEvent(player, event, update);
    }
    if (event->m_end <= time && event->m_end > previousTime) {
        evtPlayer_StopEvent(player, event, update);
    }
}

static void UpdateBackward(evtPlayerLayout* player, const evtInstance* event, evtUpdateLayout* update) {
    const float previousTime = update->m_previousTime;
    const float time = update->m_time;
    if (event->m_start == event->m_end) {
        if (event->m_start < previousTime && event->m_start >= time) {
            RunAtOnce(player, event, update);
        }
        return;
    }
    update->m_previousPhase = 1.0f - Phase(event, previousTime);
    update->m_phase = 1.0f - Phase(event, time);
    if (event->m_end <= previousTime && event->m_end > time) {
        evtPlayer_StartEvent(player, event, update);
    }
    if (event->m_start < previousTime && event->m_end > time) {
        evtPlayer_UpdateEvent(player, event, update);
    }
    if (event->m_start >= time && event->m_start < previousTime) {
        evtPlayer_StopEvent(player, event, update);
    }
}

/** @ 0x82221410 | size: 0x5AC */
void evtPlayer_Update(evtPlayerLayout* player, float time) {
    int direction = evtPlayerLayout::kStill;
    if (time < player->m_time) {
        direction = evtPlayerLayout::kBackward;
    } else if (time > player->m_time) {
        direction = evtPlayerLayout::kForward;
    }

    if (player->m_isPlaying == 0) {
        evtPlayer_Play(player, time, direction != evtPlayerLayout::kBackward);
    }
    player->m_isPlaying = 1;
    if (direction != evtPlayerLayout::kStill && direction != player->m_direction) {
        evtPlayer_Stop(player, player->m_time);
        evtPlayer_Play(player, player->m_time, direction == evtPlayerLayout::kForward);
    }

    if (player->m_pSet != 0) {
        evtUpdateLayout update = MakeUpdate(player, 1.0f, 1.0f);
        for (int i = 0; i < SetCount(player); i++) {
            evtPlayer_UpdateEvent(player, SetEvent(player, i), &update);
        }
    } else {
        evtUpdateLayout update = MakeUpdate(player, player->m_time, time);
        if (player->m_pTimeline != 0) {
            evtPlayer_SkipEvents(player, direction, player->m_time);
        }
        const evtTimelineLayout* timeline = phGuestPtr<const evtTimelineLayout>(player->m_pTimeline);
        for (int i = player->m_nextEvent; i < timeline->m_count; i++) {
            const evtInstance* event = TimelineEvent(player, player->m_direction, i);
            if (event->m_pType == 0) {
                continue;
            }
            // The rest of the timeline is still to come.
            if (direction == evtPlayerLayout::kForward) {
                if (event->m_start > time) {
                    break;
                }
                if (PlaysInDirection(event, direction)) {
                    UpdateForward(player, event, &update);
                }
            } else if (direction == evtPlayerLayout::kBackward) {
                if (event->m_end < time) {
                    break;
                }
                if (PlaysInDirection(event, direction)) {
                    UpdateBackward(player, event, &update);
                }
            } else {
                if ((player->m_direction == evtPlayerLayout::kForward && event->m_start > time) ||
                    (player->m_direction == evtPlayerLayout::kBackward && event->m_end < player->m_time)) {
                    break;
                }
                UpdateStill(player, event, &update);
            }
        }
    }

    player->m_time = time;
    if (direction != evtPlayerLayout::kStill) {
        player->m_direction = direction;
    }
}

/** @ 0x82221338 | size: 0xD8 */
void evtPlayer_PlayAtOnce(evtPlayerLayout* player) {
    if (player->m_pSet == 0) {
        return;
    }
    for (int i = 0; i < SetCount(player); i++) {
        const evtInstance* event = SetEvent(player, i);
        evtUpdateLayout update = MakeUpdate(player, 0.0f, 0.0f);
        phGuestVCall<0>(phGuestPtr<void>(event->m_pType), event, &update);
        phGuestVCall<1>(phGuestPtr<void>(event->m_pType), event, &update);
        phGuestVCall<2>(phGuestPtr<void>(event->m_pType), event, &update);
    }
}

} // namespace rage
