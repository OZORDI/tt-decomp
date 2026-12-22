#pragma once

/**
 * atSingleton.hpp — base class used by some game data classes
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * The class layout and its virtual functions have not been checked against
 * the original. "atSingleton" is the disassembler's name for many unrelated
 * classes.
 */

#include <stdint.h>

namespace rage
{

// Forward declarations
class atSingleton;

/**
 * Singleton registry entry
 * Each entry tracks a registered singleton instance with its hash and metadata
 */
struct SingletonEntry
{
    uint32_t name;           // PPC32 guest address of duplicated name
    uint32_t metadata;       // Opaque entry metadata
    uint32_t instance;       // PPC32 guest address of instance
};

/**
 * Dynamic singleton array
 * Grows automatically when capacity is reached
 */
struct SingletonArray
{
    uint32_t entries;        // PPC32 guest address of 12-byte entries
    uint16_t count;          // Current number of entries
    uint16_t capacity;       // Maximum capacity before reallocation
};

static_assert(sizeof(SingletonEntry) == 12, "PPC singleton entry layout");
static_assert(sizeof(SingletonArray) == 8, "PPC singleton array layout");

/** Base class; see the note at the top of the file. */
class atSingleton
{
public:
    virtual ~atSingleton() = default;
    
    // Core lifecycle - must be implemented by derived classes
    virtual void Initialize() = 0;
    virtual void Release() = 0;
    
    // Observer pattern for event notifications
    virtual void NotifyObservers(uint32_t eventType) = 0;

    SingletonArray* GetObservers() const { return m_pObservers; }
    void AcquireReference() { ++m_refCount; }
    void ClearFlags(uint32_t mask) { m_flags &= ~mask; }
    
protected:
    SingletonArray* m_pObservers;  // Observer list at +0x0C
    uint32_t m_flags;               // Status flags
    uint32_t m_refCount;            // Reference count
};

// ============================================================================
// Functions
// ============================================================================

/** ELF hash of a string. @ 0x8223A818 | size: 0x50 (at_types.cpp) */
uint32_t ComputeHash(const char* str);

/**
 * Body of rage::xmlNode's destructor, despite the name: unlinks the object
 * from its parent and deletes its children. @ 0x821A9420 | size: 0x7C
 * (xml_node.cpp)
 */
void ReleaseSingleton(void* object);

} // namespace rage
