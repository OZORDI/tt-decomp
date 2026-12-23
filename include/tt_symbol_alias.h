/**
 * tt_symbol_alias.h — several names for one global object
 *
 * The sources know some objects of the original by several names. These macros
 * give every name the same storage, so a write through one name is seen
 * through the others. Use them in the file that defines the object.
 */
#pragma once

#if defined(_MSC_VER)
#error "needs symbol aliases; add an MSVC version of TT_PART_OF_OBJECT"
#endif

#if defined(__APPLE__)
#define TT_SYMBOL(name) "_" #name
#else
#define TT_SYMBOL(name) #name
#endif

/* Makes `name` a symbol for the address of `object` plus `offset` bytes. */
#define TT_PART_OF_OBJECT(name, object, offset) \
    __asm__(".globl " TT_SYMBOL(name) "\n.set " TT_SYMBOL(name) ", " TT_SYMBOL(object) " + " #offset "\n")
#define TT_SAME_OBJECT(name, object) TT_PART_OF_OBJECT(name, object, 0)
