/**
 * ph_contact_sort.cpp — lists of a group's contacts sorted by one of the two objects.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The templates are std::sort of the library that the game was built with; the
 * algorithm matters because it decides the order of contacts with equal keys.
 * The original has each of them twice, for the first and for the second object.
 */

#include "ph_contact_solver.hpp"

#include <string.h>

namespace rage {

namespace {

/** Ranges up to this size are left to the insertion sort. */
const int32_t kInsertionSize = 16;

/** The lists hold 32-bit addresses of phContact. */
template <int side> uint32_t Key(uint32_t contact) {
    return phGuestPtr<phContact>(contact)->m_pInst[side];
}

template <int side> void InsertBackwards(uint32_t* place, uint32_t contact) {
    while (Key<side>(contact) < Key<side>(place[-1])) {
        *place = place[-1];
        place--;
    }
    *place = contact;
}

template <int side> uint32_t* Median(uint32_t* a, uint32_t* b, uint32_t* c) {
    const uint32_t keyA = Key<side>(*a), keyB = Key<side>(*b), keyC = Key<side>(*c);
    if (keyA < keyB) {
        return keyB < keyC ? b : keyA < keyC ? c : a;
    }
    return keyA < keyC ? a : keyB < keyC ? c : b;
}

} // namespace

/**
 * phContactSort_SiftDown<0> @ 0x822D6C78 | size: 0x104
 * phContactSort_SiftDown<1> @ 0x822D6D80 | size: 0x104
 * Puts `value` into the heap at `hole`, whose children are heaps already.
 */
template <int side> void phContactSort_SiftDown(uint32_t* first, int32_t hole, int32_t count, uint32_t value) {
    const int32_t top = hole;
    int32_t child = 2 * (hole + 1);
    while (child < count) {
        if (Key<side>(first[child]) < Key<side>(first[child - 1])) {
            child--;
        }
        first[hole] = first[child];
        hole = child;
        child = 2 * (child + 1);
    }
    if (child == count) {
        first[hole] = first[child - 1];
        hole = child - 1;
    }

    int32_t parent = (hole - 1) / 2;
    while (hole > top && Key<side>(first[parent]) < Key<side>(value)) {
        first[hole] = first[parent];
        hole = parent;
        parent = (hole - 1) / 2;
    }
    first[hole] = value;
}

/**
 * phContactSort_Heap<0> @ 0x822D6A28 | size: 0x128
 * phContactSort_Heap<1> @ 0x822D6B50 | size: 0x128
 * Sorts the smallest entries of first..last into first..middle.
 */
template <int side> void phContactSort_Heap(uint32_t* first, uint32_t* middle, uint32_t* last) {
    const int32_t count = static_cast<int32_t>(middle - first);
    if (count >= 2) {
        for (int32_t i = (count - 2) / 2; i >= 0; i--) {
            phContactSort_SiftDown<side>(first, i, count, first[i]);
        }
    }
    for (uint32_t* entry = middle; entry < last; entry++) {
        const uint32_t value = *entry;
        if (Key<side>(value) < Key<side>(*first)) {
            *entry = *first;
            phContactSort_SiftDown<side>(first, 0, count, value);
        }
    }
    for (int32_t end = count - 1; end > 0; end--) {
        const uint32_t value = first[end];
        first[end] = *first;
        phContactSort_SiftDown<side>(first, 0, end, value);
    }
}

/**
 * phContactSort_Loop<0> @ 0x822D6308 | size: 0x1DC
 * phContactSort_Loop<1> @ 0x822D65C0 | size: 0x1DC
 * Quicksort that stops at small ranges and turns to the heap after `depth` levels.
 */
template <int side> void phContactSort_Loop(uint32_t* first, uint32_t* last, uint32_t* /*unused*/, int32_t depth) {
    while (last - first > kInsertionSize) {
        if (depth == 0) {
            phContactSort_Heap<side>(first, last, last);
            return;
        }
        depth--;
        const uint32_t pivot = Key<side>(*Median<side>(first, first + (last - first) / 2, last - 1));
        uint32_t* low = first;
        uint32_t* high = last;
        for (;;) {
            while (Key<side>(*low) < pivot) {
                low++;
            }
            do {
                high--;
            } while (pivot < Key<side>(*high));
            if (low >= high) {
                break;
            }
            const uint32_t swapped = *low;
            *low = *high;
            *high = swapped;
            low++;
        }
        phContactSort_Loop<side>(low, last, nullptr, depth);
        last = low;
    }
}

/**
 * phContactSort_Insertion<0> @ 0x822D6878 | size: 0xD4
 * phContactSort_Insertion<1> @ 0x822D6950 | size: 0xD4
 */
template <int side> void phContactSort_Insertion(uint32_t* first, uint32_t* last) {
    for (uint32_t* entry = first + 1; entry != last; entry++) {
        const uint32_t contact = *entry;
        if (Key<side>(contact) < Key<side>(*first)) {
            memmove(first + 1, first, (entry - first) * sizeof(*first));
            *first = contact;
        } else {
            InsertBackwards<side>(entry, contact);
        }
    }
}

/**
 * phContactSort_Finish<0> @ 0x822D64E8 | size: 0xD4
 * phContactSort_Finish<1> @ 0x822D67A0 | size: 0xD4
 * Finishes the work of phContactSort_Loop: no entry has to move far.
 */
template <int side> void phContactSort_Finish(uint32_t* first, uint32_t* last) {
    if (last - first <= kInsertionSize) {
        if (first != last) {
            phContactSort_Insertion<side>(first, last);
        }
        return;
    }
    phContactSort_Insertion<side>(first, first + kInsertionSize);
    for (uint32_t* entry = first + kInsertionSize; entry != last; entry++) {
        InsertBackwards<side>(entry, *entry);
    }
}

template void phContactSort_SiftDown<0>(uint32_t*, int32_t, int32_t, uint32_t);
template void phContactSort_SiftDown<1>(uint32_t*, int32_t, int32_t, uint32_t);
template void phContactSort_Heap<0>(uint32_t*, uint32_t*, uint32_t*);
template void phContactSort_Heap<1>(uint32_t*, uint32_t*, uint32_t*);
template void phContactSort_Loop<0>(uint32_t*, uint32_t*, uint32_t*, int32_t);
template void phContactSort_Loop<1>(uint32_t*, uint32_t*, uint32_t*, int32_t);
template void phContactSort_Insertion<0>(uint32_t*, uint32_t*);
template void phContactSort_Insertion<1>(uint32_t*, uint32_t*);
template void phContactSort_Finish<0>(uint32_t*, uint32_t*);
template void phContactSort_Finish<1>(uint32_t*, uint32_t*);

namespace {

template <int side> void Sort(uint32_t* first, uint32_t* last) {
    if (first == last) {
        return;
    }
    int32_t depth = 0;
    for (int32_t count = static_cast<int32_t>(last - first); count != 1; count >>= 1) {
        depth++;
    }
    phContactSort_Loop<side>(first, last, nullptr, depth * 2);
    phContactSort_Finish<side>(first, last);
}

} // namespace

/**
 * phContactGroups_SortContacts (phJoint3Dof_1908_2h) @ 0x822D1908 | size: 0x150
 * The part of the lists for this group starts at problem->m_firstContact.
 */
void phContactGroups_SortContacts(phContactGroups* contacts, phContact* first, int32_t count,
                                  phContactProblem* problem) {
    int32_t index = problem->m_firstContact;
    for (phContact* contact = first; contact != nullptr; contact = phGuestPtr<phContact>(contact->m_pNext)) {
        contacts->Sorted(0)[index] = AddressOf(contact);
        contacts->Sorted(1)[index] = AddressOf(contact);
        index++;
    }
    uint32_t* byFirst = contacts->Sorted(0) + problem->m_firstContact;
    Sort<0>(byFirst, byFirst + count);
    uint32_t* bySecond = contacts->Sorted(1) + problem->m_firstContact;
    Sort<1>(bySecond, bySecond + count);
}

} // namespace rage
