/**
 * motion_reader.mm — see motion_reader.hpp
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/motion_reader.hpp"

#include <algorithm>
#include <cstdio>
#include <mutex>

namespace motion {

struct Reader::Shared {
    std::mutex     m_mutex;
    FlickDetector  m_flicks;
    Sample         m_last = {};
    Stick          m_stick;
    double         m_time = 0.0;        // of the last reading, in seconds
    bool           m_isSeen = false;    // there was one that is not 0
};

namespace {

double GetTime() {
    return NSProcessInfo.processInfo.systemUptime;
}

bool IsSame(const Sample& a, const Sample& b) {
    return std::equal(a.m_acceleration, a.m_acceleration + 3, b.m_acceleration) &&
           std::equal(a.m_rotation, a.m_rotation + 3, b.m_rotation);
}

/** Before anything else in the process: a flick should not wait for the threads that draw. */
dispatch_queue_t GetQueue() {
    static const dispatch_queue_t s_queue = dispatch_queue_create(
        "motion", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0));
    return s_queue;
}

}  // namespace

void Reader::Start(GCController* controller) {
    if (m_controller == controller) {
        return;
    }
    Stop();
    m_controller = controller;
    m_isMissed = false;
    m_pShared = std::make_shared<Shared>();
    m_startTime = m_pShared->m_time = GetTime();
    GCMotion* const sensors = controller.motion;
    if (sensors == nil) {
        return;
    }
    controller.handlerQueue = GetQueue();
    sensors.valueChangedHandler = [pShared = m_pShared](GCMotion* motion) {
        const GCAcceleration acceleration = motion.acceleration;    // with gravity; not every controller tells them apart
        const GCRotationRate rotation = motion.rotationRate;
        const Sample sample = {
            {static_cast<float>(acceleration.x), static_cast<float>(acceleration.y), static_cast<float>(acceleration.z)},
            {static_cast<float>(rotation.x), static_cast<float>(rotation.y), static_cast<float>(rotation.z)}};
        std::lock_guard<std::mutex> lock(pShared->m_mutex);
        if (IsSame(sample, pShared->m_last)) {
            return;    // some drivers send each one twice
        }
        const double time = GetTime();
        pShared->m_stick = pShared->m_flicks.Update(sample, static_cast<float>(time - pShared->m_time));
        pShared->m_last = sample;
        pShared->m_time = time;
        pShared->m_isSeen = true;
    };
    // Apple advises to switch the sensors on only while they are needed. Some controllers do that by themselves.
    if (sensors.sensorsRequireManualActivation) {
        sensors.sensorsActive = YES;
    }
}

void Reader::Stop() {
    if (m_controller == nil) {
        return;
    }
    if (GCMotion* const sensors = m_controller.motion) {
        sensors.valueChangedHandler = nil;
        if (sensors.sensorsRequireManualActivation) {
            sensors.sensorsActive = NO;
        }
    }
    m_controller.handlerQueue = dispatch_get_main_queue();
    m_controller = nil;
    m_pShared.reset();
}

Stick Reader::Get() {
    constexpr double kLongestGap = 0.25;         // seconds between two readings; then the controller has gone silent
    constexpr double kLongestSilence = 3.0;      // from the start
    if (m_pShared == nullptr) {
        return {};
    }
    const double time = GetTime();
    std::lock_guard<std::mutex> lock(m_pShared->m_mutex);
    if (time - m_pShared->m_time > kLongestGap) {
        m_pShared->m_flicks.Reset();
        m_pShared->m_stick = {};
    }
    // Not every controller has sensors, and drivers that imitate one can leave their numbers at 0.
    if (!m_pShared->m_isSeen && !m_isMissed && time - m_startTime > kLongestSilence) {
        m_isMissed = true;
        std::fprintf(stderr, "[input] Motion Controls: the controller %s sends no movement\n", m_controller.vendorName.UTF8String);
    }
    return m_pShared->m_stick;
}

}  // namespace motion

#endif  // TT_PLATFORM_APPLE
