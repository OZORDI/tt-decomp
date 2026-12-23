/**
 * par_manager.hpp — the file types and the structures that the parser knows
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/at_map.hpp"
#include "rage/functor.hpp"
#include "rage/par_structure.hpp"

struct fiStreamBuf;

namespace rage {

class parStreamIn;
class parStreamOut;

/** 0x18 bytes */
class parManager {
public:
    enum FileType : int32_t {
        TYPE_XML = 1,
        TYPE_RBF = 2,
    };

    /** How to read a type of file. */
    struct Input {
        Functor<bool(uint32_t magic)> m_recognize;                              // +0x00  the first four bytes of a file
        Functor<parStreamIn*(fiStreamBuf* stream)> m_createStream;              // +0x10
        Functor<parTree*(fiStreamBuf* stream, uint32_t magic)> m_load;          // +0x20
        const char* m_extension;                                                // +0x30
    };

    struct Output {
        Functor<parStreamOut*(fiStreamBuf* stream)> m_createStream;             // +0x00
        Functor<bool(fiStreamBuf* stream, const parTree* tree)> m_save;         // +0x10
        const char* m_extension;                                                // +0x20
    };

    /** Adds XML and RBF. */
    void RegisterFileTypes();                                       // @ 0x8234B618
    /** Forgets everything and deletes the structures. */
    void Shutdown();                                                // @ 0x8234B510

    parTree* LoadTree(fiStreamBuf* stream);                         // @ 0x8234B968
    bool SaveTree(fiStreamBuf* stream, const parTree* tree, FileType type);     // @ 0x8234BA20

    /** A leading "__" is not part of the name. Null if there is none. */
    parStructure* FindStructure(const char* name) const;            // @ 0x8234BBC0
    /** Finds the structure by the name of the root, and loads a new instance of it. */
    bool LoadObject(fiStreamBuf* stream, void** object);            // @ 0x82123F18
    /** Loads a file into an instance of null. False if it does not exist. */
    bool LoadStructure(const char* name, const char* extension, parStructure* structure);   // @ 0x8221ED38

    // The copies of the functions of atMap: Clear, Insert, Rehash
    atMap<int32_t, Input> m_inputs;                     // +0x00  0x8234BC30, 0x8234BD18, 0x8234C320
    atMap<int32_t, Output> m_outputs;                   // +0x08  0x8234BE88, 0x8234BF70, 0x8234C440
    /** The structures are found through the variables that they are in, which Shutdown sets to null. */
    atMap<const char*, parStructure**> m_structures;    // +0x10  Iterator::Next is 0x8234C2B8

private:
    void FindFileType(fiStreamBuf* stream, int32_t& type, uint32_t& magic);     // @ 0x8234BA90
};

} // namespace rage

extern rage::parManager* g_parManager;      // @ 0x8271A374
