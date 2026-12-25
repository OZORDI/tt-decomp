/**
 * grm_setup.hpp — Start and end of the frame for programs with models
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "graphics/grc_setup.hpp"

namespace rage {

/** grcSetup with factories for shaders and models. [vtable @ 0x8204E984] */
class grmSetup : public grcSetup {
public:
    void CreateDefaultFactories() override;     // [1] @ 0x82378218
    void BeginUpdate() override;                // [2] @ 0x82378448
    void DestroyDefaultFactories() override;    // [6] @ 0x82378338
};

}  // namespace rage

using rage::grmSetup;
