/**
 * virtual_functions.cpp — our functions for the function tables of the original program
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game; see include/platform/virtual_functions.hpp.
 */
#include "platform/virtual_functions.hpp"

#if !TT_PLATFORM_XBOX360 && !defined(__powerpc__)

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "physics/frag_type_child.hpp"
#include "physics/ph_bound_layout.hpp"
#include "physics/ph_heap.hpp"
#include "rage/event/evt_player.hpp"

extern "C" void rage_free(void* memory);

void* environmentCloth_ScalarDtor(void* self, uint32_t flags);
void* clothController_ScalarDtor(void* self, uint32_t flags);

namespace {

/** Where the tables of the original program are. Those of the host's program are far below. */
constexpr uint32_t kTablesBegin = 0x82000000;
constexpr uint32_t kTablesEnd = 0x82100000;

/** Slot 0 of a class whose destructor does nothing. */
void* DeletePlain(void* self, uint32_t flags) {
    if ((flags & 1) != 0) {
        rage_free(self);
    }
    return self;
}

/** Slot 2 of rage::atAny::Holder. */
template <uint32_t Size>
uint32_t CloneHolder(const void* self) {
    const uint32_t copy = phHeap_Allocate(Size);
    if (copy != 0) {
        std::memcpy(HostPointer(copy), self, Size);
    }
    return copy;
}

struct Entry {
    uint32_t table;
    int      slot;
    void*    function;
};

template <class Function>
void* AddressOfFunction(Function* function) {
    return reinterpret_cast<void*>(function);
}

const Entry kEntries[] = {
    {0x820276C4, 0, AddressOfFunction(DeletePlain)},                      // rage::datBase
    {0x82032CA4, 0, AddressOfFunction(rage::fragType_Delete)},
    {0x82033040, 0, AddressOfFunction(rage::fragTypeChild_Delete)},
    {0x8204DA44, 0, AddressOfFunction(rage::evtSet_Delete)},
    {0x8204DA90, 0, AddressOfFunction(DeletePlain)},                      // rage::evtInstance
    {0x8204DA90, 2, AddressOfFunction(rage::evtInstance_CopyFrom)},
    {0x82071C34, 0, AddressOfFunction(environmentCloth_ScalarDtor)},
    {0x82071C40, 0, AddressOfFunction(clothController_ScalarDtor)},
    {0x82032E34, 0, AddressOfFunction(DeletePlain)},                      // rage::atAny::Holder: a vector
    {0x82032E34, 2, AddressOfFunction(CloneHolder<0x20>)},
    {0x82032E48, 0, AddressOfFunction(DeletePlain)},                      // float
    {0x82032E48, 2, AddressOfFunction(CloneHolder<8>)},
    {0x82032E5C, 0, AddressOfFunction(DeletePlain)},                      // rage::fragInst*
    {0x82032E5C, 2, AddressOfFunction(CloneHolder<8>)},
    {0x82032E70, 0, AddressOfFunction(DeletePlain)},                      // int
    {0x82032E70, 2, AddressOfFunction(CloneHolder<8>)},
    {0x82032E84, 0, AddressOfFunction(DeletePlain)},                      // rage::phInst*
    {0x82032E84, 2, AddressOfFunction(CloneHolder<8>)},
    {0x82033290, 0, AddressOfFunction(DeletePlain)},                      // const rage::Matrix34*
    {0x82033290, 2, AddressOfFunction(CloneHolder<8>)},
};

}  // namespace

void* VirtualFunction(const void* object, int slot) {
    uint32_t table;
    std::memcpy(&table, object, sizeof(table));
    if (table < kTablesBegin || table >= kTablesEnd) {
        // The host's compiler has two entries for a destructor; the second one deletes the object too.
        void* const* own;
        std::memcpy(&own, object, sizeof(own));
        return own[slot + 1];
    }
    for (const Entry& entry : kEntries) {
        if (entry.table == table && entry.slot == slot) {
            return entry.function;
        }
    }
    std::fprintf(stderr, "tt: no function for slot %d of the table 0x%08X; see src/platform/virtual_functions.cpp\n", slot, table);
    std::abort();
}

#endif
