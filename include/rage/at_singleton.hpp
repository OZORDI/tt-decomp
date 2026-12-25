/**
 * at_singleton.hpp — the only object of a manager class
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

/**
 * The managers of the game are created as objects of this class, which the RTTI names. It adds nothing but a vtable of
 * its own, with a destructor that the compiler makes. The object is reached through a pointer to the manager.
 */
template <class Manager> class atSingleton : public Manager {
public:
    using Manager::Manager;
    atSingleton() = default;
};
