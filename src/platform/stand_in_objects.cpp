/**
 * stand_in_objects.cpp — stand-ins for some resource files (.xeck)
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. tools/host/make_placeholder_files.py writes, in the place of such a file, one line that
 * names what it stands for. When the game opens it, this file makes the image of the smallest object that the game
 * accepts, with the memory layout of this program, and gives the game a file with that image. So the game reads and places
 * it like any other one. NOTHING OF IT IS DATA OF THE GAME: a level has no parts and shows nothing, a portrait has no
 * pictures.
 *
 * A real resource file is refused: it has the memory layout of the console, and nothing converts it yet.
 */

#include "platform/stand_in_objects.h"

#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <vector>

#include "game/level/lvl_level.hpp"
#include "game/misc/asset_versions.hpp"
#include "platform/host_log.h"
#include "rage/endian.hpp"
#include "rage/resource_memory.hpp"
#include "ui/portraits.hpp"

namespace {

constexpr char     kMarker[]     = "TT-HOST-OBJECT ";
constexpr uint32_t kMagic        = 0x63737272;      // "csrr"
constexpr uint32_t kFileBase     = 0x50000000;      // any address: the game turns pointers of the file into real ones
constexpr int32_t  kFirstVersion = 0x90;            // see lvl_level_mgr.cpp

/** A header and an object whose members are all 0. The constructor for objects in a file sets the table of functions. */
std::vector<uint8_t> MakeImage(size_t objectSize, int32_t version) {
    std::vector<uint8_t> image(sizeof(pgResourceHeader) + objectSize);
    pgResourceHeader header = {};
    header.m_magic   = SwapBigEndian(kMagic);
    header.m_version = SwapBigEndian(static_cast<uint32_t>(version));
    header.m_base    = SwapBigEndian(kFileBase);
    header.m_size    = SwapBigEndian(static_cast<uint32_t>(image.size()));
    std::memcpy(image.data(), &header, sizeof(header));
    return image;
}

/** An object in an image, by its distance to the end of the header. */
template <typename T>
T& ObjectAt(std::vector<uint8_t>& image, size_t offset) {
    return *reinterpret_cast<T*>(image.data() + sizeof(pgResourceHeader) + offset);
}

/** A pointer as it is in a file: the address that the object had in the memory where the file was made. */
template <typename T>
T* FilePointer(size_t offset) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(kFileBase + sizeof(pgResourceHeader) + offset));
}

/** Empty for an unknown name. */
std::vector<uint8_t> MakeObject(const char* name) {
    if (std::strcmp(name, "level") == 0) {
        HOST_NOT_IMPLEMENTED("levels from resource files; empty ones are used");
        return MakeImage(sizeof(lvlLevel), g_levelVersion + kFirstVersion);
    }
    if (std::strcmp(name, "portrait") == 0) {
        HOST_NOT_IMPLEMENTED("portraits from resource files; there are no pictures in them");
        std::vector<uint8_t> image = MakeImage(sizeof(PortraitResource) + sizeof(PortraitTextures), 0);
        ObjectAt<PortraitResource>(image, 0).m_pPortraits[0] = FilePointer<PortraitTextures>(sizeof(PortraitResource));
        return image;
    }
    std::fprintf(stderr, "[host] unknown stand-in object \"%s\"\n", name);
    return {};
}

int MakeFile(const std::vector<uint8_t>& image) {
    std::FILE* const file = std::tmpfile();
    if (file == nullptr) {
        return -1;
    }
    int descriptor = -1;
    if (std::fwrite(image.data(), 1, image.size(), file) == image.size() && std::fflush(file) == 0) {
        descriptor = dup(fileno(file));
    }
    std::fclose(file);
    if (descriptor >= 0) {
        lseek(descriptor, 0, SEEK_SET);
    }
    return descriptor;
}

}  // namespace

int hostStandIn_Open(int descriptor) {
    char text[64] = {};
    if (pread(descriptor, text, sizeof(text) - 1, 0) < static_cast<ssize_t>(sizeof(uint32_t))) {
        return descriptor;
    }
    uint32_t magic;
    std::memcpy(&magic, text, sizeof(magic));
    int result = descriptor;
    if (SwapBigEndian(magic) == kMagic) {
        HOST_NOT_IMPLEMENTED("resource files, they have the memory layout of the console");
        result = -1;
    } else if (std::strncmp(text, kMarker, sizeof(kMarker) - 1) == 0) {
        char* const name = text + sizeof(kMarker) - 1;
        name[std::strcspn(name, "\n")] = '\0';
        const std::vector<uint8_t> image = MakeObject(name);
        result = image.empty() ? -1 : MakeFile(image);
    }
    if (result != descriptor) {
        close(descriptor);
    }
    return result;
}
