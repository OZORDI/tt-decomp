/**
 * disc_image.hpp — the files in an image of an Xbox 360 disc
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A port of the reading half of xdvdfs-core (https://github.com/antangelo/xdvdfs, revision
 * 63296255; MIT license, see LICENSES/xdvdfs-MIT.txt) to C++.
 */
#pragma once

#include <string>
#include <vector>

#include "installer/byte_source.hpp"

namespace installer {

struct DiscFile {
    std::string m_path;     // with '/', as on the disc
    uint64_t    m_offset;   // in the image
    uint64_t    m_size;
};

/** True if there is a game partition where one of the kinds of images has it. Never throws for the content. */
bool IsDiscImage(const ByteSource& image);
/** All files. Throws if there is no game partition or its folders are damaged. */
std::vector<DiscFile> ListDiscImage(const ByteSource& image);

}  // namespace installer
