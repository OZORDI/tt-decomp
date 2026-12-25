/**
 * cv_curve.hpp - curves through any number of dimensions
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * cvCurveNurbs is a cubic B-spline with the point type as parameter. The class
 * names, the template and its arguments are from the type information of the
 * image: Vector2WM, Vector3WM, VectorN<30> and VectorN<90>; Vector3 only for the base class.
 *
 * Offsets are those of the original 32-bit layout; pointers are native.
 */
#pragma once

#include "rage/data/resource_map.hpp"
#include "rage/io/fiSerialize.hpp"

#include <cstdint>

/** A vector with N components. */
template <int N>
struct VectorN {
    float m_values[N] = {};

    float operator[](int index) const { return m_values[index]; }
    float& operator[](int index) { return m_values[index]; }

    void SetScaled(const VectorN& vector, float scale);
    void AddScaled(const VectorN& vector, float scale);
    float Length() const;
    float LengthSquared() const;
    /** Vectors that are too short become zero. */
    void SetNormalized(const VectorN& vector);
    void Normalize();
    /** The first axis: what replaces a tangent without a direction. */
    void SetUnit();
};

/** Two components. "WM" is part of the original name; its meaning is not known. */
struct Vector2WM {
    float m_x;  // +0x00
    float m_y;  // +0x04

    void SetScaled(const Vector2WM& vector, float scale);
    void AddScaled(const Vector2WM& vector, float scale);
    float Length() const;
    float LengthSquared() const;
    void SetNormalized(const Vector2WM& vector);
    void Normalize() { SetNormalized(*this); }
    void SetUnit();
};
static_assert(sizeof(Vector2WM) == 8, "Vector2WM");

/** Three components in a vector register; the fourth one is carried along. */
struct alignas(16) Vector3WM {
    float m_x;  // +0x00
    float m_y;  // +0x04
    float m_z;  // +0x08
    float m_w;  // +0x0C

    void SetScaled(const Vector3WM& vector, float scale);
    void AddScaled(const Vector3WM& vector, float scale);
    float Length() const;
    float LengthSquared() const;
    void SetNormalized(const Vector3WM& vector);
    void Normalize() { SetNormalized(*this); }
    void SetUnit();
};
static_assert(sizeof(Vector3WM) == 16, "Vector3WM");

namespace rage {

/** The usual vector: the point type of the curves of a phBoundRibbon. */
struct alignas(16) Vector3 {
    float m_x = 0.0f;  // +0x00
    float m_y = 0.0f;  // +0x04
    float m_z = 0.0f;  // +0x08
    float m_w = 0.0f;  // +0x0C
};

}  // namespace rage

using rage::Vector3;
static_assert(sizeof(Vector3) == 16, "Vector3");

/** Base class of the curves. */
template <class T>
class cvCurve {
public:
    cvCurve() : m_type(0), m_isLooping(false), m_points(nullptr), m_pointCount(0), m_pointCapacity(0) {}
    /** Keeps the fields as they were loaded and corrects the pointer. */
    explicit cvCurve(const rage::ResourceMap& map);
    cvCurve(const cvCurve&) = delete;
    cvCurve& operator=(const cvCurve&) = delete;

    virtual ~cvCurve();                                                                  // [0]
    virtual void Serialize(rage::datSerialize& stream);                                  // [1]
    virtual float Evaluate(T* point, int unused, float u, float previousSpeed, T* tangent) { return 0.0f; }  // [2] @ 0x8228CE28
    virtual void EvaluateDerivative(T* point, int unused, float u, T* derivative, T* tangent) {}                // [3]
    virtual void EvaluateMany(int count, const cvCurve* const* curves, T* points, int unused, float u,
                              T* const* derivatives) {}                                  // [4]
    virtual void Advance(float distance, float* u, float length) const {}                // [5]
    /** Empty in the game; named after its only caller, cvCurve_Load, which reads the points next. */
    virtual void BeforeLoadPoints() {}                                                   // [6]
    virtual void Rebuild() {}                                                            // [7]

    uint8_t  m_type;                  // +0x04  0, or 1 for cvCurveNurbs; part of the file
    bool     m_isLooping;             // +0x05
    T*       m_points;                // +0x08
    uint16_t m_pointCount;            // +0x0C
    uint16_t m_pointCapacity;         // +0x0E  0: the points are not owned
};

/**
 * A cubic B-spline. The parameter u runs from 0 to 1 over the whole curve;
 * inside, t = u * number of segments is compared with the knots.
 *
 * Evaluating a curve stores the weights of the four points in the curve.
 */
template <class T>
class cvCurveNurbs : public cvCurve<T> {
public:
    using Base = cvCurve<T>;
    static constexpr int kOrder = 4;

    cvCurveNurbs()
        : m_knotCount(0), m_knotSpans(nullptr), m_knots(nullptr), m_weights(), m_derivativeWeights(), m_factors() {
        this->m_type = 1;
    }
    /** Keeps the fields as they were loaded and corrects the pointers. */
    explicit cvCurveNurbs(const rage::ResourceMap& map);
    ~cvCurveNurbs() override;                                                            // [0]
    void Serialize(rage::datSerialize& stream) override;                                 // [1]

    /**
     * The point at u, and with a tangent its direction. Returns the speed
     * |dp/du|, averaged with previousSpeed if that is above 0.
     */
    float Evaluate(T* point, int unused, float u, float previousSpeed, T* tangent) override;            // [2]

    /** The point, the derivative with respect to t and its direction. Either of the last two may be nullptr. */
    void EvaluateDerivative(T* point, int unused, float u, T* derivative, T* tangent) override;         // [3]

    /** Evaluates curves that all have the knots of this one. Any of the derivatives may be nullptr. */
    void EvaluateMany(int count, const Base* const* curves, T* points, int unused, float u,
                      T* const* derivatives) override;                                   // [4]

    /** Moves u by a distance along a curve of this length; at the end it stops or starts again. @ 0x82236B88 */
    void Advance(float distance, float* u, float length) const override;                 // [5]
    void BeforeLoadPoints() override {}                                                  // [6]

    /** Makes the knots and the factors after the points have changed. @ 0x8222F8A0, 0x82230D38 */
    void Rebuild() override;                                                             // [7]

    T GetPoint(float u);

    int32_t   m_knotCount;                           // +0x10
    uint32_t* m_knotSpans;                           // +0x14  first point of the span at a knot
    float*    m_knots;                               // +0x18
    float     m_weights[kOrder];                     // +0x1C  of the points, from the last evaluation
    float     m_derivativeWeights[kOrder];           // +0x2C
    float*    m_factors[8];                          // +0x3C  1 / products of knot distances, per span

protected:
    int GetSegmentCount() const { return m_knotCount - 7; }

    /** Finds the span of t and stores the weights of its points. Returns the last of the four points. */
    int CalcWeights(float t);

private:
    void SerializeTable(rage::datSerialize& stream, float** table, int count);           // @ 0x82237410
    float CalcSecondWeight(int span, float t, float* derivative) const;                  // @ 0x822325F8
    float CalcThirdWeight(int span, float t, float* derivative) const;                   // @ 0x822326F0
    /** The four points up to `last`, each times its weight. */
    static void Combine(T* result, const T* points, int last, const float* weights);
};

/**
 * The class of all curves in the game. What it adds is not known:
 * every method is the same.
 */
template <class T>
class cvCurveNurbsWM : public cvCurveNurbs<T> {
public:
    using cvCurveNurbs<T>::cvCurveNurbs;
};
