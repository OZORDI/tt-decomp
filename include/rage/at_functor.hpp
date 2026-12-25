/**
 * at_functor.hpp — a function with three arguments, together with the object that it belongs to
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

namespace rage {

/**
 * 8 bytes. It has no table; the message and notification handlers derive from it, have a table and so hold it at +0x04.
 * The names of its members are ours.
 */
template <class Result, class A, class B, class C> class atFunctor3 {
public:
    using Function = Result (*)(void* object, A a, B b, C c);

    bool IsBound() const { return m_function != nullptr; }
    Result operator()(A a, B b, C c) const { return m_function(m_object, a, b, c); }

    /** Sets a member function: Bind<T, &T::Method>(object). */
    template <class T, Result (T::*Method)(A, B, C)> void Bind(T* object) {
        Bind(object, [](void* self, A a, B b, C c) -> Result { return (static_cast<T*>(self)->*Method)(a, b, c); });
    }
    void Bind(void* object, Function function) {
        m_object = object;
        m_function = function;
    }
    void Unbind() { Bind(nullptr, nullptr); }

private:
    void* m_object = nullptr;        // +0x00
    Function m_function = nullptr;   // +0x04
};

} // namespace rage
