/**
 * class_tables.hpp — the layouts of the game's classes on the console and on the host, and where their pointers lead
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. tools/assets/export_tables.py makes the tables for each build, out of the debug information
 * of two compilers and the rules in tools/assets/rules.py. So there is no second description that could be out of date.
 */
#pragma once

#include <cstdint>

namespace installer {

enum KindSort : int32_t { kBase, kPointer, kArray, kClass, kFunction, kAddress, kText, kActions };
enum BaseSort : int32_t { kUnsigned, kSigned, kFloat, kBool };
constexpr int32_t kNothing = -1;            // what a void* leads to
constexpr int32_t kUnknownClass = -2;       // a class that types.cpp does not include

struct Kind {
    int32_t m_sort;
    int32_t m_base;         // BaseSort
    int32_t m_size;         // of a number or a pointer on the console
    int32_t m_element;      // what a pointer or an array has: another kind; of a class: its number
    int32_t m_count;        // of an array
};

/** A member or a base of a class as both sides have it. */
struct Member {
    int32_t  m_kind;
    uint32_t m_offset, m_hostOffset;
    uint32_t m_bit, m_hostBit, m_bitCount;      // m_bit counts from the high end, m_hostBit from the low one
    int32_t  m_isAddress;                       // an address in an integer
};

enum FieldFlag : uint32_t {
    kHasRule = 1 << 0,
    kRuleIsNone = 1 << 1,           // set when the game runs
    kIsTable = 1 << 2,              // the virtual functions
    kIsArrayData = 1 << 3,          // of an atArray
    kMayBeList = 1 << 4,            // a count and a capacity stand behind it
    kIsAddress = 1 << 5,
    kIsBadUnion = 1 << 6,
    kEmptiesVoid = 1 << 7,          // a void* there becomes null
};

/** A member of a class or of its bases, for the walk through a file. */
struct Field {
    int32_t  m_name, m_user;        // in kFieldNames and kUsers
    int32_t  m_kind;
    uint32_t m_offset;
    uint32_t m_bit, m_bitCount;
    uint32_t m_flags;               // FieldFlag
    int32_t  m_ruleKind;            // what it leads to
    int32_t  m_firstStep, m_stepCount;      // how many of them; none: one
};

enum StepSort : int32_t {
    kNumber, kFieldValue, kAdd, kSubtract, kMultiply, kShiftRight, kAnd, kGreater, kJumpIfZero, kJump, kFieldOf, kVertices,
    kShapeWords, kShapeLines, kTextWords
};
struct Step {
    int32_t m_sort;
    int32_t m_number;               // the number, the name of the field, or how far to jump
    int32_t m_class;                // of kFieldOf
};

enum SizeRule : int32_t { kQuarterLarger, kOriginalSize, kAnySize };
struct Class {
    const char* m_pName;
    uint64_t    m_hostDigest;       // of the layout; the program compares it when it loads a converted file
    uint32_t    m_size, m_hostSize;
    int32_t     m_firstMember, m_memberCount;
    int32_t     m_firstField, m_fieldCount;
    uint32_t    m_cutSize;          // if not 0, the objects in a file are shorter
    uint32_t    m_tail, m_hostTail; // if not 0, a text begins there that goes on behind the class
    int32_t     m_sizeRule;         // SizeRule, for the first object of a file
    int32_t     m_firstSelectorStep, m_selectorStepCount;       // the number that tells which class it really is
    int32_t     m_firstDerived, m_derivedCount;
    int32_t     m_kind;             // in kKinds
};
struct Derived {
    int32_t m_number;
    int32_t m_class;
};
struct Root {
    const char* m_pPath;            // a part of the path of a file
    int32_t     m_class;            // of its first object
};

extern const Kind        kKinds[];
extern const Member      kMembers[];
extern const Field       kFields[];
extern const Derived     kDerived[];
extern const Step        kSteps[];
extern const Class       kClasses[];
extern const char* const kFieldNames[];
extern const char* const kUsers[];
extern const Root        kRoots[];
extern const int         kKindCount, kRootCount, kFieldNameCount, kClassTableCount;
extern const uint32_t    kConverterVersion;     // the same as in convert.py and host_assets.cpp
extern const uint32_t    kResourceMark;         // of a converted file, a word that the game does not read
extern const uint64_t    kTablesDigest;         // changes with every layout and every rule

/** The class of the first object of a resource file, by its path in small letters. -1: such a file is not known. */
int FindRootClass(const char* path);
/** -1 if there is none. */
int FindClass(const char* name);

}  // namespace installer
