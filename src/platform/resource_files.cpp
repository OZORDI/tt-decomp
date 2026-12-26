/**
 * resource_files.cpp — what the host does with resource files (.xeck)
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A resource file is a piece of the memory of the console: big-endian, with pointers of
 * 4 bytes. NONE OF THEM CAN BE USED YET, so there is no level, character, paddle or Flash movie; stand_in_objects.cpp has
 * stand-ins for levels. For a movie there may be a stand-in that tools/host/make_placeholder_files.py has written: a movie with one frame that shows nothing. The
 * screens then run, but nothing answers what they ask their movie. Behind the header the file has names, one in each
 * line: of these variables the frame makes empty arrays, because the game fills them without a check. A line `name=number` sets a
 * variable in a second frame: the game clears its commands before.
 */

#include "platform/resource_files.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <set>
#include <string>

#include "game/data/gd_level_data.hpp"
#include "platform/host_address.h"
#include "platform/host_files.h"
#include "platform/host_log.h"
#include "rage/fiStreamBuf.h"
#include "rage/swf_definitions.hpp"

namespace {

constexpr int kMaxNames = 0x1000;       // bytes
constexpr int kMaxActions = 0x20000;
constexpr int kMaxLateActions = 0x400;
constexpr int kArrayLength = 0x58;      // as many as a script can give at once
constexpr int kOuterLength = 24;
constexpr int kInnerLength = 40;

/** The image of a movie and all that it points to. */
struct EmptyMovie {
    pgResourceHeader m_header;
    alignas(16) uint8_t m_file[sizeof(rage::swfFILE)];
    rage::swfOBJECT* m_pObjects[1];
    rage::swfEXPORTMAP::Entry* m_pBuckets[1];
    alignas(8) uint8_t m_frames[2][sizeof(rage::swfFRAME)];
    alignas(8) uint8_t m_commands[2][sizeof(rage::swfCMD_DoAction)];
    alignas(8) uint8_t m_actions[kMaxActions];
    alignas(8) uint8_t m_lateActions[kMaxLateActions];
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
 * Writes the actions `_global.name = new Array(0, 0, ...);` for each line, and `stop();` if wanted, as a Flash file has
 * them. The lines with a number are for WriteLateActions. A
 * name with [] behind it gets an array of arrays. How long the arrays of the real movies are is not known: the game
 * reads and writes elements without a check, so these are long enough for all that it uses.
 */
void WriteActions(uint8_t* out, const char* names, bool stops) {
    enum : uint8_t { kStop = 0x07, kGetVariable = 0x1C, kSetMember = 0x4F };
    while (*names != '\0') {
        const char* const pEnd = std::strchr(names, '\n');
        const size_t length = pEnd != nullptr ? pEnd - names : std::strlen(names);
        const bool isNumber = std::memchr(names, '=', length) != nullptr;
        if (length != 0 && !isNumber) {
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
    if (stops) {
        *out++ = kStop;
    }
    *out = 0;
}

/** Writes `_global.name = number;` for each line `name=number`, and `stop();`. False if there is no such line. */
bool WriteLateActions(uint8_t* out, const char* names) {
    enum : uint8_t { kStop = 0x07, kGetVariable = 0x1C, kSetMember = 0x4F };
    bool isUsed = false;
    for (const char* pLine = names; *pLine != '\0';) {
        const size_t length = std::strcspn(pLine, "\n");
        const char* const pValue = static_cast<const char*>(std::memchr(pLine, '=', length));
        if (pValue != nullptr) {
            out = WritePush(out, "_global", 7);
            *out++ = kGetVariable;
            out = WritePush(out, pLine, pValue - pLine);
            out = WriteInteger(out, std::atoi(pValue + 1));
            *out++ = kSetMember;
            isUsed = true;
        }
        pLine += length + (pLine[length] != '\0' ? 1 : 0);
    }
    *out++ = kStop;
    *out = 0;
    return isUsed;
}

bool IsStandIn(const pgResourceHeader& header) {
    constexpr uint32_t kText = 0x54542D48;      // "TT-H", see ReadHeader
    constexpr uint32_t kText2 = 0x4F53542D;     // "OST-"
    return header.m_magic == kText && header.m_version == kText2;
}

/**
 * A file of the console: its pointers count from an address that the console gives to resources. One that
 * tools/assets/convert.py has written for the host has the same header with a mark in a word that the game does not read.
 */
bool IsForConsole(const pgResourceHeader& header) {
    constexpr uint32_t kMagic = 0x63737272;     // "csrr"
    return header.m_magic == kMagic && header.m_base >= 0x80000000u && std::memcmp(header.m_reservedAfterSize, "TTCV", 4) != 0;
}

/** The image of a movie that shows nothing. */
void* CreateEmptyMovie(fiStream* stream, uint32_t* base, uint32_t* size) {
    HOST_NOT_IMPLEMENTED("Flash movies from resource files; empty ones are used");
    static_assert(offsetof(EmptyMovie, m_file) == sizeof(pgResourceHeader), "rage_FreeResourceMemory needs this");

    auto* const pMovie = static_cast<EmptyMovie*>(rage_AllocateResourceMemory(sizeof(EmptyMovie)));
    std::memset(static_cast<void*>(pMovie), 0, sizeof(*pMovie));
    auto* const pFile = reinterpret_cast<rage::swfFILE*>(pMovie->m_file);
    pFile->m_type = rage::swfOBJECT::kFile;
    pFile->m_pFrames = reinterpret_cast<rage::swfFRAME*>(pMovie->m_frames);
    uint8_t* const actions[] = {pMovie->m_actions, pMovie->m_lateActions};
    for (int i = 0; i < 2; ++i) {
        auto* const pCommand = reinterpret_cast<rage::swfCMD_DoAction*>(pMovie->m_commands[i]);
        pCommand->m_type = rage::swfCMD::kDoAction;
        pCommand->m_pActions = reinterpret_cast<rage::swfACTIONS*>(actions[i]);
        pCommand->m_pActions->m_referenceCount = 1;
        pFile->m_pFrames[i].m_pCommands = pCommand;
    }
    static char names[kMaxNames];
    const int length = fiStream_Read(stream, names, sizeof(names) - 1);
    names[length > 0 ? length : 0] = '\0';
    const bool hasLateActions = WriteLateActions(reinterpret_cast<rage::swfACTIONS*>(actions[1])->m_code, names);
    WriteActions(reinterpret_cast<rage::swfACTIONS*>(actions[0])->m_code, names, !hasLateActions);
    pFile->m_frameCount = hasLateActions ? 2 : 1;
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

}  // namespace

bool hostResource_Load(fiStream* stream, const pgResourceHeader& header, uint32_t* base, uint32_t* size, void** ppImage) {
    *ppImage = nullptr;
    if (IsStandIn(header)) {
        *ppImage = CreateEmptyMovie(stream, base, size);
    } else if (IsForConsole(header)) {
        HOST_NOT_IMPLEMENTED("resource files of the console: big-endian, with pointers of 32 bits");
    } else {
        return false;
    }
    fiStream_Close(stream);
    return true;
}

bool hostResource_Reload(fiStream* stream, const pgResourceHeader& header) {
    if (!IsForConsole(header)) {
        return false;
    }
    HOST_NOT_IMPLEMENTED("resource files of the console: big-endian, with pointers of 32 bits");
    fiStream_Close(stream);
    return true;
}

/**
 * Five levels, un_austria for example, have no bystanders and no file for them. The original asks for it all the same and goes on
 * without (0x8237E9F0). In the list of levels "HasAmbientTuning" is off for them.
 */
static bool HasNoBystanders(const char* name) {
    constexpr char kFolder[] = "resource/ambients/";
    const char* const pFolder = std::strstr(name, kFolder);
    if (pFolder == nullptr || g_pLevelDataManager == nullptr) {
        return false;
    }
    for (int32_t i = 0; i < g_pLevelDataManager->m_levelCount; ++i) {
        const gdLevelData& level = *g_pLevelDataManager->GetLevel(i);
        if (std::strcmp(level.m_pLevelName, pFolder + sizeof(kFolder) - 1) == 0) {
            return !level.m_bHasAmbientTuning;
        }
    }
    return false;
}

void hostResource_ReportMissing(const char* name) {
    if (!hostFiles_HasArchives() || HasNoBystanders(name)) {
        return;    // the stand-in files do not have everything
    }
    std::fprintf(stderr, "[host] the resource file %s is missing: it has not been converted, or its kind is not known yet. Run in the "
                         "folder of the project: python3 -m tools.assets.convert\n", name);
    std::_Exit(2);
}

void hostResource_ReportNotStreamed(const char* name) {
    static std::mutex lock;
    static std::set<std::string> reported;
    const std::lock_guard<std::mutex> guard(lock);
    // The original does not look whether the file of a character was read: it would use the empty memory.
    if (std::strstr(name, "resource/char") != nullptr) {
        hostResource_ReportMissing(name);
    }
    if (hostFiles_HasArchives() && reported.insert(name).second) {
        std::fprintf(stderr, "[host] the resource file %s cannot be opened, so what is in it will not appear: it has not been converted. "
                             "Run in the folder of the project: python3 -m tools.assets.convert\n", name);
    }
}
