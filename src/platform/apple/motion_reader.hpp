/**
 * motion_reader.hpp — the sensors of one controller
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Every reading goes to the flick detector the moment it arrives, in a thread of its own. Asking
 * once per picture would miss some of them and see the others up to a picture later.
 */
#pragma once

#import <GameController/GameController.h>

#include <memory>

#include "platform/apple/flick_detector.hpp"

namespace motion {

class Reader {
public:
    /** Does nothing when it reads this controller already. */
    void  Start(GCController* controller);
    void  Stop();
    /** What the right stick would show now. */
    Stick Get();

private:
    struct Shared;    // with the thread of the readings

    GCController*           m_controller = nil;
    std::shared_ptr<Shared> m_pShared;
    double                  m_startTime = 0.0;    // in seconds
    bool                    m_isMissed = false;   // the log says that nothing comes
};

}  // namespace motion
