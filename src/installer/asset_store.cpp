/**
 * asset_store.cpp — where converted files are written
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "installer/asset_store.hpp"

#include <algorithm>
#include <cerrno>
#include <cinttypes>
#include <cstring>
#include <filesystem>
#include <sstream>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "installer/class_tables.hpp"

namespace installer {

namespace {

constexpr uint32_t kFormat = 1;             // FORMAT in store.py
constexpr uint32_t kLogFormat = 1;
constexpr uint64_t kZeros = ~uint64_t{0};
constexpr size_t kMapHeader = 0x20;

[[noreturn]] void FailWrite(const std::string& path) {
    throw Error(path + " cannot be written: " + std::strerror(errno));
}

void WriteAll(int file, uint64_t offset, const void* pData, size_t size, const std::string& path) {
    const auto* pAt = static_cast<const uint8_t*>(pData);
    while (size != 0) {
        const ssize_t count = pwrite(file, pAt, std::min<size_t>(size, 64 << 20), static_cast<off_t>(offset));
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            FailWrite(path);
        }
        pAt += count;
        offset += static_cast<uint64_t>(count);
        size -= static_cast<size_t>(count);
    }
}

void AppendWord(std::string& out, uint64_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) {
        out += static_cast<char>(value >> 8 * i);
    }
}

uint64_t ReadLittle64(const uint8_t* p) {
    return ReadLittle32(p) | uint64_t{ReadLittle32(p + 4)} << 32;
}

bool ReadDigest(const std::string& text, Digest& digest) {
    if (text.size() != 2 * digest.size()) {
        return false;
    }
    for (size_t i = 0; i < digest.size(); ++i) {
        unsigned value;
        if (std::sscanf(text.c_str() + 2 * i, "%2x", &value) != 1) {
            return false;
        }
        digest[i] = static_cast<uint8_t>(value);
    }
    return true;
}

std::string GetFirstLine() {
    char line[96];
    std::snprintf(line, sizeof(line), "Table Tennis store %u %u %016" PRIx64, kLogFormat, kConverterVersion, kTablesDigest);
    return line;
}

/** Pieces of the store as one archive. */
class MapSource : public ByteSource {
public:
    MapSource(SourcePtr store, std::vector<StoredPiece> pieces, uint64_t size)
        : m_store(std::move(store)), m_pieces(std::move(pieces)), m_size(size) {}
    uint64_t Size() const override { return m_size; }
    void Read(uint64_t offset, void* pOut, size_t size) const override {
        CheckRange(offset, size);
        std::memset(pOut, 0, size);
        auto piece = std::upper_bound(m_pieces.begin(), m_pieces.end(), offset,
                                      [](uint64_t at, const StoredPiece& p) { return at < p.m_offset; });
        for (piece -= piece != m_pieces.begin(); piece != m_pieces.end() && piece->m_offset < offset + size; ++piece) {
            const uint64_t first = std::max(offset, piece->m_offset), end = std::min(offset + size, piece->m_offset + piece->m_size);
            if (first < end) {
                m_store->Read(piece->m_place + (first - piece->m_offset), static_cast<uint8_t*>(pOut) + (first - offset),
                              static_cast<size_t>(end - first));
            }
        }
    }

private:
    SourcePtr m_store;
    std::vector<StoredPiece> m_pieces;
    uint64_t m_size;
};

}  // namespace

void MakeFolders(const std::string& path) {
    std::error_code error;
    std::filesystem::create_directories(path, error);
    if (!std::filesystem::is_directory(path, error)) {
        throw Error("the folder " + path + " cannot be made: " + error.message());
    }
}

void ReplaceFile(const std::string& path, const void* pData, size_t size) {
    MakeFolders(std::filesystem::path(path).parent_path().string());
    const std::string temporary = path + ".new";
    const int file = open(temporary.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (file < 0) {
        FailWrite(temporary);
    }
    try {
        WriteAll(file, 0, pData, size, temporary);
    } catch (...) {
        close(file);
        unlink(temporary.c_str());
        throw;
    }
    const bool isWritten = fsync(file) == 0;
    close(file);
    if (!isWritten || std::rename(temporary.c_str(), path.c_str()) != 0) {
        FailWrite(path);
    }
}

void ReplaceFile(const std::string& path, const std::string& text) {
    ReplaceFile(path, text.data(), text.size());
}

AssetStore::AssetStore(std::string folder, const StoreContent* pBase) : m_folder(std::move(folder)), m_pBase(pBase) {
    MakeFolders(m_folder);
    const std::string path = m_folder + "/store.bin";
    m_file = open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (m_file < 0) {
        FailWrite(path);
    }
    OpenLog();
    m_savedEnd = m_end;
    if (ftruncate(m_file, static_cast<off_t>(m_end)) != 0) {
        FailWrite(path);
    }
}

AssetStore::~AssetStore() {
    if (m_pLog != nullptr) {
        std::fclose(m_pLog);
    }
    if (m_file >= 0) {
        close(m_file);
    }
}

/**
 * Lines: "p DIGEST PLACE SIZE" a piece; "f STORED SIZE SOURCE N CLASSES.. N PIECES.. PATH" a file; "e END" everything before
 * it is on the disk, and the store has at least END bytes. What comes after the last "e" does not count.
 */
StoreContent ReadStoreLog(const std::string& folder) {
    StoreContent content;
    std::string text;
    if (std::FILE* const pOld = std::fopen((folder + "/store.log").c_str(), "rb")) {
        char part[1 << 16];
        for (size_t count; (count = std::fread(part, 1, sizeof(part), pOld)) != 0;) {
            text.append(part, count);
        }
        std::fclose(pOld);
    }
    struct stat status;
    const uint64_t size = stat((folder + "/store.bin").c_str(), &status) == 0 ? static_cast<uint64_t>(status.st_size) : 0;
    const std::string first = GetFirstLine() + "\n";
    if (text.compare(0, first.size(), first) != 0) {
        return content;
    }
    std::vector<std::pair<Digest, std::pair<uint64_t, uint64_t>>> pieces;
    std::vector<std::pair<std::string, FileRecord>> files;
    size_t at = first.size();
    content.m_validBytes = at;
    for (size_t end; (end = text.find('\n', at)) != std::string::npos; at = end + 1) {
        std::istringstream line(text.substr(at, end - at));
        std::string sort, digest;
        line >> sort;
        if (sort == "p") {
            std::pair<Digest, std::pair<uint64_t, uint64_t>> piece;
            line >> digest >> piece.second.first >> piece.second.second;
            if (!line || !ReadDigest(digest, piece.first)) {
                break;
            }
            pieces.push_back(piece);
        } else if (sort == "f") {
            std::pair<std::string, FileRecord> file;
            FileRecord& record = file.second;
            size_t classes = 0, count = 0;
            line >> record.m_stored >> record.m_size >> digest >> classes;
            for (int32_t number; classes != 0 && line >> number; --classes) {
                record.m_classes.push_back(number);
            }
            line >> count;
            for (StoredPiece piece; count != 0 && line >> piece.m_offset >> piece.m_size >> piece.m_place; --count) {
                record.m_pieces.push_back(piece);
            }
            line.get();
            std::getline(line, file.first);
            if (!line || !ReadDigest(digest, record.m_source)) {
                break;
            }
            files.push_back(std::move(file));
        } else if (sort == "e") {
            uint64_t place = 0;
            if (!(line >> place) || place > size) {
                break;
            }
            content.m_end = place;
            content.m_validBytes = end + 1;
            for (auto& piece : pieces) {
                content.m_pieces[piece.first] = piece.second;
            }
            for (auto& file : files) {
                content.m_files[file.first] = std::move(file.second);
            }
            pieces.clear();
            files.clear();
        } else {
            break;
        }
    }
    return content;
}

uint64_t GetUnconfirmedSize(const std::string& folder) {
    struct stat status;
    const uint64_t size = stat((folder + "/store.bin").c_str(), &status) == 0 ? static_cast<uint64_t>(status.st_size) : 0;
    return size - std::min(size, ReadStoreLog(folder).m_end);
}

void AssetStore::OpenLog() {
    const std::string path = m_folder + "/store.log";
    m_content = ReadStoreLog(m_folder);
    m_end = m_content.m_end;
    if (m_content.m_validBytes == 0) {
        ReplaceFile(path, GetFirstLine() + "\n");
    } else if (truncate(path.c_str(), static_cast<off_t>(m_content.m_validBytes)) != 0) {
        FailWrite(path);
    }
    m_pLog = std::fopen(path.c_str(), "ab");
    if (m_pLog == nullptr) {
        FailWrite(path);
    }
}

uint64_t AssetStore::Put(const Buffer& data, const Digest& digest) {
    const uint64_t flag = m_pBase != nullptr ? kPlaceInMods : 0;
    if (m_pBase != nullptr) {
        const auto old = m_pBase->m_pieces.find(digest);
        if (old != m_pBase->m_pieces.end()) {
            return old->second.first;
        }
    }
    const auto [place, isNew] = m_content.m_pieces.try_emplace(digest, 0, data.Size());
    if (!isNew) {
        return place->second.first | flag;
    }
    const uint64_t step = data.Size() >= 0x10000 ? 0x4000 : 16;     // pages of 16 KB, so that a large piece can be mapped
    const uint64_t at = (m_end + step - 1) / step * step;
    try {
        WriteAll(m_file, at, data.Data(), data.Size(), m_folder + "/store.bin");
    } catch (...) {
        m_content.m_pieces.erase(place);
        throw;
    }
    place->second.first = at;
    m_end = at + data.Size();
    m_waiting += "p " + ToHex(digest) + " " + std::to_string(at) + " " + std::to_string(data.Size()) + "\n";
    return at | flag;
}

const FileRecord* AssetStore::Find(const std::string& path) const {
    const auto found = m_content.m_files.find(path);
    return found != m_content.m_files.end() ? &found->second : nullptr;
}

void AssetStore::Keep(const std::string& path, FileRecord record) {
    std::string& line = m_waiting;
    line += "f " + std::to_string(record.m_stored) + " " + std::to_string(record.m_size) + " " + ToHex(record.m_source) + " "
          + std::to_string(record.m_classes.size());
    for (const int32_t number : record.m_classes) {
        line += " " + std::to_string(number);
    }
    line += " " + std::to_string(record.m_pieces.size());
    for (const StoredPiece& piece : record.m_pieces) {
        line += " " + std::to_string(piece.m_offset) + " " + std::to_string(piece.m_size) + " " + std::to_string(piece.m_place);
    }
    line += " " + path + "\n";
    m_content.m_files[path] = std::move(record);
}

void AssetStore::Save() {
    if (m_waiting.empty()) {
        return;
    }
    if (fsync(m_file) != 0) {
        FailWrite(m_folder + "/store.bin");
    }
    m_waiting += "e " + std::to_string(m_end) + "\n";
    if (std::fwrite(m_waiting.data(), 1, m_waiting.size(), m_pLog) != m_waiting.size() || std::fflush(m_pLog) != 0
        || fsync(fileno(m_pLog)) != 0) {
        FailWrite(m_folder + "/store.log");
    }
    m_waiting.clear();
    m_savedEnd = m_end;
}

void AssetStore::WriteMap(const std::string& archive, uint64_t size, const std::vector<StoredPiece>& pieces,
                          const ClassDigests& classes) const {
    std::vector<StoredPiece> whole;
    uint64_t at = 0;
    for (const StoredPiece& piece : pieces) {
        if (piece.m_offset < at) {
            throw Error(archive + ": two pieces have the same place");
        }
        if (piece.m_offset > at) {
            whole.push_back({at, piece.m_offset - at, kZeros});
        }
        whole.push_back(piece);
        at = piece.m_offset + piece.m_size;
    }
    if (at < size) {
        whole.push_back({at, size - at, kZeros});
    }
    std::string names, table;
    for (const auto& [name, digest] : classes) {
        AppendWord(table, digest, 8);
        AppendWord(table, names.size(), 4);
        AppendWord(table, 0, 4);
        names += name;
        names += '\0';
    }
    std::string text = "TTAM";
    AppendWord(text, kFormat, 4);
    AppendWord(text, kConverterVersion, 4);
    AppendWord(text, classes.size(), 4);
    AppendWord(text, size, 8);
    AppendWord(text, whole.size(), 4);
    AppendWord(text, names.size(), 4);
    text += table;
    for (const StoredPiece& piece : whole) {
        AppendWord(text, piece.m_offset, 8);
        AppendWord(text, piece.m_size, 8);
        AppendWord(text, piece.m_place, 8);
    }
    ReplaceFile(m_folder + "/" + ToLower(archive) + ".map", text + names);
}

MappedArchive OpenMappedArchive(const std::string& folder, const std::string& mapPath) {
    const Buffer data = OpenFile(mapPath)->ReadAll();
    if (data.Size() < kMapHeader || std::memcmp(data.Data(), "TTAM", 4) != 0 || ReadLittle32(data.Data() + 4) != kFormat
        || ReadLittle32(data.Data() + 8) != kConverterVersion) {
        throw Error(mapPath + " was made by another version");
    }
    const uint64_t classes = ReadLittle32(data.Data() + 12), count = ReadLittle32(data.Data() + 24);
    const uint64_t first = kMapHeader + 16 * classes, names = first + 24 * count;
    if (names > data.Size() || (names < data.Size() && data[data.Size() - 1] != 0)) {
        throw Error(mapPath + " is damaged");
    }
    MappedArchive archive;
    for (uint64_t i = 0; i < classes; ++i) {
        const uint8_t* const p = data.Data() + kMapHeader + 16 * i;
        const uint64_t name = names + ReadLittle32(p + 8);
        if (name >= data.Size()) {
            throw Error(mapPath + " is damaged");
        }
        archive.m_classes[reinterpret_cast<const char*>(data.Data() + name)] = ReadLittle64(p);
    }
    for (uint64_t i = 0; i < count; ++i) {
        const uint8_t* const p = data.Data() + first + 24 * i;
        const StoredPiece piece = {ReadLittle64(p), ReadLittle64(p + 8), ReadLittle64(p + 16)};
        if (piece.m_place != kZeros) {
            archive.m_pieces.push_back(piece);
        }
    }
    if (folder.empty()) {
        return archive;
    }
    archive.m_source = std::make_shared<MapSource>(OpenFile(folder + "/store.bin"), archive.m_pieces, ReadLittle64(data.Data() + 16));
    return archive;
}

bool IsMapCurrent(const std::string& mapPath) {
    try {
        for (const auto& [name, digest] : OpenMappedArchive("", mapPath).m_classes) {
            const int number = FindClass(name.c_str());
            if (number >= 0 && kClasses[number].m_hostDigest != digest) {       // others have a new name, see host_assets.cpp
                return false;
            }
        }
        return true;
    } catch (const Error&) {
        return false;
    }
}

}  // namespace installer
