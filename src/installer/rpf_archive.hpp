/**
 * rpf_archive.hpp — the archives of the game (RPF0)
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game, which reads them with fiPackfile. The same as tools/assets/rpf.py, where the format is
 * described.
 */
#pragma once

#include <string>
#include <vector>

#include "installer/byte_source.hpp"

namespace installer {

class RpfArchive {
public:
    static constexpr uint32_t kHeaderSize = 0x800;

    struct Entry {
        std::string m_name;
        uint32_t    m_word;             // place of the name, and the mark of a folder
        bool        m_isFolder;
        uint32_t    m_offset;           // of a folder: the number of its first entry
        uint32_t    m_storedSize;       // of a folder: how many there are
        uint32_t    m_size;
    };

    /** Throws if it is not an archive or its index is damaged. `name` is for messages. */
    RpfArchive(SourcePtr source, std::string name);

    /** Entry 0 is the top folder. */
    const std::vector<Entry>& Entries() const { return m_entries; }
    /** The texts behind the index, which the entries name. */
    const std::string& Names() const { return m_names; }
    const std::string& Name() const { return m_name; }

    /** The bytes of a file as they are stored. */
    SourcePtr OpenStored(const Entry& entry) const;
    /** The bytes of a file, unpacked if they are packed. */
    Buffer Read(const Entry& entry) const;
    /** An archive in this one: a part of it if it is not packed, so that it takes no memory. */
    SourcePtr OpenArchive(const Entry& entry) const;

private:
    SourcePtr m_source;
    std::string m_name;
    std::vector<Entry> m_entries;
    std::string m_names;
};

/** Raw deflate, as in the archives. Throws if the result does not have the size. */
Buffer Unpack(const Buffer& packed, size_t size);

}  // namespace installer
