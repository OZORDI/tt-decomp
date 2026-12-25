/**
 * functor.hpp — a function, or a member function together with its object
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

template <class Signature> class Functor;

/**
 * A callback, 0x10 bytes. The object of a member function can be set later, just before a call; it
 * has no meaning for a plain function.
 */
template <class Result, class... Args> class Functor<Result(Args...)> {
public:
    constexpr Functor() {}

    Functor(Result (*function)(Args...)) {
        m_target.m_function = reinterpret_cast<void (*)()>(function);
        m_call = &CallFunction;
    }

    template <class T> Functor(T* object, Result (T::*member)(Args...)) : m_object(object), m_call(&CallMember<T>) {
        if (object != nullptr) {
            m_target.m_member = reinterpret_cast<void (AnyClass::*)()>(member);
        }
    }

    explicit operator bool() const { return m_target.m_function != nullptr; }
    void SetObject(void* object) { m_object = object; }
    Result operator()(Args... args) const { return m_call(*this, args...); }

private:
    class AnyClass;
    union Target {
        void (*m_function)() = nullptr;
        void (AnyClass::*m_member)();
    };

    static Result CallFunction(const Functor& functor, Args... args) {
        return reinterpret_cast<Result (*)(Args...)>(functor.m_target.m_function)(args...);
    }
    template <class T> static Result CallMember(const Functor& functor, Args... args) {
        return (static_cast<T*>(functor.m_object)->*reinterpret_cast<Result (T::*)(Args...)>(functor.m_target.m_member))(
            args...);
    }

    Target m_target;                                        // +0x00
    void* m_object = nullptr;                               // +0x08
    Result (*m_call)(const Functor&, Args...);              // +0x0C  only set together with m_target
};
