/**
 * motion_clip_factory.cpp - rage::mfMotionClipFactory
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * TODO: 0x82232D68 (destructor), 0x82232DB8, 0x82232E18 (deletes the clips).
 */

#include "motion_clip_factory.hpp"

/** rage::mfMotionClipFactory_Get @ 0x82232CB0 | size: 0xB4. The original destroys the object at exit. */
rage::mfMotionClipFactory* rage::mfMotionClipFactory_Get() {
    static mfMotionClipFactory s_factory = {(void**)(uintptr_t)0x8204EDCC, nullptr, nullptr, nullptr, true, 0,
                                            nullptr, 30, false, nullptr};  // @ 0x8271B274
    return &s_factory;
}
