/**
 * disc_image.cpp — the files in an image of an Xbox 360 disc
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Ported from xdvdfs-core, see the header: blockdev/offset.rs (where the partition begins),
 * layout/volume.rs, layout/disk_node.rs and read/dirent_table.rs. The folders of XDVDFS are trees: each entry names the
 * places of its two neighbours in units of 4 bytes, its first sector, its size, its attributes and its name.
 */
#include "installer/disc_image.hpp"

#include <cstring>
#include <set>

namespace installer {

namespace {

constexpr uint64_t kSector = 2048;
constexpr uint64_t kVolumeSector = 32;
constexpr char kMagic[] = "MICROSOFT*XBOX*MEDIA";
constexpr size_t kMagicSize = sizeof(kMagic) - 1;
constexpr uint64_t kPartitions[] = {
    0,              // an image of the game partition alone
    405798912,      // XGD1, the first Xbox
    265879552,      // XGD2, the usual disc of the Xbox 360
    34078720,       // XGD3, its later discs
};
constexpr uint8_t kIsFolder = 1 << 4;
constexpr size_t kEntrySize = 14;
constexpr size_t kLargestFolder = 16 << 20;
constexpr int kDeepest = 32;

struct Volume {
    uint64_t m_start;
    uint32_t m_rootSector;
    uint32_t m_rootSize;
};

bool FindVolume(const ByteSource& image, Volume& volume) {
    for (const uint64_t start : kPartitions) {
        const uint64_t place = start + kVolumeSector * kSector;
        uint8_t head[kSector];
        if (place + kSector > image.Size()) {
            continue;
        }
        image.Read(place, head, sizeof(head));
        if (std::memcmp(head, kMagic, kMagicSize) == 0 && std::memcmp(head + kSector - kMagicSize, kMagic, kMagicSize) == 0) {
            volume = {start, ReadLittle32(head + 20), ReadLittle32(head + 24)};
            return true;
        }
    }
    return false;
}

void ListFolder(const ByteSource& image, uint64_t start, uint32_t sector, uint32_t size, const std::string& prefix, int depth,
                std::vector<DiscFile>& files) {
    if (size == 0) {
        return;
    }
    if (depth > kDeepest || size > kLargestFolder) {
        throw Error("the folders of the disc image are damaged");
    }
    const Buffer table = image.ReadPart(start + sector * kSector, size);
    std::vector<size_t> waiting = {0};
    std::set<size_t> seen;
    while (!waiting.empty()) {
        const size_t at = waiting.back();
        waiting.pop_back();
        if (at + kEntrySize > size || !seen.insert(at).second) {
            throw Error("the folders of the disc image are damaged");
        }
        const uint8_t* const p = table.Data() + at;
        const uint16_t left = ReadLittle16(p);
        const uint16_t right = ReadLittle16(p + 2);
        const size_t length = p[13];
        if (left == 0xFFFF || length == 0) {
            continue;       // filled space
        }
        if (at + kEntrySize + length > size) {
            throw Error("the folders of the disc image are damaged");
        }
        const std::string name(reinterpret_cast<const char*>(p) + kEntrySize, length);
        if (name == "." || name == ".." || name.find('/') != std::string::npos || name.find('\0') != std::string::npos) {
            throw Error("a file in the disc image has a name that is not allowed");
        }
        for (const uint16_t next : {right, left}) {
            if (next != 0 && next != 0xFFFF) {
                waiting.push_back(size_t{next} * 4);
            }
        }
        const uint32_t first = ReadLittle32(p + 4);
        const uint32_t bytes = ReadLittle32(p + 8);
        if ((p[12] & kIsFolder) != 0) {
            ListFolder(image, start, first, bytes, prefix + name + "/", depth + 1, files);
        } else {
            files.push_back({prefix + name, start + first * kSector, bytes});
        }
    }
}

}  // namespace

bool IsDiscImage(const ByteSource& image) {
    Volume volume;
    return FindVolume(image, volume);
}

std::vector<DiscFile> ListDiscImage(const ByteSource& image) {
    Volume volume;
    if (!FindVolume(image, volume)) {
        throw Error("this is not an image of an Xbox 360 disc");
    }
    std::vector<DiscFile> files;
    ListFolder(image, volume.m_start, volume.m_rootSector, volume.m_rootSize, "", 0, files);
    return files;
}

}  // namespace installer
