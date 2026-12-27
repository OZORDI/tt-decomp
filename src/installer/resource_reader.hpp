/**
 * resource_reader.hpp — finds the objects in a resource file (.xeck) of the console
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The same as tools/assets/resource.py, where the format is described. Anything that the
 * rules do not explain is an error: a wrong pointer would only show up much later, while the game runs.
 */
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "installer/byte_source.hpp"
#include "installer/class_tables.hpp"

namespace installer {

/** Who leads to an object. */
struct User {
    const char* m_pName;
    bool        m_emptiesVoid;
};

/** One or more objects of one kind that stand together. */
struct Region {
    uint32_t m_address;
    int32_t  m_kind;
    uint32_t m_count;
    uint32_t m_size;
    User     m_user;

    uint32_t End() const { return m_address + m_size; }
};

enum BlobSort { kIndices, kVerticesBlob, kTexture };        // in the order in which they are written
struct Blob {
    BlobSort m_sort;
    uint32_t m_address, m_size;     // not for textures
    uint32_t m_object;              // the buffer or the texture that has it
    uint32_t m_stride;              // or the size of an index
};

/** The other end of a std::vector. */
struct VectorEnd {
    uint32_t m_begin;
    uint32_t m_count;
};

/** Sizes of a kind on both sides. A piece of text has none. */
uint32_t GetConsoleSize(int32_t kind);
uint32_t GetHostSize(int32_t kind);
/** The number of a member's name in kFieldNames. */
int32_t FindFieldName(const char* name);

class Resource {
public:
    static constexpr uint32_t kHeaderSize = 0x20;

    /** Walks all objects. `rootClass` is the class of the first one. Keeps a reference to the data. */
    Resource(const Buffer& data, int rootClass);

    const uint8_t* At(uint32_t address, size_t size) const;
    uint32_t Word(uint32_t address) const { return ReadBig32(At(address, 4)); }
    uint32_t Half(uint32_t address) const;
    /** A number in an object. Throws if the class has no such member. */
    int64_t GetMember(uint32_t address, int32_t classNumber, int32_t name) const;

    /** True if the pointer there was followed; then its target, or 0 if the host must not have it. */
    bool GetLink(uint32_t address, uint32_t& target) const;
    const VectorEnd* GetVectorEnd(uint32_t address) const;
    /** Where the text at the end of an object ends, from the start of the object. */
    uint32_t GetTailEnd(uint32_t address, int32_t classNumber) const;

    uint32_t Version() const { return m_version; }
    uint32_t Base() const { return m_base; }
    uint32_t Size() const { return m_size; }
    /** By address, the largest first. */
    const std::vector<Region>& Regions() const { return m_regions; }
    const std::vector<Blob>& Blobs() const { return m_blobs; }

private:
    /** What an expression of a rule is about. */
    struct Context {
        uint32_t m_address;
        int32_t  m_class;           // -1: a phClothArray, which has only a count
        int64_t  m_count;
    };

    bool IsInside(uint32_t address) const { return address >= m_base && address - m_base < m_size; }
    void Link(uint32_t address, uint32_t target);
    void Add(uint32_t address, int32_t kind, int64_t count, User user);
    void Inside(uint32_t address, int32_t kind, User user);
    void Object(uint32_t address, int32_t classNumber);
    /** True if nothing else is to be done with the object. */
    bool Special(uint32_t address, int32_t classNumber);
    bool VectorObject(uint32_t address, int32_t classNumber);
    void Font(uint32_t address, int32_t classNumber);
    bool PolytreeCell(uint32_t address);
    void ShaderVar(uint32_t address, int32_t classNumber);
    /** Returns false for an array without elements. */
    bool Follow(uint32_t target, const Field& field, const Context& context, User user);

    int64_t Evaluate(int32_t firstStep, int32_t count, const Context& context) const;
    int32_t GetActualClass(uint32_t address, int32_t classNumber) const;
    int64_t ReadNumber(uint32_t address, const Kind& kind) const;
    uint32_t GetTextSize(uint32_t address) const;
    uint32_t GetActionsSize(uint32_t address) const;
    uint32_t GetVertexCount(uint32_t drawable, int64_t lod, int64_t model, int64_t geometry) const;
    uint32_t GetShapeWords(uint32_t address, uint32_t* pLines) const;
    uint32_t GetTextWords(uint32_t address) const;

    struct Waiting {
        Region   m_region;
        uint32_t m_done;
    };

    const Buffer& m_data;
    uint32_t m_version = 0, m_base = 0, m_size = 0;
    std::vector<Region> m_regions;
    std::unordered_map<uint64_t, uint32_t> m_regionOf;      // by address and kind
    std::vector<Waiting> m_waiting;
    Buffer m_links;                                         // a word for each one of the file
    std::vector<bool> m_isLink;
    std::unordered_map<uint32_t, VectorEnd> m_ends;
    std::vector<Blob> m_blobs;
};

}  // namespace installer
