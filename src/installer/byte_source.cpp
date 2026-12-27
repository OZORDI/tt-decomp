/**
 * byte_source.cpp — bytes of a file, of a part of one, or in memory
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "installer/byte_source.hpp"

#include <cerrno>
#include <cstring>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace installer {

void ByteSource::CheckRange(uint64_t offset, size_t size) const {
    if (offset > Size() || size > Size() - offset) {
        throw Error("a place lies outside of the file");
    }
}

Buffer ByteSource::ReadPart(uint64_t offset, size_t size) const {
    CheckRange(offset, size);       // before the memory is taken: a damaged file can name any size
    Buffer data(size);
    Read(offset, data.Data(), size);
    return data;
}

Buffer ByteSource::ReadAll() const {
    return ReadPart(0, static_cast<size_t>(Size()));
}

namespace {

class FileSource : public ByteSource {
public:
    explicit FileSource(const std::string& path) : m_file(open(path.c_str(), O_RDONLY | O_CLOEXEC)) {
        struct stat status;
        if (m_file < 0 || fstat(m_file, &status) != 0 || !S_ISREG(status.st_mode)) {
            const std::string reason = std::strerror(m_file < 0 ? errno : EINVAL);
            if (m_file >= 0) {
                close(m_file);
            }
            throw Error(path + " cannot be opened: " + reason);
        }
        m_size = static_cast<uint64_t>(status.st_size);
    }
    ~FileSource() override { close(m_file); }
    FileSource(const FileSource&) = delete;
    FileSource& operator=(const FileSource&) = delete;

    uint64_t Size() const override { return m_size; }

    void Read(uint64_t offset, void* pOut, size_t size) const override {
        CheckRange(offset, size);
        auto* pAt = static_cast<uint8_t*>(pOut);
        while (size != 0) {
            constexpr size_t kMost = 64 << 20;      // macOS refuses 2 GB and more at once
            const ssize_t count = pread(m_file, pAt, size < kMost ? size : kMost, static_cast<off_t>(offset));
            if (count < 0 && errno == EINTR) {
                continue;
            }
            if (count <= 0) {
                throw Error(std::string("a file cannot be read: ") + (count < 0 ? std::strerror(errno) : "it ends too early"));
            }
            pAt += count;
            offset += static_cast<uint64_t>(count);
            size -= static_cast<size_t>(count);
        }
    }

private:
    int m_file;
    uint64_t m_size = 0;
};

class PartSource : public ByteSource {
public:
    PartSource(SourcePtr source, uint64_t offset, uint64_t size) : m_source(std::move(source)), m_offset(offset), m_size(size) {
        if (offset > m_source->Size() || size > m_source->Size() - offset) {
            throw Error("a file lies outside of what holds it");
        }
    }
    uint64_t Size() const override { return m_size; }
    void Read(uint64_t offset, void* pOut, size_t size) const override {
        CheckRange(offset, size);
        m_source->Read(m_offset + offset, pOut, size);
    }

private:
    SourcePtr m_source;
    uint64_t m_offset, m_size;
};

class MemorySource : public ByteSource {
public:
    explicit MemorySource(Buffer data) : m_data(std::move(data)) {}
    uint64_t Size() const override { return m_data.Size(); }
    void Read(uint64_t offset, void* pOut, size_t size) const override {
        CheckRange(offset, size);
        std::memcpy(pOut, m_data.Data() + offset, size);
    }

private:
    Buffer m_data;
};

}  // namespace

SourcePtr OpenFile(const std::string& path) {
    return std::make_shared<FileSource>(path);
}

SourcePtr MakePart(SourcePtr source, uint64_t offset, uint64_t size) {
    return std::make_shared<PartSource>(std::move(source), offset, size);
}

SourcePtr MakeMemorySource(Buffer data) {
    return std::make_shared<MemorySource>(std::move(data));
}

std::string ToLower(std::string text) {
    for (char& c : text) {
        c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    }
    return text;
}

bool EndsWith(const std::string& text, const char* pEnd) {
    const size_t length = std::strlen(pEnd);
    return text.size() >= length && text.compare(text.size() - length, length, pEnd) == 0;
}

}  // namespace installer
