/**
 * flick_detector.hpp — finds flicks in the movement of a controller
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A flick of the controller up, down, left or right takes the place of one of the right stick:
 * the direction counts as held until the controller comes back, so a long flick gives more spin, like a stick that is held.
 */
#pragma once

namespace motion {

/**
 * One reading in the frame of the controller. It is held in front of the player: x to the right, y away from the player, z
 * up out of its face, as in Apple's description of GCDualSenseGamepad.
 */
struct Sample {
    float m_acceleration[3];    // of everything, in g. At rest it is that of gravity and points down
    float m_rotation[3];        // radians per second, by the right hand rule
};

/** What the right stick would show, each -1, 0 or 1. Right and up are positive. */
struct Stick {
    int m_x = 0;
    int m_y = 0;
};

class FlickDetector {
public:
    /** seconds: since the last sample. Give every sample of the sensors once, as soon as it is there. */
    Stick Update(const Sample& sample, float seconds);
    void  Reset() { *this = FlickDetector(); }

private:
    enum State { kWaiting, kHeld, kReturning };
    /** To the right and up. As turn in radians per second; as strength 1 is a flick. */
    struct Movement {
        float m_right = 0.0f, m_up = 0.0f;
    };

    void     Follow(const Sample& sample, float seconds);
    void     Begin(Movement movement, float strength);
    bool     IsBackswing(Movement movement, float strength) const;

    State    m_state = kWaiting;
    float    m_up[3] = {};              // against gravity, in the frame of the controller
    float    m_right[3] = {};           // of the player, level
    float    m_lastRotation[3] = {};
    bool     m_isStarted = false;
    Movement m_recent;                  // the strength of the last moments
    float    m_lastStrength = 0.0f;
    float    m_largestStrength = 0.0f;  // of this flick
    Stick    m_stick, m_direction;      // now and of this flick
    float    m_time = 0.0f;             // in this state
    float    m_flickTime = 0.0f;        // since this flick began
    float    m_quietTime = 0.0f;
    float    m_angle = 0.0f;            // turned in the direction of the flick, in radians
    float    m_largestAngle = 0.0f;
};

}  // namespace motion
