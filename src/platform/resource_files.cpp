/**
 * resource_files.cpp — what the host does with resource files (.xeck)
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A resource file is a piece of the memory of the console: big-endian, with pointers of
 * 4 bytes. NONE OF THEM CAN BE USED YET, so there is no level, character, paddle or Flash movie. For a movie there may be
 * a stand-in that tools/host/make_placeholder_files.py has written: a movie with one frame that shows nothing. The
 * screens then run, but nothing answers what they ask their movie. Behind the header the file has names, one in each
 * line: of these variables the frame makes empty arrays, because the game fills them without a check.
 */

#include "platform/resource_files.hpp"

#include <cstring>

#include "platform/host_address.h"
#include "platform/host_log.h"
#include "rage/fiStreamBuf.h"
#include "rage/swf_definitions.hpp"

namespace {

constexpr int kMaxNames = 0x1000;       // bytes
constexpr int kMaxActions = 0x20000;
constexpr int kArrayLength = 0x58;      // as many as a script can give at once
constexpr int kOuterLength = 24;
constexpr int kInnerLength = 40;

/** The image of a movie and all that it points to. */
struct EmptyMovie {
    pgResourceHeader m_header;
    alignas(16) uint8_t m_file[sizeof(rage::swfFILE)];
    rage::swfOBJECT* m_pObjects[1];
    rage::swfEXPORTMAP::Entry* m_pBuckets[1];
    alignas(8) uint8_t m_frame[sizeof(rage::swfFRAME)];
    alignas(8) uint8_t m_command[sizeof(rage::swfCMD_DoAction)];
    uint8_t m_actions[kMaxActions];
};

uint8_t* WritePush(uint8_t* out, const char* text, size_t length) {
    const size_t size = length + 2;     // type and end
    *out++ = 0x96;
    *out++ = static_cast<uint8_t>(size);
    *out++ = static_cast<uint8_t>(size >> 8);
    *out++ = 0;                         // a string
    std::memcpy(out, text, length);
    out += length;
    *out++ = '\0';
    return out;
}

uint8_t* WriteInteger(uint8_t* out, int value) {
    *out++ = 0x96;
    *out++ = 5;
    *out++ = 0;
    *out++ = 7;                         // an integer
    for (int shift = 0; shift < 32; shift += 8) {
        *out++ = static_cast<uint8_t>(value >> shift);
    }
    return out;
}

uint8_t* WriteNewArray(uint8_t* out, int length) {
    out = WriteInteger(out, length);
    out = WritePush(out, "Array", 5);
    *out++ = 0x40;                      // NewObject
    return out;
}

uint8_t* WriteZeros(uint8_t* out, int count) {
    for (int i = 0; i < count; ++i) {
        out = WriteInteger(out, 0);
    }
    return out;
}

/**
 * Writes the actions `_global.name = new Array(0, 0, ...);` for each line, and `stop();`, as a Flash file has them. A
 * name with [] behind it gets an array of arrays. How long the arrays of the real movies are is not known: the game
 * reads and writes elements without a check, so these are long enough for all that it uses.
 */
void WriteActions(uint8_t* out, const char* names) {
    enum : uint8_t { kStop = 0x07, kGetVariable = 0x1C, kSetMember = 0x4F };
    while (*names != '\0') {
        const char* const pEnd = std::strchr(names, '\n');
        const size_t length = pEnd != nullptr ? pEnd - names : std::strlen(names);
        if (length != 0) {
            const bool isNested = length > 2 && names[length - 1] == ']';
            out = WritePush(out, "_global", 7);
            *out++ = kGetVariable;
            out = WritePush(out, names, isNested ? length - 2 : length);
            if (isNested) {
                for (int i = 0; i < kOuterLength; ++i) {
                    out = WriteNewArray(WriteZeros(out, kInnerLength), kInnerLength);
                }
                out = WriteNewArray(out, kOuterLength);
            } else {
                out = WriteNewArray(WriteZeros(out, kArrayLength), kArrayLength);
            }
            *out++ = kSetMember;
        }
        names += length + (pEnd != nullptr ? 1 : 0);
    }
    *out++ = kStop;
    *out = 0;
}

}  // namespace

bool hostResource_IsStandIn(const pgResourceHeader& header) {
    constexpr uint32_t kText = 0x54542D48;      // "TT-H", see ReadHeader
    constexpr uint32_t kText2 = 0x4F53542D;     // "OST-"
    return header.m_magic == kText && header.m_version == kText2;
}

void hostResource_Refuse() {
    HOST_NOT_IMPLEMENTED("resource files, they have the memory layout of the console");
}

void* hostResource_CreateEmptyMovie(fiStreamBuf* stream, uint32_t* base, uint32_t* size) {
    HOST_NOT_IMPLEMENTED("Flash movies from resource files; empty ones are used");
    static_assert(offsetof(EmptyMovie, m_file) == sizeof(pgResourceHeader), "rage_FreeResourceMemory needs this");

    auto* const pMovie = static_cast<EmptyMovie*>(rage_AllocateResourceMemory(sizeof(EmptyMovie)));
    std::memset(static_cast<void*>(pMovie), 0, sizeof(*pMovie));
    auto* const pFile = reinterpret_cast<rage::swfFILE*>(pMovie->m_file);
    pFile->m_type = rage::swfOBJECT::kFile;
    pFile->m_frameCount = 1;
    pFile->m_pFrames = reinterpret_cast<rage::swfFRAME*>(pMovie->m_frame);
    auto* const pCommand = reinterpret_cast<rage::swfCMD_DoAction*>(pMovie->m_command);
    pCommand->m_type = rage::swfCMD::kDoAction;
    pCommand->m_pActions = reinterpret_cast<rage::swfACTIONS*>(pMovie->m_actions);
    pFile->m_pFrames->m_pCommands = pCommand;
    static char names[kMaxNames];
    const int length = fiStreamBuf_Read(stream, names, sizeof(names) - 1);
    names[length > 0 ? length : 0] = '\0';
    pCommand->m_pActions->m_referenceCount = 1;
    WriteActions(pCommand->m_pActions->m_code, names);
    pFile->m_ppObjects = pMovie->m_pObjects;
    pFile->m_objectCount = 1;
    pFile->m_width = 1280.0f;
    pFile->m_height = 720.0f;
    pFile->m_frameRateFixed = 60 << 8;          // the game relies on it that the first step of 1/60 s runs a frame
    pFile->m_exports.m_ppBuckets = pMovie->m_pBuckets;
    pFile->m_exports.m_bucketCount = 1;

    // The pointers are right already, so the base is the address itself.
    *base = HostAddress(pFile);
    *size = sizeof(EmptyMovie) - sizeof(pgResourceHeader);
    return pFile;
}
