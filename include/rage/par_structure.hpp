/**
 * par_structure.hpp — descriptions of data structures, which load them from a tree and save them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/at_array.hpp"
#include "rage/functor.hpp"
#include "rage/par_tree.hpp"

namespace rage {

class parStructure;

/** What a member of a structure is. */
enum parMemberType : uint8_t {
    PAR_MEMBER_BOOL = 0,
    PAR_MEMBER_INT8 = 1,
    PAR_MEMBER_UINT8 = 2,
    PAR_MEMBER_INT16 = 3,
    PAR_MEMBER_UINT16 = 4,
    PAR_MEMBER_INT = 5,
    PAR_MEMBER_UINT = 6,
    PAR_MEMBER_FLOAT = 7,
    PAR_MEMBER_VECTOR2 = 8,
    PAR_MEMBER_VECTOR3 = 9,     // 16 bytes
    PAR_MEMBER_VECTOR4 = 10,
    PAR_MEMBER_STRING = 11,
    PAR_MEMBER_STRUCT = 12,
    PAR_MEMBER_ARRAY = 13,
};

enum parMemberFlags : uint16_t {
    PAR_MEMBER_IS_STATIC = 0x01,        // the member does not own its data
    PAR_MEMBER_IS_POINTER = 0x08,       // strings and structures: a pointer to the value
    PAR_MEMBER_CAN_CREATE = 0x10,       // structures: m_createFromNode is for unknown types
    PAR_MEMBER_HAS_STRUCTURE = 0x20,    // structures: use m_structure instead of m_structureName
    PAR_MEMBER_NAMES_NULL = 0x80,       // structures: the functions for references also handle null
};

/** What all members are described with. Followed by more fields for the types below. */
struct parMemberData {
    const char* m_name;     // +0x00
    uintptr_t m_offset;     // +0x04  in the instance, or the address of the value for an instance of null
    uint16_t m_flags;       // +0x08  parMemberFlags
    parMemberType m_type;   // +0x0A
    uint8_t m_subType;      // +0x0B
};

struct parMemberSimpleData : parMemberData {
    float m_default;        // +0x0C  for all components of a vector
};

struct parMemberStringData : parMemberData {
    uint32_t m_size;        // +0x0C  of the characters in the instance
};

struct parMemberStructData : parMemberData {
    /** Sub type of a pointer to something that is not saved with the structure, only its name. */
    static constexpr uint8_t REFERENCE = 1;

    const char* m_structureName;                            // +0x0C
    parStructure* m_structure;                              // +0x10
    void* (*m_findReference)(const char* name);             // +0x14
    const char* (*m_getReferenceName)(void* instance);      // +0x18
    void* (*m_createFromNode)(const parTreeNode* node);     // +0x1C
};

/** How an array keeps its elements; the sub type. */
enum parArrayStorage : uint8_t {
    PAR_ARRAY_AT_ARRAY = 0,         // a pointer and a 16-bit count
    PAR_ARRAY_FIXED_COUNTED = 1,    // the elements and behind them, always at 0x10000, a count: "currently broken"
    PAR_ARRAY_FIXED = 2,            // the elements
    PAR_ARRAY_FIXED_POINTER = 3,    // a pointer to a fixed number of elements
    PAR_ARRAY_FIXED_OFFSET = 4,     // like PAR_ARRAY_FIXED
    PAR_ARRAY_VECTOR = 5,           // pointers to the begin and to the end
    PAR_ARRAY_COUNT8 = 6,           // a pointer and an 8-bit count
    PAR_ARRAY_COUNT32 = 7,          // a pointer and a 32-bit count
};

struct parMemberArrayData : parMemberData {
    uint32_t m_elementSize;                             // +0x0C
    uint32_t m_count;                                   // +0x10  of the fixed kinds
    parMemberData* m_element;                           // +0x14
    Functor<void(void* array, uint32_t count)> m_resize;    // +0x18  of the other kinds, and of FIXED_POINTER
};

/** rage::parMember  [vtable @ 0x82065A38] */
class parMember {
public:
    /** Makes a member of the class that belongs to the type. Null for an unknown type. */
    static parMember* Create(parMemberData* data);                              // @ 0x8234CFD0

    explicit parMember(parMemberData* data) : m_data(data) {}
    parMember(const parMember&) = delete;
    parMember& operator=(const parMember&) = delete;
    virtual ~parMember() = default;                                             // [0] @ 0x8234CA88

    virtual const char* GetName() const = 0;                                    // [1]
    virtual uintptr_t GetOffset() const = 0;                                    // [2]
    virtual void SetOffset(uintptr_t offset) = 0;                               // [3]
    virtual uint16_t GetFlags() const = 0;                                      // [4]
    virtual parMemberType GetType() const = 0;                                  // [5]

    /** A new node with the value that the instance has. */
    virtual parTreeNode* SaveToTree(void* instance) = 0;                        // [6]
    virtual void Load(const parTreeNode* node, void* instance) = 0;             // [7]
    /** Sets the default value. */
    virtual void Reset(void* instance) = 0;                                     // [8]
    /** The object that a node is loaded into. A pointer gets a new one. */
    virtual void* CreateInstance(const parTreeNode* /*node*/, void* /*instance*/) { return nullptr; }   // [9] @ 0x8210CAF8

    parMemberData& GetMemberData() { return *m_data; }

    /** Where the member is in an instance. */
    void* GetField(const void* instance) const {
        return reinterpret_cast<void*>(GetOffset() + reinterpret_cast<uintptr_t>(instance));
    }

protected:
    bool HasFlag(parMemberFlags flag) const { return (GetFlags() & flag) != 0; }

    /** The value that the member has in an instance. */
    template <typename T>
    T& Field(const void* instance) const {
        return *static_cast<T*>(GetField(instance));
    }

    parMemberData* m_data;      // +0x04
};

/**
 * What all kinds of members have in common. In the original each of the four classes below has these
 * functions itself and derives from parMember; their code is the same.
 */
class parDescribedMember : public parMember {
public:
    using parMember::parMember;

    const char* GetName() const override { return m_data->m_name; }             // [1] @ 0x8234F690
    uintptr_t GetOffset() const override { return m_data->m_offset; }           // [2] @ 0x8234F6A0
    void SetOffset(uintptr_t offset) override { m_data->m_offset = offset; }    // [3] @ 0x8234F6B0
    uint16_t GetFlags() const override { return m_data->m_flags; }              // [4] @ 0x8234F6C0
    parMemberType GetType() const override { return m_data->m_type; }           // [5] @ 0x8234F6D0
    virtual uint8_t GetSubType() const { return m_data->m_subType; }            // [10] @ 0x8234F6E0
};

/** rage::parMemberSimple  [vtable @ 0x82065A68] — numbers and vectors */
class parMemberSimple : public parDescribedMember {
public:
    explicit parMemberSimple(parMemberSimpleData* data) : parDescribedMember(data) {}
    ~parMemberSimple() override;                                                // [0] @ 0x8234CA38

    parTreeNode* SaveToTree(void* instance) override;                           // [6] @ 0x8234FA48
    void Load(const parTreeNode* node, void* instance) override;                // [7] @ 0x8234FE48
    void Reset(void* instance) override;                                        // [8] @ 0x8234F778
};

/** rage::parMemberString  [vtable @ 0x82065AF0] */
class parMemberString : public parDescribedMember {
public:
    /** The sub types. */
    enum Storage : uint8_t {
        CHARACTERS = 0,     // the characters, or a pointer to them if PAR_MEMBER_IS_POINTER is set
        STD_STRING = 1,
        CONST_STRING = 2,   // a pointer to characters that the instance owns
    };

    explicit parMemberString(parMemberData* data) : parDescribedMember(data) {}

    parTreeNode* SaveToTree(void* instance) override;                           // [6] @ 0x8234F408
    void Load(const parTreeNode* node, void* instance) override;                // [7] @ 0x8234F540
    void Reset(void* instance) override;                                        // [8] @ 0x8234F360
};

/** rage::parMemberStruct  [vtable @ 0x82065AAC] */
class parMemberStruct : public parDescribedMember {
public:
    explicit parMemberStruct(parMemberStructData* data) : parDescribedMember(data) {}

    parTreeNode* SaveToTree(void* instance) override;                           // [6] @ 0x8234EBD0
    void Load(const parTreeNode* node, void* instance) override;                // [7] @ 0x8234EF10
    void Reset(void* instance) override;                                        // [8] @ 0x8234F0F0
    void* CreateInstance(const parTreeNode* node, void* instance) override;     // [9] @ 0x8234F188

private:
    const parMemberStructData& GetData() const { return *static_cast<const parMemberStructData*>(m_data); }
    parStructure* GetStructure() const;                                         // @ 0x8234EA88
    parStructure* GetInstanceStructure(void* instance) const;                   // @ 0x8234EB10
    bool IsReference() const;
};

/** rage::parMemberArray  [vtable @ 0x82065BD0] */
class parMemberArray : public parDescribedMember {
public:
    parMemberArray(parMemberArrayData* data, parMember* element) : parDescribedMember(data), m_element(element) {}
    ~parMemberArray() override;                                                 // [0] @ 0x8234E088

    parTreeNode* SaveToTree(void* instance) override;                           // [6] @ 0x8234E370
    void Load(const parTreeNode* node, void* instance) override;                // [7] @ 0x8234E708
    void Reset(void* /*instance*/) override {}                                  // [8] @ 0x8240E6D0

private:
    const parMemberArrayData& GetData() const { return *static_cast<const parMemberArrayData*>(m_data); }
    bool IsFixedSize() const;                                                   // @ 0x8234E058
    void GetElements(void* instance, void*& elements, uint32_t& count) const;   // @ 0x8234E138
    void SelectElement(uint32_t index);
    void ResetElements(uint32_t first, void* elements);

    parMember* m_element;       // +0x08  its offset is set before each use
};

/**
 * rage::parStructure  [vtable @ 0x82065A9C], 0xBC bytes
 *
 * The members of a structure, those of its base structure are separate. The functors are for the class
 * that is described: their object is the instance, so they can be member functions of it.
 */
class parStructure {
public:
    parStructure();                                                             // @ 0x8234CAD0
    parStructure(const parStructure&) = delete;
    parStructure& operator=(const parStructure&) = delete;
    virtual ~parStructure();                                                    // [0] @ 0x8234CDE0, body @ 0x8234CE30
    /** Members that are not in the node keep their values. */
    virtual void Load(const parTreeNode* node, void* instance);                 // [1] @ 0x8234D348

    /** Creates the members from a list that ends with null. */
    void SetMembers(parMemberData* const* list);                                // @ 0x8234CEF0
    /** A new node for an instance of null, for members with addresses instead of offsets. */
    parTreeNode* BuildTree();                                                   // @ 0x8234D118
    /** Adds a child for each member. */
    void SaveMembers(void* instance, parTreeNode* node);                        // @ 0x8234D210
    /** Sets the default values of the members, without the base structure. */
    void ResetMembers(void* instance);                                          // @ 0x8234D620

    const char* m_name = nullptr;           // +0x04
    parStructure* m_base = nullptr;         // +0x08
    void* m_reservedAfterBase;              // +0x0C  purpose unknown, not set by the constructor
    atArray<parMember*> m_members;          // +0x10
    parVersion m_version;                   // +0x18

    Functor<void*()> m_create;                                                  // +0x1C  a new instance
    Functor<parStructure*(const void* instance)> m_getStructure;                // +0x2C  of the class that it really has
    Functor<void(const parTreeNode* node)> m_preLoad;                           // +0x3C
    Functor<void()> m_postLoad;                                                 // +0x4C
    Functor<void()> m_preSave;                                                  // +0x5C
    Functor<void(parTreeNode* node)> m_postSave;                                // +0x6C
    Functor<void(void*)> m_reservedHookAfterSave;                               // +0x7C  never called, purpose unknown
    Functor<void(void*)> m_reservedHookBeforeSet;                               // +0x8C  the same
    Functor<void(const parTreeNode* node, parMember* member, void* field)> m_preSet;    // +0x9C
    Functor<void(const parTreeNode* node, parMember* member, void* field)> m_postSet;   // +0xAC
};

/** rage::parRTStructure  [vtable @ 0x82065AE0], 0x3ABC bytes — a structure that is put together at run time */
class parRTStructure : public parStructure {
public:
    static constexpr int MAX_MEMBERS = 128;

    parRTStructure();
    /** The name is not copied. */
    explicit parRTStructure(const char* name);                                  // @ 0x8234D680

    /* The names have less than 0x40 characters and are copied. */
    void AddMember(const char* name, int /*unused*/, void* value, parMemberType type);      // @ 0x8234D7C8
    /** The caller sets the offset of the new member, usually to the address of an instance. */
    parMember* AddStructure(const char* name, parStructure* structure);         // @ 0x8234D6E8

private:
    union MemberData {
        parMemberSimpleData m_simple;
        parMemberStructData m_struct;
        uint8_t m_bytes[0x34];
    };

    const char* CopyName(const char* name);

    char m_names[MAX_MEMBERS][0x40];        // +0x00BC
    MemberData m_memberData[MAX_MEMBERS];   // +0x20BC
};

} // namespace rage
