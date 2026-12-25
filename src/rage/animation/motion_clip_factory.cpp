/**
 * motion_clip_factory.cpp - rage::mfMotionClipFactory
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "motion_clip_factory.hpp"

#include "motion_clip.hpp"

namespace rage {

/** mfWorkBuffers::~mfWorkBuffers @ 0x82237A60 | size: 0xDC. The original goes over the list twice. */
mfWorkBuffers::~mfWorkBuffers() {
    for (atLargePool*& buffer : m_buffers) {
        delete buffer;
        buffer = nullptr;
    }
}

/** mfMotionClipFactory::~mfMotionClipFactory @ 0x82232DB8 | size: 0x5C, deleting destructor @ 0x82232D68 */
mfMotionClipFactory::~mfMotionClipFactory() {
    Clear();
    m_clips.clear();
}

/** mfMotionClipFactory::Clear @ 0x82232E18 | size: 0x100 */
void mfMotionClipFactory::Clear() {
    for (size_t i = 0; i < m_clips.size(); ++i) {
        delete m_clips[i];
    }
    m_clips.clear();
    if (m_work != nullptr) {
        delete m_work->m_buffer;
        delete m_work->m_buffers;
        delete m_work;
    }
    m_work = nullptr;
}

/** mfMotionClipFactory_Get @ 0x82232CB0 | size: 0xB4. The original destroys the object at exit. */
mfMotionClipFactory* mfMotionClipFactory_Get() {
    static mfMotionClipFactory s_factory;  // @ 0x8271B274
    return &s_factory;
}

}  // namespace rage
