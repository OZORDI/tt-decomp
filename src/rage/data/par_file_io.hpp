/**
 * par_file_io.hpp — base class of objects that keep their values in a file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/data/resource_map.hpp"

/** parFileIO  [vtable @ 0x82037450] — the file is <GetDirectory()>/<m_pFileName>.<GetFileType()>. */
class parFileIO {
public:
    parFileIO() = default;
    /** For an object that was loaded as a resource. Always inlined. */
    explicit parFileIO(const rage::ResourceMap& map) : m_pFileName(m_pFileName) { rage::Relocate(m_pFileName, map); }
    virtual ~parFileIO() = default;                                     // [0] @ 0x821775E0
    virtual bool Save();                                                // [1] @ 0x82177688  TODO: not decompiled
    virtual bool Load();                                                // [2] @ 0x82177760  TODO: not decompiled
    virtual void RegisterFields(void* /*pParser*/) {}                   // [3] names the values that are in the file
    virtual void PostLoad() {}                                          // [4]
    virtual void PreSave() {}                                           // [5]
    virtual const char* GetDirectory() const { return "tune"; }         // [6] @ 0x82177830
    virtual const char* GetFileType() const { return "parFileIO"; }     // [7] @ 0x82177840

    char* m_pFileName = nullptr;  // +0x04  null for "default"
};
