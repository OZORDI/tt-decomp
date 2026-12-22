/**
 * rage_cm_value_set.hpp — arrays of typed values, optionally looked up by name.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only the class names come from the binary (RTTI); member names are descriptive.
 */
#pragma once

#include "rage_cm_types.hpp"

#include "rage/data/at_array.hpp"

namespace rage {

/**
 * cmValueSet — values addressed by index. The Add functions create a zero value of the given type at an index that
 * there has to be room for, and return it.
 * vtable @ 0x8205661C
 */
class cmValueSet {
public:
    cmValueSet() = default;
    explicit cmValueSet(int32_t numValues) { SetCount(numValues); }
    virtual ~cmValueSet();  // [0] @ 0x82275458, body @ 0x82275640

    // [1] and [2] are the same function in the original, presumably the two overloads.
    virtual cmValue* GetValue(int32_t index) { return m_values[index]; }              // @ 0x82275A40
    virtual const cmValue* GetValue(int32_t index) const { return m_values[index]; }  // @ 0x82275A40

    virtual int32_t FindIndex(const char* /*pName*/) const { return -1; }  // [3] @ 0x824FF7C8

    virtual cmValue* AddInt(int32_t index, const char* pName);      // [4] @ 0x82275770
    virtual cmValue* AddFloat(int32_t index, const char* pName);    // [5] @ 0x82275800
    virtual cmValue* AddBool(int32_t index, const char* pName);     // [6] @ 0x82275890
    virtual cmValue* AddVector(int32_t index, const char* pName);   // [7] @ 0x82275920
    virtual cmValue* AddPointer(int32_t index, const char* pName);  // [8] @ 0x822759B0

    virtual void FinishAdding() {}  // [9]

    /** Makes room for values and keeps those there are. New ones are null. @ 0x822754A8 */
    void SetCount(int32_t count);

protected:
    atArray<cmValue*> m_values;  // +0x04  owned
};

/** The constants of a machine, 8 bytes. They keep their value when the machine is reset. */
struct cmConstants {
    cmValue* AddBool(bool value);               // @ 0x82275D38
    cmValue* AddInt(int32_t value);             // @ 0x82275DC0
    cmValue* AddFloat(float value);             // @ 0x82275E98
    cmValue* AddVector(const cmVec4& value);    // @ 0x82275F40
    /** Finds a constant with this value, or adds one. @ 0x82275E40 */
    cmValue* GetFloat(float value);

    atArray<cmValue*> m_values;                 // +0x00
};

/** cmNameIndex — finds indices by name. Names are kept only as case-insensitive hashes. */
class cmNameIndex {
public:
    void Add(const char* const& pName, const int32_t& index);  // @ 0x82275FC8
    void Sort();                                               // inlined in the original; needed before Find
    int32_t Find(const char* pName) const;                     // inlined in the original; -1 for an unknown name

private:
    struct Entry {
        uint32_t m_hash;   // +0x00
        int32_t  m_index;  // +0x04
    };

    bool               m_isSorted = false;  // +0x00
    atArray<Entry>     m_entries;           // +0x04
};

/**
 * cmNamedValueSet — value set that can also be searched by name. FinishAdding has to be called before FindIndex.
 * vtable @ 0x820373AC
 */
class cmNamedValueSet : public cmValueSet {
public:
    using cmValueSet::cmValueSet;  // destructor @ 0x82175D20

    int32_t FindIndex(const char* pName) const override;         // @ 0x82275A50
    cmValue* AddInt(int32_t index, const char* pName) override;      // @ 0x82275AE0
    cmValue* AddFloat(int32_t index, const char* pName) override;    // @ 0x82275B30
    cmValue* AddBool(int32_t index, const char* pName) override;     // @ 0x82275B80
    cmValue* AddVector(int32_t index, const char* pName) override;   // @ 0x82275BD0
    cmValue* AddPointer(int32_t index, const char* pName) override;  // @ 0x82275C20
    void FinishAdding() override;                                // @ 0x82275C68

private:
    cmNameIndex m_names;  // +0x0C
};

/**
 * cmHashName — hash of a name, ignoring case and the difference between slash and backslash. A leading quote is
 * skipped and then the name ends at the next one. The second argument is not read; callers pass 0.
 */
uint32_t cmHashName(const char* pName, uint32_t unused);  // @ 0x82165388

}  // namespace rage
