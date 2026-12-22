/**
 * motion_field.cpp - helpers of the motion field ("mf") locomotion code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "motion_field.hpp"

#include "rage/animation/anim_math.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace {

constexpr float    kTwoPi = 6.2831854820251465f;  // @ 0x8202C02C
constexpr uint32_t kMaxSamples = 0x07FFFFFF;

/** Copies the fields the original copies; the padding is left alone. */
void CopySample(RootSample* target, const RootSample& source) {
    target->m_heading = source.m_heading;
    std::memcpy(target->m_position, source.m_position, sizeof(target->m_position));
}

}  // namespace

/** RootSample::Set @ 0x822347E8 | size: 0x84 */
void RootSample::Set(const float* matrix) {
    std::memcpy(m_position, matrix + 12, sizeof(m_position));

    alignas(16) float eulers[4];
    Matrix_GetEulersXZY(matrix, eulers);
    m_heading = eulers[1];
    if (m_heading < 0.0f) {
        m_heading += kTwoPi;
    }
}

/**
 * RootSampleArray::PushBack @ 0x82234190 | size: 0x80
 *
 * Includes the growing path at 0x82234210, which the original keeps separate.
 */
void RootSampleArray::PushBack(const RootSample& sample) {
    if (m_end != m_capacity) {
        CopySample(m_end, sample);
        m_end++;
        return;
    }

    const uint32_t count = (uint32_t)(m_end - m_begin);
    const uint32_t newCapacity = count + (count > 1 ? count : 1);
    if (newCapacity > kMaxSamples) {
        std::printf("out of memory\n");
        std::exit(1);
    }

    RootSample* storage = (RootSample*)::operator new((size_t)newCapacity * sizeof(RootSample));
    for (uint32_t i = 0; i < count; i++) {
        CopySample(&storage[i], m_begin[i]);
    }
    CopySample(&storage[count], sample);
    ::operator delete(m_begin);

    m_begin = storage;
    m_end = storage + count + 1;
    m_capacity = storage + newCapacity;
}

/** ByteRangeArray::Erase @ 0x822331A8 | size: 0x64 */
uint8_t* ByteRangeArray::Erase(uint8_t* first, uint8_t* last) {
    if (first != last) {
        const size_t tail = (size_t)(m_end - last);
        if (tail) {
            std::memmove(first, last, tail);
        }
        m_end = first + tail;
    }
    return first;
}

/** SerializeThreeWords @ 0x82237480 | size: 0x78 */
void* SerializeThreeWords(void* serializer, uint32_t* words) {
    void** vtable = *(void***)serializer;
    void (*serialize)(void*, uint32_t*) = (void (*)(void*, uint32_t*))vtable[2];
    for (int i = 0; i < 3; i++) {
        serialize(serializer, &words[i]);
    }
    return serializer;
}
