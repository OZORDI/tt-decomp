/**
 * byte_source.hpp — bytes of a file, of a part of one, or in memory
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game: the installer, which turns the files of the disc into what the host reads. See
 * docs/apple/INSTALLER.md. Everything here can be read by several threads at once.
 */
#pragma once

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>

namespace installer {

/** A file that is not as it should be, or a disk that is full. The text is for the log. */
class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/** Memory for whole files. It comes from malloc and not from the heap of the game, which is small. */
class Buffer {
public:
    Buffer() = default;
    /** Filled with zeros. */
    explicit Buffer(size_t size) : m_data(static_cast<uint8_t*>(std::calloc(size != 0 ? size : 1, 1)), std::free), m_size(size) {
        if (m_data == nullptr) {
            throw Error("there is not enough memory");
        }
    }

    uint8_t* Data() { return m_data.get(); }
    const uint8_t* Data() const { return m_data.get(); }
    size_t Size() const { return m_size; }
    uint8_t& operator[](size_t at) { return m_data.get()[at]; }
    const uint8_t& operator[](size_t at) const { return m_data.get()[at]; }

private:
    std::unique_ptr<uint8_t, void (*)(void*)> m_data{nullptr, std::free};
    size_t m_size = 0;
};

class ByteSource {
public:
    virtual ~ByteSource() = default;
    virtual uint64_t Size() const = 0;
    /** Fills the whole range or throws. */
    virtual void Read(uint64_t offset, void* pOut, size_t size) const = 0;

    Buffer ReadAll() const;
    Buffer ReadPart(uint64_t offset, size_t size) const;

protected:
    void CheckRange(uint64_t offset, size_t size) const;
};
using SourcePtr = std::shared_ptr<const ByteSource>;

/** Throws if the file cannot be opened. */
SourcePtr OpenFile(const std::string& path);
/** A part of another source, which stays open as long as the part is used. */
SourcePtr MakePart(SourcePtr source, uint64_t offset, uint64_t size);
SourcePtr MakeMemorySource(Buffer data);

inline uint16_t ReadLittle16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
inline uint32_t ReadLittle32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
inline uint32_t ReadBig32(const uint8_t* p) { return static_cast<uint32_t>(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
inline void WriteLittle32(uint8_t* p, uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        p[i] = static_cast<uint8_t>(value >> 8 * i);
    }
}
inline void WriteBig32(uint8_t* p, uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        p[i] = static_cast<uint8_t>(value >> (24 - 8 * i));
    }
}

/** With small letters; only the letters of ASCII are changed. */
std::string ToLower(std::string text);
bool EndsWith(const std::string& text, const char* pEnd);

}  // namespace installer
