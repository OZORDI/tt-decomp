/**
 * dat_base.hpp — the empty root of many RAGE classes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

namespace rage {

/** rage::datBase — vtable @ 0x820276C4 */
class datBase {
public:
    virtual ~datBase() = default;       // [0] @ 0x823083F8
};

/** rage::pgBase — root of the objects that a resource file can hold whole. It has no vtable of its own in the image. */
class pgBase : public datBase {};

} // namespace rage
