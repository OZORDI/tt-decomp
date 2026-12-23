/**
 * resource_files.cpp — what the host does with resource files (.xeck)
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A resource file is a piece of the memory of the console: big-endian, with pointers of
 * 4 bytes. NONE OF THEM CAN BE USED YET, so there is no level, character, paddle or Flash movie. For a movie there may be
 * a stand-in that tools/host/make_placeholder_files.py has written: a movie with one empty frame. The screens then run,
 * but have nothing to show, and nothing answers what they ask their movie.
 */

#include "platform/resource_files.hpp"

#include <cstring>

#include "platform/host_address.h"
#include "platform/host_log.h"
#include "rage/swf_definitions.hpp"

namespace {

/** The image of a movie and all that it points to. */
struct EmptyMovie {
    pgResourceHeader m_header;
    alignas(16) uint8_t m_file[sizeof(rage::swfFILE)];
    rage::swfOBJECT* m_pObjects[1];
    rage::swfEXPORTMAP::Entry* m_pBuckets[1];
    alignas(8) uint8_t m_frame[sizeof(rage::swfFRAME)];
};

}  // namespace

bool hostResource_IsStandIn(const pgResourceHeader& header) {
    constexpr uint32_t kText = 0x54542D48;      // "TT-H", see ReadHeader
    constexpr uint32_t kText2 = 0x4F53542D;     // "OST-"
    return header.m_magic == kText && header.m_version == kText2;
}

void hostResource_Refuse() {
    HOST_NOT_IMPLEMENTED("resource files, they have the memory layout of the console");
}

void* hostResource_CreateEmptyMovie(uint32_t* base, uint32_t* size) {
    HOST_NOT_IMPLEMENTED("Flash movies from resource files; empty ones are used");
    static_assert(offsetof(EmptyMovie, m_file) == sizeof(pgResourceHeader), "rage_FreeResourceMemory needs this");

    auto* const pMovie = static_cast<EmptyMovie*>(rage_AllocateResourceMemory(sizeof(EmptyMovie)));
    std::memset(static_cast<void*>(pMovie), 0, sizeof(*pMovie));
    auto* const pFile = reinterpret_cast<rage::swfFILE*>(pMovie->m_file);
    pFile->m_type = rage::swfOBJECT::kFile;
    pFile->m_frameCount = 1;
    pFile->m_pFrames = reinterpret_cast<rage::swfFRAME*>(pMovie->m_frame);
    pFile->m_ppObjects = pMovie->m_pObjects;
    pFile->m_objectCount = 1;
    pFile->m_width = 1280.0f;
    pFile->m_height = 720.0f;
    pFile->m_frameRateFixed = 30 << 8;
    pFile->m_exports.m_ppBuckets = pMovie->m_pBuckets;
    pFile->m_exports.m_bucketCount = 1;

    // The pointers are right already, so the base is the address itself.
    *base = HostAddress(pFile);
    *size = sizeof(EmptyMovie) - sizeof(pgResourceHeader);
    return pFile;
}
