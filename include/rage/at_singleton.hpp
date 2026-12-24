/**
 * at_singleton.hpp — the class of an object that exists only once
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

/**
 * The managers of the game are made as objects of this class. It adds nothing to T but a function table
 * of its own, with destructors that the compiler makes.
 */
template <class T>
class atSingleton : public T {
public:
    using T::T;
};
