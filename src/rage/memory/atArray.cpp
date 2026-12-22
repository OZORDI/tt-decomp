/**
 * atArray.cpp — RAGE atArray dynamic array implementation
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 * 
 * atArray is RAGE's template-based dynamic array system used throughout
 * the engine for managing collections of objects with automatic cleanup.
 * Also used by atSingleton for singleton management and XML parsing.
 */

#include <cstdint>

// Forward declarations
extern "C" void rage_free(void* ptr);

/**
 * atArrayElement — 12-byte array element with optional chaining
 * 
 * Used in RAGE's atArray template for storing elements with metadata.
 * The pNext field allows elements to form linked chains for hash tables
 * or other data structures built on top of arrays.
 */
struct atArrayElement {
    uint32_t objectOrAllocation; // +0x00: guest vtable/allocation address
    uint32_t flags;              // +0x04: Element flags/attributes
    uint32_t next;               // +0x08: guest address of next child
};

static_assert(sizeof(atArrayElement) == 12, "atArrayElement must be 12 bytes");

/**
 * rage_8118 @ 0x821A8118 | size: 0x68
 * 
 * Virtual destructor for XML tree nodes (vtable slot 1).
 * 
 * Recursively destructs an XML tree by:
 * 1. Traversing the child node chain via pNext pointers
 * 2. Calling vtable[0] destructor on each child's data
 * 3. Freeing the root node's data
 * 
 * This is used by xmlTree and xmlNodeStruct classes for cleanup.
 * The atArrayElement structures themselves are not freed here
 * as they're part of an array managed by the caller.
 * 
 * Parameters:
 *   pElement - Pointer to atArrayElement (XML tree node)
 */
extern "C" void rage_8118(atArrayElement* pElement) {
    // Traverse and destruct all child nodes in the chain
    uint32_t childAddress = pElement->next;
    
    while (childAddress != 0) {
        auto* child = reinterpret_cast<atArrayElement*>(
            static_cast<uintptr_t>(childAddress));
        auto* vtable = reinterpret_cast<uint32_t*>(
            static_cast<uintptr_t>(child->objectOrAllocation));
        
        // Save next pointer before destroying current child
        const uint32_t nextChildAddress = child->next;
        
        // Call vtable[0] (destructor) with parameter 1 (free flag)
        typedef void (*DestructorFn)(void*, int);
        DestructorFn destructor = reinterpret_cast<DestructorFn>(
            static_cast<uintptr_t>(vtable[0]));
        destructor(child, 1);
        
        // Move to next child
        childAddress = nextChildAddress;
    }
    
    // Free the root element's data
    rage_free(reinterpret_cast<void*>(
        static_cast<uintptr_t>(pElement->objectOrAllocation)));
}

// Alias for compatibility
extern "C" void atArrayElement_Destroy(atArrayElement* pElement) {
    rage_8118(pElement);
}

/**
 * atArray_Destructor @ 0x820C2980 | size: 0x5C
 * Original symbol: rage_2980
 * Also known as: rage::UnregisterSingleton
 * 
 * Destructs and frees a dynamically allocated atArray.
 * 
 * Array memory layout:
 *   -4 bytes: uint32_t element count
 *   +0 bytes: atArrayElement array (12 bytes per element)
 * 
 * This function:
 * 1. Adjusts pointer back 4 bytes to access the count header
 * 2. Iterates through elements in reverse order
 * 3. Calls xmlTree_vfn_1 to destruct each element and its children
 * 4. Frees the entire allocation including header
 * 
 * Used by:
 * - atSingleton for singleton cleanup
 * - xmlNodeStructArray for XML node array cleanup
 * - Various RAGE subsystems using atArray
 * 
 * Parameters:
 *   pArray - Pointer to first element (NOT the header)
 * 
 * Returns:
 *   Pointer to the freed memory block (header address)
 */
extern "C" void* atArray_Destructor(void* pArray) {
    // Adjust pointer back to access the count header at -4 bytes
    uint8_t* pHeader = static_cast<uint8_t*>(pArray) - 4;
    
    // Load element count from header
    uint32_t count = *reinterpret_cast<uint32_t*>(pHeader);
    
    // Calculate total array size: count * 12 bytes per element
    // Assembly: count + (count << 1) = count * 3, then << 2 = count * 12
    uint32_t totalSize = count * 12u;
    
    // Start at end of array and work backwards
    uint8_t* pElement = static_cast<uint8_t*>(pArray) + totalSize;
    
    // Destruct each element in reverse order
    uint32_t remaining = count;
    while (remaining != 0) {
        pElement -= 12;  // Move to previous element
        rage_8118(reinterpret_cast<atArrayElement*>(pElement));
        --remaining;
    }
    
    // Free the entire allocation (including header)
    rage_free(pHeader);
    
    // Return pointer to freed block
    return pHeader;
}

// Aliases for compatibility
extern "C" void* rage_2980(void* pArray) {
    return atArray_Destructor(pArray);
}

namespace rage {
void* UnregisterSingleton(void* pArray) {
    return atArray_Destructor(pArray);
}
}  // namespace rage
