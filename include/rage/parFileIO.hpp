/**
 * parFileIO.hpp — base of the classes that keep their values in a text file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/data/dat_base.hpp"
#include "rage/data/resource_map.hpp"

namespace rage {

/**
 * rage::parFileIO — vtable @ 0x82037450
 *
 * A derived class adds its fields to a datParser and names the folder and the type of its
 * file. camBaseCS, camViewCS, pongHairData and rage::audControlGroup are some of them.
 */
class parFileIO : public rage::datBase {
public:
    parFileIO() = default;
    /** For an object that was loaded as a resource. Always inlined. */
    explicit parFileIO(const ResourceMap& map) : m_pFileName(m_pFileName) { Relocate(m_pFileName, map); }
    ~parFileIO() override;                      // [0] @ 0x821775E0, body @ 0x82177630

    virtual bool Save();                        // [1] @ 0x82177688
    virtual bool Load();                        // [2] @ 0x82177760, false if there is no file
    /** pParser is a datParser. */
    virtual void RegisterFields(void* /*pParser*/) {}   // [3] empty
    virtual void PostLoad() {}                  // [4] empty; called even if there was no file
    virtual void PreSave() {}                   // [5] empty
    virtual const char* GetDirectory() const;   // [6] @ 0x82177830
    virtual const char* GetFileType() const;    // [7] @ 0x82177840, also the extension of the file

    char* m_pFileName = nullptr;                // +0x04  owned; null means "default"

private:
    const char* GetFileName() const { return m_pFileName != nullptr ? m_pFileName : "default"; }
};

} // namespace rage
