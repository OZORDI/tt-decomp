/**
 * session_lookup.cpp — message lookup by id and conditional list additions
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The snSession_ and netFirewall_ names predate this reading and are not
 * backed by the binary; what the ids and lists stand for is not known.
 */

#include "../memory/memory_internal.hpp"

// Tables of {pointer, unknown} pairs, one per id range.
extern uint32_t g_lookup_table_F148[];  // @ 0x825C5320 — ids from 0x1001
extern uint32_t g_lookup_table_EE58[];  // @ 0x825C57A0 — ids from 0x3001
extern uint32_t g_lookup_table_EFD0[];  // @ 0x825C5438 — ids from 0x801
extern uint32_t g_lookup_table_F2C0[];  // @ 0x825C5218 — ids from 0x4801
extern uint32_t g_lookup_table_F438[];  // @ 0x825C51B0 — ids from 0x5001
extern uint32_t g_lookup_table_F5B0[];  // @ 0x825C5140 — ids from 0x2801

extern uint8_t* g_playerTable;     // @ 0x8271A324
extern uint8_t* g_render_obj_ptr;  // @ 0x825EAB2C

extern bool atSingleton_7068_fw(uint8_t* manager, uint32_t playerIndex, void* entry);  // @ 0x82117068

namespace {

void* LookupById(const uint32_t* table, uint32_t id, int32_t firstId) {
    return GuestPointer(table[(static_cast<int32_t>(id & 0xFFFFu) - firstId) * 2]);
}

/** List with an entry limit; virtual slot 0 creates the entry to add. */
struct LimitedList {
    uint32_t m_vtable;    // +0x00
    int32_t m_count;      // +0x04
    int32_t m_maxCount;   // +0x08
    uint8_t m_pad0C[24];  // +0x0C
    int32_t m_minimum;    // +0x24
    int32_t m_maximum;    // +0x28
};
static_assert(sizeof(LimitedList) == 0x2C, "LimitedList size mismatch");

/** The object at +0xFC of the player's 8-byte table step. */
void* GetPlayerStats(uint32_t playerIndex) {
    return GuestPointer(*reinterpret_cast<uint32_t*>(g_playerTable + playerIndex * 8 + 0xFC));
}

/** Virtual slot 2 returns the address of the numbered value. */
int32_t GetStat(void* stats, int32_t index) {
    using GetStatFn = const int32_t* (*)(void* self, int32_t index);
    return *GuestVirtual<GetStatFn>(stats, 2)(stats, index);
}

void AddEntry(uint8_t* manager, uint32_t playerIndex, LimitedList* list) {
    using CreateEntryFn = void* (*)(LimitedList* self);
    void* entry = GuestVirtual<CreateEntryFn>(list, 0)(list);
    if (atSingleton_7068_fw(manager, playerIndex, entry)) {
        ++list->m_count;
    }
}

}  // namespace

/** snSession_LookupById_4097 @ 0x8225F148 | size: 0x20 */
void* snSession_LookupById_4097(uint32_t id) {
    return LookupById(g_lookup_table_F148, id, 0x1001);
}

/** snSession_LookupById_12289 @ 0x8225EE58 | size: 0x20 */
void* snSession_LookupById_12289(uint32_t id) {
    return LookupById(g_lookup_table_EE58, id, 0x3001);
}

/** snSession_LookupById_2049 @ 0x8225EFD0 | size: 0x20 */
void* snSession_LookupById_2049(uint32_t id) {
    return LookupById(g_lookup_table_EFD0, id, 0x801);
}

/** snSession_LookupById_18433 @ 0x8225F2C0 | size: 0x20 */
void* snSession_LookupById_18433(uint32_t id) {
    return LookupById(g_lookup_table_F2C0, id, 0x4801);
}

/** snSession_LookupById_20481 @ 0x8225F438 | size: 0x20 */
void* snSession_LookupById_20481(uint32_t id) {
    return LookupById(g_lookup_table_F438, id, 0x5001);
}

/** snSession_LookupById_10241 @ 0x8225F5B0 | size: 0x20 */
void* snSession_LookupById_10241(uint32_t id) {
    return LookupById(g_lookup_table_F5B0, id, 0x2801);
}

/**
 * netFirewall_TryAddByMaxCount @ 0x82117EF0 | size: 0xB8
 *
 * Adds an entry if the list has room and value 21 is at least the minimum.
 */
void netFirewall_TryAddByMaxCount(uint8_t* manager, uint32_t channelIdx, uint8_t* filter) {
    auto* list = reinterpret_cast<LimitedList*>(filter);
    if (list->m_count < list->m_maxCount &&
        GetStat(GetPlayerStats(channelIdx), 21) >= list->m_minimum) {
        AddEntry(manager, channelIdx, list);
    }
}

/**
 * netFirewall_TryAddByDualRange @ 0x82117D28 | size: 0xE8
 *
 * As above for value 20 at least the minimum and value 2 at most the maximum.
 */
void netFirewall_TryAddByDualRange(uint8_t* manager, uint32_t channelIdx, uint8_t* filter) {
    auto* list = reinterpret_cast<LimitedList*>(filter);
    if (list->m_count >= list->m_maxCount) {
        return;
    }
    void* stats = GetPlayerStats(channelIdx);
    if (GetStat(stats, 20) >= list->m_minimum && GetStat(stats, 2) <= list->m_maximum) {
        AddEntry(manager, channelIdx, list);
    }
}

/**
 * netFirewall_TryAddByFrameRange @ 0x82117E10 | size: 0xE0
 *
 * As above, but the minimum applies to one more than the sum of the words at
 * +0x1C and +0x20 of g_render_obj_ptr, and the maximum to value 13.
 */
void netFirewall_TryAddByFrameRange(uint8_t* manager, uint32_t channelIdx, uint8_t* filter) {
    auto* list = reinterpret_cast<LimitedList*>(filter);
    if (list->m_count >= list->m_maxCount) {
        return;
    }
    const int32_t total = *reinterpret_cast<int32_t*>(g_render_obj_ptr + 0x1C) +
                          *reinterpret_cast<int32_t*>(g_render_obj_ptr + 0x20) + 1;
    if (total >= list->m_minimum && GetStat(GetPlayerStats(channelIdx), 13) <= list->m_maximum) {
        AddEntry(manager, channelIdx, list);
    }
}
