/**
 * resource_writer.hpp — turns a resource file into the image of the same objects on the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The same as tools/assets/image.py.
 */
#pragma once

#include <vector>

#include "installer/byte_source.hpp"

namespace installer {

struct FilePiece {
    uint64_t m_offset;      // in the file; what lies between two pieces is zero
    Buffer   m_data;
};

struct ConvertedFile {
    std::vector<FilePiece> m_pieces;
    uint64_t               m_size = 0;
    std::vector<int32_t>   m_classes;       // those that have an object in the file, by number
};

/** `rootClass` is from FindRootClass. Throws if there is anything in the file that the rules do not explain. */
ConvertedFile ConvertResource(const Buffer& data, int rootClass);

}  // namespace installer
