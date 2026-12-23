/**
 * holder.h — rage::atAny, a value of any type, and the objects it keeps the value in
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The game has holders for these types:
 *   rage::Vector3           vtable 0x82032E34   GetType 0x82121BF8   Clone 0x82121C08
 *   float                   vtable 0x82032E48   GetType 0x82121C98   Clone 0x82121CA8
 *   rage::fragInst*         vtable 0x82032E5C   GetType 0x82121D30   Clone 0x82121D40
 *   int                     vtable 0x82032E70   GetType 0x82121DC8   Clone 0x82121DD8
 *   rage::phInst*           vtable 0x82032E84   GetType 0x82121E60   Clone 0x82121E70
 *   const rage::Matrix34*   vtable 0x82033290   GetType 0x8212AC90   Clone 0x8212ACA0
 * They share the destructor 0x8212AD28. Holders come from the current heap of the thread, aligned to 16 bytes.
 */
#pragma once

#include <typeinfo>

namespace rage {

class atAny {
public:
    /** [vtable @ 0x82032E20] */
    class PlaceHolder {
    public:
        virtual ~PlaceHolder() {}                               // [0]
        virtual const std::type_info& GetType() const = 0;      // [1]
        virtual PlaceHolder* Clone() const = 0;                 // [2]
    };

    template <class T>
    class Holder : public PlaceHolder {
    public:
        explicit Holder(const T& value) : m_value(value) {}

        const std::type_info& GetType() const override { return typeid(T); }
        PlaceHolder* Clone() const override { return new Holder(m_value); }

        T m_value;    // +0x04, or +0x10 for a vector
    };

    atAny() = default;
    template <class T>
    explicit atAny(const T& value) : m_pContent(new Holder<T>(value)) {}
    atAny(const atAny& from) : m_pContent(from.m_pContent != nullptr ? from.m_pContent->Clone() : nullptr) {}
    ~atAny() { delete m_pContent; }

    /** See phAny_Assign in physics/frag_type_child.cpp. */
    atAny& operator=(const atAny& from) {
        PlaceHolder* const pOld = m_pContent;
        m_pContent = from.m_pContent != nullptr ? from.m_pContent->Clone() : nullptr;
        delete pOld;
        return *this;
    }

    PlaceHolder* m_pContent = nullptr;    // +0x00
};

} // namespace rage
