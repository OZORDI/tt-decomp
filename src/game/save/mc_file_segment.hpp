/**
 * mc_file_segment.hpp — base class of what is kept in the saved game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/data/dat_base.hpp"

namespace rage {
class parStructure;
class parRTStructure;
}

/**
 * mcFileSegment  [vtable @ 0x8203CE14]
 *
 * A manager that is saved keeps the state of each profile twice: in the form
 * the game works with and as an object that rage::par can read and write.
 */
class mcFileSegment : public rage::datBase {
public:
    ~mcFileSegment() override {}                            // [0]
    virtual void StoreProfile(int controller) { (void)controller; }     // [1]  working state to saved form
    virtual void RestoreProfile(int controller) { (void)controller; }   // [2]  saved form to working state
    /** Adds the saved form to a list of things to read or write. The result is always 0. */
    virtual int AddProfileTo(rage::parRTStructure* list, int controller) {     // [3]
        (void)list;
        (void)controller;
        return 0;
    }
};
