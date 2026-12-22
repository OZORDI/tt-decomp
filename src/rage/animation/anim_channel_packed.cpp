/**
 * anim_channel_packed.cpp - channels that store key frames as polynomials or 16-bit numbers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_channel.hpp"

#include "rage/math/rage_math.hpp"

#include <cfloat>
#include <cmath>
#include <new>

namespace {

constexpr float kStepCount    = 65500.0f;          // @ 0x8207A230
constexpr float kStep         = 1.52671764e-05f;   // @ 0x82079C4C  1 / kStepCount
constexpr int   kMinKeyCount  = 3;
constexpr int   kMaxDegree    = 8;

/** Lowest and highest of some values. The highest starts at FLT_MIN as in the original, so it is never negative. */
struct ValueRange {
    ValueRange(const float* values, int count, int skip) {
        for (int i = 0; i < count; ++i) {
            const float value = values[i * (skip + 1)];
            m_highest = m_highest - value >= 0.0f ? m_highest : value;
            m_lowest = m_lowest - value >= 0.0f ? value : m_lowest;
        }
    }

    float m_lowest = FLT_MAX;
    float m_highest = FLT_MIN;
};

/** Curve segments on their way into an array. */
struct SegmentList {
    struct Node {
        AnimCurveSegment* m_segment;         // +0x00
        Node*             m_next = nullptr;  // +0x04
    };

    ~SegmentList() { Clear(); }

    void Append(Node* node) {
        Node* last = m_last;
        m_last = node;
        if (last != nullptr) {
            last->m_next = node;
        }
        if (m_first == nullptr) {
            m_first = node;
        }
        ++m_count;
    }

    /** Takes out the first node. */
    Node* Pop() {
        Node* node = m_first;
        m_first = node->m_next;
        node->m_next = nullptr;
        if (m_last == node) {
            m_last = nullptr;
        }
        --m_count;
        return node;
    }

    /** Deletes the nodes, but not the segments. @ 0x82248028 */
    void Clear() {
        while (m_first != nullptr) {
            delete Pop();
        }
    }

    Node* m_first = nullptr;  // +0x00
    Node* m_last = nullptr;   // +0x04
    int   m_count = 0;        // +0x08
};

}  // namespace

/**
 * AnimCurve_Evaluate @ 0x82244BE8 | size: 0xD0
 *
 * A polynomial by Horner's rule. The coefficient of the highest power comes first.
 */
void AnimCurve_Evaluate(float x, const float* coefficients, int degree, float* out) {
    float value = coefficients[0];
    for (int i = 1; i <= degree; ++i) {
        value = value * x + coefficients[i];
    }
    *out = value;
}

/**
 * AnimCurve_Fit @ 0x822470D8 | size: 0x488
 *
 * Coefficients of the polynomial that is nearest to the values from first to
 * last (least squares). x is 0 at first and grows by 1 per value. The
 * original has an object as first argument, which it does not use.
 */
bool AnimCurve_Fit(const float* values, int first, int last, int degree, float* coefficients) {
    if (degree == 0) {
        coefficients[0] = (values[first] + values[last]) * 0.5f;
        return true;
    }
    if (degree == 1) {
        coefficients[0] = (values[last] - values[first]) / static_cast<float>(last - first);
        coefficients[1] = values[first];
        return true;
    }

    const int16_t count = static_cast<int16_t>(last - first + 1);
    rage::VectorND x(count);
    rage::VectorND y(count);
    for (int i = 0; i < count; ++i) {
        x.m_pData[i] = static_cast<double>(i);
        y.m_pData[i] = values[first + i];
    }

    rage::MatrixMND powers;
    powers.Resize(count, static_cast<int16_t>(degree + 1));
    for (int row = 0; row < count; ++row) {
        const double base = x.m_pData[row] - x.m_pData[0];
        double* element = powers.m_pRowPtrs[row];
        double power = 1.0;
        element[0] = 1.0;
        for (int column = 1; column <= degree; ++column) {
            power *= base;
            element[column] = power;
        }
    }

    rage::MatrixMND normal;
    powers.MultiplyByTranspose(&normal);
    rage::VectorND solution(static_cast<int16_t>(degree + 1));
    for (int column = 0; column < powers.m_cols; ++column) {
        solution.m_pData[column] = y.DotColumn(static_cast<int16_t>(count - 1), powers, column);
    }
    normal.Solve(&solution);
    for (int i = 0; i <= degree; ++i) {
        coefficients[i] = static_cast<float>(solution.m_pData[degree - i]);
    }
    return true;
}

/**
 * AnimCurve_FitSegments @ 0x82246CB0 | size: 0x424
 *
 * Appends segments whose error at every value from first to last is below the
 * tolerance. Halves the range when no polynomial will do. The original has
 * an object as first argument, which it only passes on.
 */
static bool AnimCurve_FitSegments(const float* values, int first, int last, float tolerance, SegmentList* segments) {
    const int count = last - first + 1;
    const int maxDegree = count - 1 < kMaxDegree ? count - 1 : kMaxDegree;
    for (int degree = 0; degree <= maxDegree; ++degree) {
        float coefficients[kMaxDegree + 1];
        if (!AnimCurve_Fit(values, first, last, degree, coefficients)) {
            continue;
        }
        float largestError = 0.0f;
        for (int i = 0; i < count; ++i) {
            float value;
            AnimCurve_Evaluate(static_cast<float>(i), coefficients, degree, &value);
            const float error = std::fabs(value - values[first + i]);
            largestError = largestError - error >= 0.0f ? largestError : error;
        }
        if (largestError < tolerance) {
            AnimCurveSegment* segment = new AnimCurveSegment;
            segment->m_lastFrame = static_cast<uint16_t>(last);
            segment->m_degree = static_cast<uint8_t>(degree);
            segment->m_coefficients = new float[degree + 1];
            for (int i = 0; i <= degree; ++i) {
                segment->m_coefficients[i] = coefficients[i];
            }
            segments->Append(new SegmentList::Node{segment});
            return true;
        }
    }

    if (count <= 2) {
        return false;
    }
    SegmentList halves;
    const int middle = (first + last + 1) / 2;
    if (AnimCurve_FitSegments(values, first, middle, tolerance, &halves) &&
        AnimCurve_FitSegments(values, middle, last, tolerance, &halves)) {
        while (halves.m_first != nullptr) {
            segments->Append(halves.Pop());
        }
        return true;
    }
    for (SegmentList::Node* node = halves.m_first; node != nullptr; node = node->m_next) {
        delete node->m_segment;
    }
    return false;
}

// ── AnimCurveSegment ────────────────────────────────────────────────────────

/** AnimCurveSegment::operator= @ 0x822476B0 | size: 0xB8 */
AnimCurveSegment& AnimCurveSegment::operator=(const AnimCurveSegment& other) {
    m_lastFrame = other.m_lastFrame;
    m_degree = other.m_degree;
    m_unk03 = other.m_unk03;
    m_coefficients = new float[m_degree + 1];
    for (int i = 0; i <= m_degree; ++i) {
        m_coefficients[i] = other.m_coefficients[i];
    }
    return *this;
}

/** AnimCurveSegment::Serialize @ 0x82247768 | size: 0x11C */
void AnimCurveSegment::Serialize(AnimArchive& archive) {
    archive.Short(m_lastFrame);
    archive.Byte(m_degree);
    if (archive.IsLoading()) {
        m_coefficients = new float[m_degree + 1];
    }
    for (int i = 0; i <= m_degree; ++i) {
        archive.Float(m_coefficients[i]);
    }
}

// ── AnimChannelCurveFloat ───────────────────────────────────────────────────

/** AnimChannelCurveFloat::AnimChannelCurveFloat(map) @ 0x82246740 | size: 0xB8 */
AnimChannelCurveFloat::AnimChannelCurveFloat(const rage::ResourceMap& map)
    : AnimChannel(map), m_segments(map), m_scale(m_scale), m_offset(m_offset) {
    m_unk04 = 0;
    m_type = 0;
    for (int i = 0; i < m_segments.m_count; ++i) {
        rage::Relocate(m_segments[i].m_coefficients, map);
    }
}

/** AnimChannelCurveFloat::RestoreInPlace @ 0x82246730 | size: 0x10 [vtable slot 1] */
void AnimChannelCurveFloat::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) AnimChannelCurveFloat(map);
}

/** AnimChannelCurveFloat::Clone @ 0x822448F8 | size: 0xBC [vtable slot 2] */
AnimChannel* AnimChannelCurveFloat::Clone() const {
    return new AnimChannelCurveFloat(*this);
}

/** AnimChannelCurveFloat::GetFloat @ 0x822467F8 | size: 0x13C [vtable slot 5] */
void AnimChannelCurveFloat::GetFloat(float time, float* out) const {
    if (time <= 0.0f) {
        time = 0.0f;
    }
    const int nextFrame = static_cast<int>(time) + 1;
    const int lastSegment = static_cast<int>(m_segments.m_count) - 1;
    int startFrame = 0;
    for (int i = 0; i < lastSegment; ++i) {
        const AnimCurveSegment& segment = m_segments[i];
        if (nextFrame <= segment.m_lastFrame) {
            AnimCurve_Evaluate(time - static_cast<float>(startFrame), segment.m_coefficients, segment.m_degree, out);
            *out = m_scale * *out + m_offset;
            return;
        }
        startFrame = segment.m_lastFrame;
    }

    const AnimCurveSegment& segment = m_segments[lastSegment];
    const float lastFrame = static_cast<float>(segment.m_lastFrame);
    const float segmentTime = time - lastFrame >= 0.0f ? lastFrame : time;
    AnimCurve_Evaluate(segmentTime - static_cast<float>(startFrame), segment.m_coefficients, segment.m_degree, out);
    *out = m_scale * *out + m_offset;
}

/** AnimChannelCurveFloat::SetFloats @ 0x82246938 | size: 0x374 [vtable slot 8] */
bool AnimChannelCurveFloat::SetFloats(const float* values, int count, int skip, float tolerance) {
    if (count < kMinKeyCount || tolerance == 0.0f) {
        return false;
    }
    const ValueRange range(values, count, skip);
    m_offset = range.m_lowest;
    m_scale = range.m_highest - range.m_lowest;

    const float perScale = 1.0f / m_scale;
    float* scaled = new float[count];
    for (int i = 0; i < count; ++i) {
        scaled[i] = (values[i * (skip + 1)] - m_offset) * perScale;
    }

    bool isExact = false;
    SegmentList segments;
    if (AnimCurve_FitSegments(scaled, 0, count - 1, tolerance, &segments)) {
        m_segments.Reserve(segments.m_count);
        while (segments.m_first != nullptr) {
            SegmentList::Node* node = segments.Pop();
            m_segments[m_segments.m_count++] = *node->m_segment;
            delete node->m_segment;
            delete node;
        }
        isExact = true;
    }
    delete[] scaled;
    return isExact;
}

/** AnimChannelCurveFloat::GetSize @ 0x82247560 | size: 0x40 [vtable slot 13] */
int AnimChannelCurveFloat::GetSize() const {
    int size = 0x0C;
    for (int i = 0; i < m_segments.m_count; ++i) {
        size += (m_segments[i].m_degree + 3) * 4;
    }
    return size;
}

/** AnimChannelCurveFloat::Serialize @ 0x822475A0 | size: 0x110 [vtable slot 14] */
void AnimChannelCurveFloat::Serialize(AnimArchive& archive) {
    archive.Float(m_scale);
    archive.Float(m_offset);
    uint16_t count = m_segments.m_count;
    archive.Short(count);
    if (archive.IsLoading()) {
        m_segments.Allocate(count);
    }
    for (int i = 0; i < count; ++i) {
        m_segments[i].Serialize(archive);
    }
}

// ── AnimChannelQuantizeFloat ────────────────────────────────────────────────

/** AnimChannelQuantizeFloat::RestoreInPlace @ 0x82247888 | size: 0x58 [vtable slot 1] */
void AnimChannelQuantizeFloat::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) AnimChannelQuantizeFloat(map);
}

/** AnimChannelQuantizeFloat::Clone @ 0x82244A28 | size: 0x78 [vtable slot 2] */
AnimChannel* AnimChannelQuantizeFloat::Clone() const {
    return new AnimChannelQuantizeFloat(*this);
}

/** AnimChannelQuantizeFloat::GetKey @ 0x82244CB8 | size: 0x60 */
float AnimChannelQuantizeFloat::GetKey(int frame) const {
    return m_scale * static_cast<float>(m_values[AnimKeyIndex(frame, m_values.m_count)]) * kStep + m_offset;
}

/** AnimChannelQuantizeFloat::GetFloat @ 0x822478E0 | size: 0xCC [vtable slot 5] */
void AnimChannelQuantizeFloat::GetFloat(float time, float* out) const {
    const AnimKeyTime key(time);
    if (key.IsBetweenKeys()) {
        const float next = GetKey(key.m_frame + 1);
        const float value = GetKey(key.m_frame);
        *out = (next - value) * key.m_fraction + value;
    } else {
        *out = GetKey(key.m_frame);
    }
}

/** AnimChannelQuantizeFloat::SetFloats @ 0x822479B0 | size: 0x150 [vtable slot 8] */
bool AnimChannelQuantizeFloat::SetFloats(const float* values, int count, int skip, float tolerance) {
    if (count < kMinKeyCount || tolerance < kStep) {
        return false;
    }
    const ValueRange range(values, count, skip);
    m_offset = range.m_lowest;
    m_scale = range.m_highest - range.m_lowest;

    const float perScale = 1.0f / m_scale;
    m_values.Reserve(count);
    for (int i = 0; i < count; ++i) {
        const float steps = (values[i * (skip + 1)] - m_offset) * perScale * kStepCount;
        m_values.Append(16) = static_cast<uint16_t>(static_cast<int32_t>(steps));
    }
    return true;
}

/** AnimChannelQuantizeFloat::Serialize @ 0x82247B10 | size: 0x110 [vtable slot 14] */
void AnimChannelQuantizeFloat::Serialize(AnimArchive& archive) {
    archive.Float(m_scale);
    archive.Float(m_offset);
    uint16_t count = m_values.m_count;
    archive.Short(count);
    if (archive.IsLoading()) {
        m_values.Allocate(count);
    }
    for (int i = 0; i < count; ++i) {
        archive.Short(m_values[i]);
    }
}
