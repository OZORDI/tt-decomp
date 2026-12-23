/**
 * par_rt_structure.hpp — a description of data that is put together while the game runs
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

namespace rage {

/** What a member of a parStructure is. Only the types that are used with parRTStructure. */
enum parMemberType : std::int32_t {
    PAR_MEMBER_BOOL    = 0,
    PAR_MEMBER_INT     = 5,
    PAR_MEMBER_FLOAT   = 7,
    PAR_MEMBER_VECTOR3 = 9,
};

/**
 * rage::parRTStructure — vtable @ 0x82065AE0, 0x3ABC bytes. Has room for the names and the
 * descriptions of 128 members.
 *
 * TODO: none of these is decompiled. The base class, rage::parStructure, has 0xBC bytes.
 */
class parRTStructure {
public:
    explicit parRTStructure(const char* pName);                             // @ 0x8234D680
    virtual ~parRTStructure();                                              // [0] @ 0x8234CDE0, body @ 0x8234CE30

    /** Adds a single value. The second argument is not used; callers pass 0. @ 0x8234D7C8 */
    void AddMember(const char* pName, int unused, void* pValue, parMemberType type);
    /** Adds a nested structure. @ 0x8234D6E8 */
    void AddStructure(const char* pName, parRTStructure* pStructure);

private:
    std::uint8_t m_unk04[0x3AB8];
};

/** Fills the values of a structure from an XML file. pManager is *0x8271A374. @ 0x8221ED38, not decompiled */
bool parManager_LoadStructure(void* pManager, const char* pFileName, const char* pExtension,
                              parRTStructure* pStructure);

} // namespace rage
