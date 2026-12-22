/**
 * motion_clip_factory.cpp - rage::mfMotionClipFactory
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * TODO: 0x82232F18 relocates the clips of a factory that was loaded as a
 * resource; it needs the resource constructor of mfMotionClip (0x822DF348).
 */

#include "motion_clip_factory.hpp"

#include "motion_clip.hpp"

namespace rage {

/** mfWorkBuffer::~mfWorkBuffer @ 0x82125D60 | size: 0x60 */
mfWorkBuffer::~mfWorkBuffer() {
    if ((m_flags & 0x80) != 0) {
        ::operator delete(m_data);
    }
    m_data = nullptr;
    m_unk04 = 0;
    m_unk08 = 0;
    m_unk10 = 0;
    m_flags &= 0x7F;
}

/** mfWorkBuffers::~mfWorkBuffers @ 0x82237A60 | size: 0xDC. The original goes over the list twice. */
mfWorkBuffers::~mfWorkBuffers() {
    for (mfWorkBuffer*& buffer : m_buffers) {
        delete buffer;
        buffer = nullptr;
    }
}

/** mfMotionClipFactory::~mfMotionClipFactory @ 0x82232DB8 | size: 0x5C */
mfMotionClipFactory::~mfMotionClipFactory() {
    Clear();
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
