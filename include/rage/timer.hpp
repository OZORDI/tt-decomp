/**
 * timer.hpp — A clock that runs backwards and tells others about it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** A member function without arguments and its object. None if both are zero; the other two members are then not set. */
struct TimerCallback {
    void    (*m_function)(void* object) = nullptr;      // +0x00
    int32_t m_adjustment;                               // +0x04
    void*   m_object = nullptr;                         // +0x08
    void    (*m_invoke)(TimerCallback* callback);       // +0x0C

    /** Calls m_function with m_object; the usual m_invoke. @ 0x823999E0 */
    static void InvokePlain(TimerCallback* callback);

    bool IsSet() const { return m_function != nullptr || m_object != nullptr; }
    void Invoke() { m_invoke(this); }
};

/** What happens at one moment of a Timer. [vtable @ 0x82030CB8] */
struct TimerAlert {
    TimerAlert() = default;
    TimerAlert(float time, const TimerCallback& callback, uint16_t message = 0)
        : m_time(time), m_callback(callback), m_message(message) {}

    virtual void Reset();                   // [0] @ 0x821DC708

    /** Calls the function and sends the message, whichever there is. Expanded inline in the original. */
    void Fire();

    float         m_time = 0.0f;            // +0x04  it happens when less than this is left
    TimerCallback m_callback;               // +0x08
    uint16_t      m_message = 0;            // +0x18  0 for none
    uint8_t       m_padding[2];             // +0x1A  keeps the members of sAlerts out of the padding
};

/** 0xB0 bytes. */
class Timer {
public:
    enum Mode : uint32_t {
        kRepeats = 1,       // starts again at the end
        kStops = 2,         // is disabled at the end
        kHasAlerts = 4,     // m_end and m_alerts are used
    };
    static constexpr int32_t kMaxAlerts = 4;

    /** Forgets everything. Expanded inline in the original, like the next two. */
    void Clear();
    /** Starts again with the same time. */
    void Rewind();
    void SetTime(float seconds) { m_startTime = m_remaining = seconds; }

    /** Adds an alert; more than kMaxAlerts are ignored. @ 0x821DC7A0 */
    void SetAlert(const TimerAlert* pAlert);
    /** Advances the time by one frame and returns the time that is left; 0 while disabled. @ 0x821DC880 */
    float Update();

    /** [vtable @ 0x8203F258] */
    struct sAlerts : TimerAlert {
        void Reset() override {             // [0] @ 0x821DC750
            TimerAlert::Reset();
            m_hasFired = false;
        }

        bool m_hasFired = false;            // +0x1C
    };

    bool        m_isEnabled = false;        // +0x00
    uint32_t    m_mode = 0;                 // +0x04  Mode
    float       m_startTime = 0.0f;         // +0x08
    float       m_remaining = 0.0f;         // +0x0C
    TimerAlert  m_end;                      // +0x10  at the end of the time; its own time is not used
    sAlerts     m_alerts[kMaxAlerts];       // +0x2C
    int32_t     m_alertCount = 0;           // +0xAC
};
static_assert(sizeof(Timer) == 0xB0 || sizeof(void*) != 4, "Timer layout");
