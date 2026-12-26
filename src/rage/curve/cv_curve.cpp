/**
 * cv_curve.cpp - curves through any number of dimensions
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The addresses of the instances are listed at the end of the file. Methods
 * that do not depend on the point type exist only once in the image.
 */

#include "cv_curve.hpp"

#include "physics/ph_bound_layout.hpp"
#include "rage/math/rounded_product.hpp"
#include "rage/rage_allocator.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

extern float g_blendCurveOffset;  // @ 0x825C8078  0.01 once initialised

namespace {

constexpr float kMinLengthSquared = 1e-6f;
constexpr float kBeforeEnd = 0.999998987f;  // a position just before the end of the curve

/** 1 / x, and -1 for a span without length. */
float Reciprocal(float x) {
    return x == 0.0f ? -1.0f : 1.0f / x;
}

void SerializeElement(rage::datSerialize& stream, float& value) { stream.Float(value); }
void SerializeElement(rage::datSerialize& stream, uint32_t& value) { stream.UnsignedInt(value); }

template <int N>
void SerializeElement(rage::datSerialize& stream, VectorN<N>& vector) {
    for (float& value : vector.m_values) {
        stream.Float(value);
    }
}

void SerializeElement(rage::datSerialize& stream, Vector2WM& vector) {
    stream.Float(vector.m_x);
    stream.Float(vector.m_y);
}

void SerializeElement(rage::datSerialize& stream, Vector3WM& vector) {
    stream.Float(vector.m_x);
    stream.Float(vector.m_y);
    stream.Float(vector.m_z);
}

void SerializeElement(rage::datSerialize& stream, Vector3& vector) {
    stream.Float(vector.m_x);
    stream.Float(vector.m_y);
    stream.Float(vector.m_z);
}

template <class T, class Count>
rage::datSerialize& SerializeElements(rage::datSerialize& stream, rage::datSerializeArray<T, Count>& array) {
    return rage::SerializeArray(stream, array, [](rage::datSerialize& s, T& element) { SerializeElement(s, element); });
}

/** The numbers for the knots. When loading there is always a new array. */
template <class T>
void SerializeNumbers(rage::datSerialize& stream, T** table, int count) {
    int32_t storedCount = stream.IsLoading() ? 0 : count;
    rage::datSerializeArray<T, int32_t> array = {*table, table, &storedCount, storedCount};
    SerializeElements(stream, array);
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Vectors
// ─────────────────────────────────────────────────────────────────────────────

template <int N>
void VectorN<N>::SetScaled(const VectorN& vector, float scale) {
    for (int i = 0; i < N; i++) {
        m_values[i] = vector.m_values[i] * scale;
    }
}

template <int N>
void VectorN<N>::AddScaled(const VectorN& vector, float scale) {
    for (int i = 0; i < N; i++) {
        m_values[i] += vector.m_values[i] * scale;
    }
}

template <int N>
float VectorN<N>::LengthSquared() const {
    float sum = 0.0f;
    for (float value : m_values) {
        sum += value * value;
    }
    return sum;
}

template <int N>
float VectorN<N>::Length() const {
    return (float)std::sqrt((double)LengthSquared());
}

template <int N>
void VectorN<N>::SetNormalized(const VectorN& vector) {
    const float lengthSquared = vector.LengthSquared();
    if (lengthSquared <= kMinLengthSquared) {
        *this = {};
    } else {
        SetScaled(vector, 1.0f / (float)std::sqrt((double)lengthSquared));
    }
}

template <int N>
void VectorN<N>::Normalize() {
    SetNormalized(*this);
}

template <int N>
void VectorN<N>::SetUnit() {
    *this = {};
    m_values[0] = 1.0f;
}

void Vector2WM::SetScaled(const Vector2WM& vector, float scale) {
    m_x = vector.m_x * scale;
    m_y = vector.m_y * scale;
}

void Vector2WM::AddScaled(const Vector2WM& vector, float scale) {
    m_x += vector.m_x * scale;
    m_y += vector.m_y * scale;
}

float Vector2WM::LengthSquared() const {
    return m_y * m_y + m_x * m_x;
}

float Vector2WM::Length() const {
    return std::sqrt(LengthSquared());
}

void Vector2WM::SetNormalized(const Vector2WM& vector) {
    const float lengthSquared = vector.LengthSquared();
    SetScaled(vector, lengthSquared == 0.0f ? 0.0f : 1.0f / std::sqrt(lengthSquared));
}

void Vector2WM::SetUnit() {
    m_x = 1.0f;
    m_y = 0.0f;
}

static phVec4 ToVector(const Vector3WM& vector) {
    return {vector.m_x, vector.m_y, vector.m_z, vector.m_w};
}

void Vector3WM::SetScaled(const Vector3WM& vector, float scale) {
    m_x = vector.m_x * scale;
    m_y = vector.m_y * scale;
    m_z = vector.m_z * scale;
    m_w = vector.m_w * scale;
}

void Vector3WM::AddScaled(const Vector3WM& vector, float scale) {
    m_x += vector.m_x * scale;
    m_y += vector.m_y * scale;
    m_z += vector.m_z * scale;
    m_w += vector.m_w * scale;
}

float Vector3WM::LengthSquared() const {
    return phDot3(ToVector(*this), ToVector(*this));
}

float Vector3WM::Length() const {
    return phLengthFromSquare(LengthSquared());
}

void Vector3WM::SetNormalized(const Vector3WM& vector) {
    const phVec4 direction = phNormalize3(ToVector(vector));
    *this = {direction.x, direction.y, direction.z, direction.w};
}

void Vector3WM::SetUnit() {
    *this = {};
    m_x = 1.0f;
}

// ─────────────────────────────────────────────────────────────────────────────
// cvCurve
// ─────────────────────────────────────────────────────────────────────────────

template <class T>
cvCurve<T>::cvCurve(const rage::ResourceMap& map) {
    Relocate(m_points, map);
}

template <class T>
cvCurve<T>::~cvCurve() {
    if (m_pointCapacity != 0) {
        rage_free(m_points);
    }
}

template <class T>
void cvCurve<T>::Serialize(rage::datSerialize& stream) {
    stream.UnsignedChar(m_type);
    stream.Bool(m_isLooping);
    rage::datSerializeArray<T, uint16_t> points = {m_points, &m_points, &m_pointCount, m_pointCount};
    SerializeElements(stream, points);
    m_pointCapacity = std::max(m_pointCapacity, m_pointCount);
}

// ─────────────────────────────────────────────────────────────────────────────
// cvCurveNurbs
// ─────────────────────────────────────────────────────────────────────────────

template <class T>
cvCurveNurbs<T>::cvCurveNurbs(const rage::ResourceMap& map) : Base(map) {
    Relocate(m_knotSpans, map);
    Relocate(m_knots, map);
    for (float*& factors : m_factors) {
        Relocate(factors, map);
    }
}

template <class T>
cvCurveNurbs<T>::~cvCurveNurbs() {
    rage_free(m_knotSpans);
    rage_free(m_knots);
    for (float* factors : m_factors) {
        rage_free(factors);
    }
}

/** cvCurveNurbs::SerializeTable @ 0x82237410 | size: 0x70 */
template <class T>
void cvCurveNurbs<T>::SerializeTable(rage::datSerialize& stream, float** table, int count) {
    SerializeNumbers(stream, table, count);
}

template <class T>
void cvCurveNurbs<T>::Serialize(rage::datSerialize& stream) {
    Base::Serialize(stream);
    stream.UnsignedInt(reinterpret_cast<uint32_t&>(m_knotCount));
    SerializeNumbers(stream, &m_knotSpans, m_knotCount);
    SerializeTable(stream, &m_knots, m_knotCount);
    for (float& weight : m_weights) {
        stream.Float(weight);
    }
    for (float& weight : m_derivativeWeights) {
        stream.Float(weight);
    }
    for (float*& factors : m_factors) {
        SerializeTable(stream, &factors, this->m_pointCount - 3);
    }
}

/**
 * cvCurveNurbs_CalcSecondWeight @ 0x822325F8 | size: 0xF8
 *
 * Weight of the second point; `span` is the first of the five knots over
 * which it is not zero.
 */
template <class T>
float cvCurveNurbs<T>::CalcSecondWeight(int span, float t, float* derivative) const {
    const float* const knots = &m_knots[span];
    const float from0 = t - knots[0];
    const float from1 = t - knots[1];
    const float from2 = t - knots[2];
    const float to3 = knots[3] - t;
    const float to4 = knots[4] - t;

    // The three parts one after the other: the result depends on what is rounded before it is added.
    float factor = m_factors[1][span - 1];
    if (derivative != nullptr) {
        *derivative = (rage::RoundedProduct(to3, to3) - from0 * to3 * 2.0f) * factor;
    }
    float weight = rage::RoundedProduct(to3 * to3 * factor, from0);

    factor = m_factors[2][span - 1];
    if (derivative != nullptr) {
        *derivative += ((to4 - from1) * to3 - from1 * to4) * factor;
    }
    weight += factor * from1 * to4 * to3;

    factor = m_factors[3][span - 1];
    if (derivative != nullptr) {
        *derivative += (rage::RoundedProduct(to4, to4) - from2 * to4 * 2.0f) * factor;
    }
    return weight + to4 * to4 * factor * from2;
}

/** cvCurveNurbs_CalcThirdWeight @ 0x822326F0 | size: 0xEC. The same for the third point. */
template <class T>
float cvCurveNurbs<T>::CalcThirdWeight(int span, float t, float* derivative) const {
    const float* const knots = &m_knots[span];
    const float from0 = t - knots[0];
    const float from1 = t - knots[1];
    const float to2 = knots[2] - t;
    const float to3 = knots[3] - t;
    const float to4 = knots[4] - t;

    float factor = m_factors[4][span - 2];
    if (derivative != nullptr) {
        *derivative = (to4 * from1 * 2.0f - from1 * from1) * factor;
    }
    float weight = rage::RoundedProduct(from1 * from1 * factor, to4);

    factor = m_factors[5][span - 2];
    if (derivative != nullptr) {
        *derivative += (to2 * from0 * 2.0f - from0 * from0) * factor;
    }
    weight += from0 * from0 * factor * to2;

    factor = m_factors[6][span - 2];
    if (derivative != nullptr) {
        *derivative += ((to3 * from1 - from1 * from0) + to3 * from0) * factor;
    }
    return weight + factor * to3 * from1 * from0;
}

template <class T>
int cvCurveNurbs<T>::CalcWeights(float t) {
    int last = 3;
    while (!(m_knots[last] <= t && t < m_knots[last + 1])) {
        last++;
    }
    const int first = last - 3;

    const float toEnd = m_knots[last + 1] - t;
    const float firstFactor = m_factors[0][first];
    m_derivativeWeights[0] = firstFactor * toEnd * toEnd * -3.0f;
    m_weights[0] = firstFactor * toEnd * toEnd * toEnd;

    m_weights[1] = CalcSecondWeight(last - 2, t, &m_derivativeWeights[1]);
    m_weights[2] = CalcThirdWeight(last - 1, t, &m_derivativeWeights[2]);

    const float fromStart = t - m_knots[last];
    const float lastFactor = m_factors[7][first];
    m_derivativeWeights[3] = lastFactor * fromStart * fromStart * 3.0f;
    m_weights[3] = lastFactor * fromStart * fromStart * fromStart;
    return last;
}

template <class T>
void cvCurveNurbs<T>::Combine(T* result, const T* points, int last, const float* weights) {
    const T* const used = &points[last - 3];
    result->SetScaled(used[0], weights[0]);
    result->AddScaled(used[1], weights[1]);
    result->AddScaled(used[2], weights[2]);
    result->AddScaled(used[3], weights[3]);
}

template <class T>
float cvCurveNurbs<T>::Evaluate(T* point, int unused, float u, float previousSpeed, T* tangent) {
    const float segmentCount = (float)(uint32_t)GetSegmentCount();
    float t = segmentCount * u;
    if (t < 0.0f) {
        t = 0.0f;
    } else if (t >= segmentCount) {
        t = segmentCount * kBeforeEnd;
    }

    const int last = CalcWeights(t);
    Combine(point, this->m_points, last, m_weights);
    if (tangent != nullptr) {
        Combine(tangent, this->m_points, last, m_derivativeWeights);
        if (tangent->LengthSquared() > kMinLengthSquared) {
            tangent->Normalize();
        } else {
            tangent->SetUnit();
        }
    }

    T derivative;
    Combine(&derivative, this->m_points, last, m_derivativeWeights);
    const float speed = derivative.Length() * segmentCount;
    return previousSpeed > 0.0f ? (speed + previousSpeed) * 0.5f : speed;
}

template <class T>
void cvCurveNurbs<T>::EvaluateDerivative(T* point, int unused, float u, T* derivative, T* tangent) {
    const float t = std::max((float)(uint32_t)GetSegmentCount() * u, 0.0f);
    const int last = CalcWeights(t);
    Combine(point, this->m_points, last, m_weights);

    if (tangent != nullptr && derivative == nullptr) {
        derivative = tangent;
    }
    if (derivative == nullptr) {
        return;
    }
    Combine(derivative, this->m_points, last, m_derivativeWeights);
    if (tangent != nullptr) {
        // As in the original, the length is that of what was in the tangent before.
        if (tangent->LengthSquared() > kMinLengthSquared) {
            tangent->SetNormalized(*derivative);
        } else {
            tangent->SetUnit();
        }
    }
}

template <class T>
void cvCurveNurbs<T>::EvaluateMany(int count, const Base* const* curves, T* points, int unused, float u,
                                   T* const* derivatives) {
    const float t = std::max((float)(uint32_t)GetSegmentCount() * u, 0.0f);
    const int last = CalcWeights(t);
    for (int i = 0; i < count; i++) {
        Combine(&points[i], curves[i]->m_points, last, m_weights);
        if (derivatives[i] != nullptr) {
            Combine(derivatives[i], curves[i]->m_points, last, m_derivativeWeights);
        }
    }
}

/** cvCurveNurbs::Advance @ 0x82236B88 | size: 0x68 */
template <class T>
void cvCurveNurbs<T>::Advance(float distance, float* u, float length) const {
    *u += length > kMinLengthSquared ? distance / length : g_blendCurveOffset;
    if (*u > 1.0f) {
        *u = this->m_isLooping ? 0.0f : 1.0f;
    }
}

/**
 * cvCurveNurbs::Rebuild @ 0x82230D38 | size: 0x10C4
 *
 * The knots are the numbers of the segments. A curve that does not loop has
 * the first and the last one four times, so that it passes through its end
 * points; in a loop the numbers go on before the start and after the end.
 */
template <class T>
void cvCurveNurbs<T>::Rebuild() {
    const int knotSegmentCount = this->m_pointCount - 2;
    const int spanCount = knotSegmentCount - 1;
    m_knotCount = knotSegmentCount + 6;

    rage_free(m_knotSpans);
    rage_free(m_knots);
    m_knotSpans = new uint32_t[(uint32_t)m_knotCount];
    m_knots = new float[(uint32_t)m_knotCount];
    for (float* factors : m_factors) {
        rage_free(factors);
    }
    for (float*& factors : m_factors) {
        factors = new float[(uint32_t)spanCount];
    }

    int knot = 0;
    for (; knot < 3; knot++) {
        m_knotSpans[knot] = 0;
        m_knots[knot] = this->m_isLooping ? (float)(knot - 3) : 0.0f;
    }
    for (int i = 0; i < knotSegmentCount; i++, knot++) {
        m_knotSpans[knot] = i;
        m_knots[knot] = (float)(uint32_t)i;
    }
    for (int i = 0; i < 3; i++, knot++) {
        m_knotSpans[knot] = knotSegmentCount - 1;
        m_knots[knot] = this->m_isLooping ? (float)(uint32_t)(knotSegmentCount + i)
                                          : (float)(uint32_t)(knotSegmentCount - 1);
    }

    for (int i = 0; i < spanCount; i++) {
        // The span lies between k[3] and k[4].
        const float* const k = &m_knots[i];
        m_factors[0][i] = Reciprocal((k[4] - k[1]) * (k[4] - k[2]) * (k[4] - k[3]));
        m_factors[1][i] = Reciprocal((k[4] - k[1]) * (k[4] - k[3]) * (k[4] - k[2]));
        m_factors[2][i] = Reciprocal((k[5] - k[2]) * (k[4] - k[3]) * (k[4] - k[2]));
        m_factors[3][i] = Reciprocal((k[5] - k[3]) * (k[5] - k[2]) * (k[4] - k[3]));
        m_factors[4][i] = Reciprocal((k[6] - k[3]) * (k[5] - k[3]) * (k[4] - k[3]));
        m_factors[5][i] = Reciprocal((k[4] - k[2]) * (k[5] - k[2]) * (k[4] - k[3]));
        m_factors[6][i] = Reciprocal((k[5] - k[2]) * (k[5] - k[3]) * (k[4] - k[3]));
        m_factors[7][i] = Reciprocal((k[6] - k[3]) * (k[5] - k[3]) * (k[4] - k[3]));
    }
}

template <class T>
T cvCurveNurbs<T>::GetPoint(float u) {
    T point;
    cvCurveNurbs::Evaluate(&point, 0, u, 0.0f, nullptr);
    return point;
}

// ─────────────────────────────────────────────────────────────────────────────
// Instances
//
//                        VectorN<30>  VectorN<90>  Vector2WM    Vector3WM
//   ~cvCurve             0x82230460   0x822304D0   0x82236DD0   0x82236D60   (each with the delete)
//   Serialize            0x8222ECE8   0x8222F8A8   0x82235D98   0x822A2AE0
//   cvCurveNurbs(map)    0x82230AE0   0x822323A0   0x822371B8   0x82236F60
//   ~cvCurveNurbs        0x8222EDA0   0x8222F960   0x82235E50   0x82234F88
//     with the delete    0x8222EC48   0x8222EC98   0x82234F38   0x82234EE8   (vtable slot 0)
//   vtable               0x8204ED2C   0x8204ED7C   0x8204EEB8   0x8204EE68   (cvCurve: 0x8204ED54, 0x8204EDA4, 0x8204EEE0, 0x8204EE90)
//   vtable of the WM     0x8204ECDC   0x8204ED04   0x8204EE18   0x8204EE40
//   Serialize            0x8222EE48   0x8222FA08   0x82235EF8   0x82235030
//   Evaluate             0x8222F058   0x8222FC18   0x82236108   0x82235240
//   EvaluateDerivative   0x8222F390   0x8222FF50   0x822364F8   0x822356A8
//   EvaluateMany         0x8222F640   0x82230200   0x82236880   0x82235A38
//   GetPoint             0x8222EBE0   -            -            -
//   SetScaled            0x82231E00   0x82230540   inline       inline
//   AddScaled            0x82231EA0   0x822305E0   inline       inline
//   Length               0x82231F90   0x822306D0   inline       inline
//   LengthSquared        0x82232070   0x822307B0   inline       inline
//   SetNormalized        0x82232130   0x82230870   inline       inline
//   Normalize            0x82232260   0x822309A0   inline       inline
//   the points array     0x822327E0   0x82232B50   0x822374F8   0x822A2C70
//
// cvCurve<Vector3> has ~cvCurve at 0x822A2B98 (with the delete) and the vtable 0x82058A84; its Serialize is that of
// Vector3WM.
//
// The arrays of numbers are read and written by 0x82232A48 and 0x82232940.
// ─────────────────────────────────────────────────────────────────────────────

template struct VectorN<30>;
template struct VectorN<90>;

template class cvCurveNurbsWM<Vector2WM>;
template class cvCurveNurbsWM<Vector3WM>;
template class cvCurveNurbsWM<VectorN<30>>;
template class cvCurveNurbsWM<VectorN<90>>;
template class cvCurveNurbs<VectorN<30>>;
template class cvCurveNurbs<VectorN<90>>;
template class cvCurveNurbs<Vector2WM>;
template class cvCurveNurbs<Vector3WM>;
template class cvCurve<VectorN<30>>;
template class cvCurve<VectorN<90>>;
template class cvCurve<Vector2WM>;
template class cvCurve<Vector3WM>;
template class cvCurve<Vector3>;
