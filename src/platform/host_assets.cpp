/**
 * host_assets.cpp - reads the archives that the installer or tools/assets/convert.py has written
 * Rockstar Presents Table Tennis
 *
 * An archive is a list of pieces of one large file, see tools/assets/store.py for the format. An archive that the player has
 * changed is in the folder "mods" beside it (src/installer/mods.hpp), with pieces of the game's file and of its own. It is refused if another version of the converter has written it or if a
 * class in it has another layout than in this program: the build puts the digests of the layouts into
 * resource_layouts.inc. The same folder serves macOS and iOS; the converter checks that their layouts are equal. The other
 * systems have folders of their own, made by tools/assets/convert_archives.cpp.
 */
#include "platform/platform.h"

#if !TT_PLATFORM_XBOX360

#include "platform/app_files.hpp"
#include "platform/host_assets.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <memory>
#include <mutex>
#include <strings.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

constexpr uint32_t kFormat = 1;             // FORMAT in store.py
constexpr uint32_t kConverterVersion = 3;   // VERSION in convert.py
constexpr uint32_t kMovieVersion = 1;       // VERSION in movies.py
constexpr uint64_t kZeros = ~0ull;
constexpr uint64_t kPlaceInMods = 1ull << 62;    // in src/installer/asset_store.hpp

struct Layout {
    const char* m_pClass;
    uint64_t    m_digest;
};
const Layout kLayouts[] = {                 // sorted by name
#include "resource_layouts.inc"
    {nullptr, 0},
};

/** Classes that have another name now than in files that were converted before. Their layout is compared like any other. */
struct NewName {
    const char* m_old;
    const char* m_new;
};
constexpr NewName kNewNames[] = {
    {"phPolygonLayout", "phPolygon"},
};

struct MapHeader {
    char     m_magic[4];
    uint32_t m_format;
    uint32_t m_converterVersion;
    uint32_t m_classCount;
    uint64_t m_size;
    uint32_t m_pieceCount;
    uint32_t m_nameBytes;
};
struct MapClass {
    uint64_t m_digest;
    uint32_t m_name;
    uint32_t m_unused;
};
struct Piece {
    uint64_t m_offset;
    uint64_t m_size;
    uint64_t m_place;       // in the store
};
static_assert(sizeof(MapHeader) == 0x20 && sizeof(MapClass) == 0x10 && sizeof(Piece) == 0x18, "format of a map");

std::string GetFolder() {
    return appFiles_GetConvertedFolder();
}

/** The folder with the archives that the player has changed, "" if there are none. */
const std::string& GetModsFolder() {
    static const std::string& s_folder = *new std::string([] {
        const std::string folder = GetFolder() + "/../mods";
        return *appFiles_GetModsFolder() != '\0' && access((folder + "/state.txt").c_str(), R_OK) == 0 ? folder : std::string();
    }());
    return s_folder;
}

/** The file of the player that stands for a file of the game, "" if there is none. `path` in small letters. */
std::string FindLink(const std::string& path) {
    static const std::string& s_links = *new std::string([] {
        std::string text = "\n";
        std::FILE* const pFile = GetModsFolder().empty() ? nullptr : std::fopen((GetModsFolder() + "/links.txt").c_str(), "r");
        for (int c; pFile != nullptr && (c = std::fgetc(pFile)) != EOF;) {
            text += static_cast<char>(c);
        }
        if (pFile != nullptr) {
            std::fclose(pFile);
        }
        return text;
    }());
    const std::string line = "\n" + path + "\t";
    const size_t at = s_links.find(line);
    if (at == std::string::npos) {
        return "";
    }
    const size_t start = at + line.size();
    return std::string(appFiles_GetModsFolder()) + "/" + s_links.substr(start, s_links.find('\n', start) - start);
}

std::string ToLower(const char* path) {
    std::string lower;
    for (const char* p = path; *p != '\0'; ++p) {
        lower += *p == '\\' ? '/' : *p >= 'A' && *p <= 'Z' ? static_cast<char>(*p + 32) : *p;
    }
    return lower;
}

/** Says once for each reason why the files cannot be used. */
hostAssetResult Refuse(const char* path, const std::string& reason, const char* pModule = "convert") {
    static std::mutex lock;
    static std::string last;
    const std::lock_guard<std::mutex> guard(lock);
    if (reason != last) {
        last = reason;
#if TT_PLATFORM_APPLE
        std::fprintf(stderr, "[host] %s cannot be used: %s. Run in the folder of the project: python3 -m tools.assets.%s\n",
                     path, reason.c_str(), pModule);
#else
        (void)pModule;
        std::fprintf(stderr, "[host] %s cannot be used: %s. Run convert_archives, see tools/assets/convert_archives.cpp\n",
                     path, reason.c_str());
#endif
    }
    return HOST_ASSET_REFUSED;
}

const Layout* FindLayout(const char* name) {
    for (const NewName& entry : kNewNames) {
        if (std::strcmp(entry.m_old, name) == 0) {
            name = entry.m_new;
        }
    }
    for (const Layout* p = kLayouts; p->m_pClass != nullptr; ++p) {
        if (std::strcmp(p->m_pClass, name) == 0) {
            return p;
        }
    }
    return nullptr;
}

bool ReadAll(int file, void* buffer, size_t size, off_t offset) {
    char* out = static_cast<char*>(buffer);
    while (size != 0) {
        const ssize_t count = pread(file, out, size, offset);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            return false;
        }
        out += count;
        offset += count;
        size -= static_cast<size_t>(count);
    }
    return true;
}

}  // namespace

struct hostAsset {
    std::string        m_path;
    int                m_store = -1;
    uint64_t           m_size = 0;
    int                m_modsStore = -1;
    std::vector<Piece> m_pieces;

    ~hostAsset() {
        for (const int file : {m_store, m_modsStore}) {
            if (file >= 0) {
                close(file);
            }
        }
    }
};

/** Reads the map and compares it with this program. Returns the reason if it cannot be used, else "". */
static std::string Load(hostAsset& asset, const std::string& folder) {
    const int file = open(asset.m_path.c_str(), O_RDONLY | O_CLOEXEC);
    if (file < 0) {
        return "it has not been converted";
    }
    struct stat status;
    std::vector<char> data;
    const bool isRead = fstat(file, &status) == 0 && status.st_size >= static_cast<off_t>(sizeof(MapHeader))
                     && (data.resize(static_cast<size_t>(status.st_size)), ReadAll(file, data.data(), data.size(), 0));
    close(file);
    if (!isRead) {
        return "its map cannot be read";
    }
    MapHeader header;
    std::memcpy(&header, data.data(), sizeof(header));
    if (std::memcmp(header.m_magic, "TTAM", 4) != 0 || header.m_format != kFormat || header.m_converterVersion != kConverterVersion) {
        return "another version of the converter has written it";
    }
    const uint64_t classes = sizeof(MapHeader);
    const uint64_t pieces = classes + uint64_t{header.m_classCount} * sizeof(MapClass);
    const uint64_t names = pieces + uint64_t{header.m_pieceCount} * sizeof(Piece);
    if (names + header.m_nameBytes != data.size() || (header.m_nameBytes != 0 && data.back() != '\0')) {
        return "its map is damaged";
    }

    if (header.m_classCount != 0 && kLayouts[0].m_pClass == nullptr) {
        return "this program was built without the layouts of its classes (see CMakeLists.txt, resource_layouts.inc)";
    }
    for (uint32_t i = 0; i < header.m_classCount; ++i) {
        MapClass entry;
        std::memcpy(&entry, &data[classes + i * sizeof(MapClass)], sizeof(entry));
        if (entry.m_name >= header.m_nameBytes) {
            return "its map is damaged";
        }
        const char* const pName = &data[names + entry.m_name];
        const Layout* const pLayout = FindLayout(pName);
        if (pLayout == nullptr || pLayout->m_digest != entry.m_digest) {
            return std::string("the layout of ") + pName + " has changed since it was converted";
        }
    }

    asset.m_store = open((folder + "/store.bin").c_str(), O_RDONLY | O_CLOEXEC);
    if (asset.m_store < 0 || fstat(asset.m_store, &status) != 0) {
        return "the file store.bin is missing";
    }
    asset.m_size = header.m_size;
    asset.m_pieces.resize(header.m_pieceCount);
    if (header.m_pieceCount != 0) {
        std::memcpy(asset.m_pieces.data(), &data[pieces], header.m_pieceCount * sizeof(Piece));
    }
    const uint64_t storeSize = static_cast<uint64_t>(status.st_size);
    uint64_t modsSize = 0;
    if (!GetModsFolder().empty()) {
        asset.m_modsStore = open((GetModsFolder() + "/store.bin").c_str(), O_RDONLY | O_CLOEXEC);
        modsSize = asset.m_modsStore >= 0 && fstat(asset.m_modsStore, &status) == 0 ? static_cast<uint64_t>(status.st_size) : 0;
    }
    uint64_t end = 0;
    for (const Piece& piece : asset.m_pieces) {
        const bool isMod = piece.m_place != kZeros && (piece.m_place & kPlaceInMods) != 0;
        const uint64_t place = isMod ? piece.m_place - kPlaceInMods : piece.m_place, size = isMod ? modsSize : storeSize;
        const bool isInStore = piece.m_place == kZeros || (place <= size && piece.m_size <= size - place);
        if (piece.m_offset != end || piece.m_size > asset.m_size - end || !isInStore) {
            return "its map does not fit to store.bin";
        }
        end += piece.m_size;
    }
    return end == asset.m_size ? "" : "its map is damaged";
}

/** A whole file of the host. */
static bool OpenWhole(const std::string& path, hostAsset** ppAsset) {
    auto asset = std::make_unique<hostAsset>();
    asset->m_path = path;
    asset->m_store = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    struct stat status;
    if (asset->m_store < 0 || fstat(asset->m_store, &status) != 0) {
        return false;
    }
    asset->m_size = static_cast<uint64_t>(status.st_size);
    asset->m_pieces.push_back({0, asset->m_size, 0});
    *ppAsset = asset.release();
    return true;
}

#if TT_PLATFORM_APPLE
/** A movie: the game asks for NAME.bik and gets NAME.mov, which only src/platform/movies.cpp reads. */
static hostAssetResult OpenMovie(const char* path, hostAsset** ppAsset) {
    std::string name = ToLower(path);
    name = name.substr(name.rfind('/') + 1);        // the whole name if there is no slash
    name.resize(name.size() - 4);
    const std::string link = FindLink("movies/" + name + ".bik");
    const bool isOpen = (!link.empty() && OpenWhole(link, ppAsset))
        || (!GetModsFolder().empty() && OpenWhole(GetModsFolder() + "/movies/" + name + ".mov", ppAsset))
        || OpenWhole(GetFolder() + "/../movies/v" + std::to_string(kMovieVersion) + "/" + name + ".mov", ppAsset);
    return isOpen ? HOST_ASSET_OPENED : Refuse(path, "it has not been converted", "movies");
}
#endif

hostAssetResult hostAsset_Open(const char* path, hostAsset** ppAsset) {
    *ppAsset = nullptr;
    const size_t length = std::strlen(path);
#if TT_PLATFORM_APPLE
    if (length > 4 && strcasecmp(path + length - 4, ".bik") == 0) {
        return OpenMovie(path, ppAsset);
    }
#endif
    if (length < 4 || strcasecmp(path + length - 4, ".rpf") != 0) {
        return HOST_ASSET_ORIGINAL;
    }
    const std::string name = ToLower(path);
    constexpr char kSoundFolder[] = "assets/audio/";    // the banks stay as they are and are decoded while they play
    if (name.compare(0, sizeof(kSoundFolder) - 1, kSoundFolder) == 0) {
        const std::string link = FindLink(name);
        return !link.empty() && OpenWhole(link, ppAsset) ? HOST_ASSET_OPENED : HOST_ASSET_ORIGINAL;
    }
    const std::string folder = GetFolder();
    std::unique_ptr<hostAsset> asset;
    std::string reason;
    if (const std::string changed = GetModsFolder() + "/" + name + ".map"; !GetModsFolder().empty() && access(changed.c_str(), R_OK) == 0) {
        asset = std::make_unique<hostAsset>();
        asset->m_path = changed;
        reason = Load(*asset, folder);
        if (!reason.empty()) {
            std::fprintf(stderr, "[host] the changed %s is not used: %s\n", path, reason.c_str());
        }
    }
    if (asset == nullptr || !reason.empty()) {
        asset = std::make_unique<hostAsset>();
        asset->m_path = folder + "/" + name + ".map";
        reason = Load(*asset, folder);
    }
    if (!reason.empty()) {
        const hostAssetResult result = Refuse(path, reason);
        if (name == "assets/assets.rpf") {
            std::exit(2);    // the effects are in it: without them the game would crash with its first picture
        }
        return result;
    }
    *ppAsset = asset.release();
    return HOST_ASSET_OPENED;
}

void hostAsset_Close(hostAsset* asset) {
    delete asset;
}

int64_t hostAsset_GetSize(const hostAsset* asset) {
    return static_cast<int64_t>(asset->m_size);
}

const char* hostAsset_GetPath(const hostAsset* asset) {
    return asset->m_path.c_str();
}

int64_t hostAsset_Read(const hostAsset* asset, void* buffer, uint32_t size, int64_t offset) {
    if (offset < 0) {
        return -1;
    }
    uint64_t at = static_cast<uint64_t>(offset);
    if (at >= asset->m_size) {
        return 0;
    }
    const uint32_t count = asset->m_size - at < size ? static_cast<uint32_t>(asset->m_size - at) : size;
    size_t low = 0;                                     // the last piece that begins at or before the offset
    size_t high = asset->m_pieces.size();
    while (high - low > 1) {
        const size_t middle = (low + high) / 2;
        (asset->m_pieces[middle].m_offset <= at ? low : high) = middle;
    }
    char* out = static_cast<char*>(buffer);
    for (uint32_t rest = count; rest != 0; ++low) {
        const Piece& piece = asset->m_pieces[low];
        const uint64_t inside = at - piece.m_offset;
        const uint32_t part = piece.m_size - inside < rest ? static_cast<uint32_t>(piece.m_size - inside) : rest;
        const bool isMod = (piece.m_place & kPlaceInMods) != 0;
        if (piece.m_place == kZeros) {
            std::memset(out, 0, part);
        } else if (!ReadAll(isMod ? asset->m_modsStore : asset->m_store, out, part,
                            static_cast<off_t>((isMod ? piece.m_place - kPlaceInMods : piece.m_place) + inside))) {
            return -1;
        }
        out += part;
        at += part;
        rest -= part;
    }
    return count;
}

#endif  // !TT_PLATFORM_XBOX360
