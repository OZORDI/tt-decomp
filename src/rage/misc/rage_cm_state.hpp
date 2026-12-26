/**
 * rage_cm_state.hpp — operators that branch, keep state or query the physics level.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * In the class comments a, b and c are the first three ports. "@" comments give the original vtable or function. The
 * class names come from the binary (RTTI); names of methods and of the shared base classes are descriptive.
 */
#pragma once

#include "rage_cm_base.hpp"
#include "rage/time_manager.hpp"


namespace rage {

// ── Branching (rage_cm_branch.cpp) ───────────────────────────────────────────────────────────────────────────────────
//
// Each class exists for N = 2..6 choices. The original instantiations of a class differ only in N.

// Passes on the port that Operator::Select picks. The output type is that of the first choice's value port. The original's
// tables have no entry for Select, and every operator has getters of its own.
template <class Operator, int NumPorts>
class cmSelector : public cmNaryOperator<NumPorts> {
public:
    void EvaluatePointer(void** ppOut) override { *ppOut = GetSelected().GetPointer(); }
    void EvaluateVector(cmVec4* pOut) override { *pOut = GetSelected().GetVector(); }
    void EvaluateBool(bool* pOut) override { *pOut = GetSelected().GetBool(); }
    void EvaluateFloat(float* pOut) override { *pOut = GetSelected().GetFloat(); }
    void EvaluateInteger(int32_t* pOut) override { *pOut = GetSelected().GetInt(); }

private:
    const cmNodePort& GetSelected() const { return static_cast<const Operator*>(this)->Select(); }
};

// Ports: N pairs of (bool condition, value), then a default. Value of the first true condition.
// vtables @ 0x820557FC, 0x82055854, 0x820558AC, 0x82055904, 0x8205595C
template <int N>
class cmCond : public cmSelector<cmCond<N>, 2 * N + 1> {
public:
    void RegisterPorts() override;  // @ 0x8226CC98
    const cmNodePort& Select() const;
};

/** The comparison of cmLookup. */
struct cmCmp_less_equal {
    bool operator()(float a, float b) const { return a <= b; }
};

// Ports: float input, N pairs of (float key, value), then a default. Value of the first key that is not below the input.
// vtables @ 0x820559B4, 0x82055A0C, 0x82055A64, 0x82055ABC, 0x82055B14
template <int N, class Compare>
class cmLookup : public cmSelector<cmLookup<N, Compare>, 2 * N + 2> {
public:
    void RegisterPorts() override;  // @ 0x8226D840
    const cmNodePort& Select() const;
};

// Ports: int input, N pairs of (int key, value), then a default. Value of the first key that equals the input.
// vtables @ 0x82055B6C, 0x82055BC4, 0x82055C1C, 0x82055C74, 0x82055CCC
template <int N>
class cmSwitch : public cmSelector<cmSwitch<N>, 2 * N + 2> {
public:
    void RegisterPorts() override;  // @ 0x8226D840
    const cmNodePort& Select() const;
};

// Ports: float input, then N points (float x, float or vector y) in ascending x. Piecewise curve through the points,
// constant outside them. Operator::Ease shapes the way from one point to the next.
template <class Operator, int N>
class cmRemap : public cmNaryOperator<2 * N + 1> {
public:
    // The three getters without a result are empty here: they do not report an error as those of cmEvaluatedOperator do.
    void EvaluatePointer(void** /*ppOut*/) override {}
    void EvaluateBool(bool* /*pOut*/) override {}
    void EvaluateInteger(int32_t* /*pOut*/) override {}
    void EvaluateVector(cmVec4* pOut) override;
    void EvaluateFloat(float* pOut) override;
    void RegisterPorts() override;  // @ 0x8226D840
};

// Straight lines between the points.
// vtables @ 0x82055D24, 0x82055D7C, 0x82055DD4, 0x82055E2C, 0x82055E84
template <int N>
class cmLinearRemap : public cmRemap<cmLinearRemap<N>, N> {
public:
    static float Ease(float t) { return t; }
};

// Eased with cmEaseInOut between the points.
// vtables @ 0x82055EDC, 0x82055F34, 0x82055F8C, 0x82055FE4, 0x8205603C
template <int N>
class cmSmoothRemap : public cmRemap<cmSmoothRemap<N>, N> {
public:
    static float Ease(float t) { return cmEaseInOut(t); }
};

// ── State (rage_cm_state.cpp) ────────────────────────────────────────────────────────────────────────────────────────

/** cmDifferential — a scaled by the time step. It keeps no state. vtable @ 0x82054884 */
class cmDifferential : public cmUnaryOperator {
public:
    void EvaluateVector(cmVec4* pOut) override;  // @ 0x82277E78
    void EvaluateFloat(float* pOut) override;  // @ 0x82277E28
    void RegisterPorts() override;          // @ 0x822628E0
};

/**
 * cmBufferedOperator — operator that computes into m_pState and publishes it to m_pOutput, which the getters read.
 * The machine calls Update on every operator and then CommitState, so all of them see the previous frame's outputs.
 *
 * Ports is the class with the ports. Function addresses are for one, two and three of them. Nothing frees the values of the one- and two-port classes: their
 * destructor (0x8227CBA0) is that of a class without members. The three-port classes (the approaches) free theirs, and
 * only override the vector and float getters.
 */
template <class Ports>
class cmBufferedOperator : public Ports {
public:
    cmValue* m_pState = nullptr;   // +0x10 + 8 for each port
    cmValue* m_pOutput = nullptr;  // +0x14 + 8 for each port

    void EvaluatePointer(void** ppOut) override;               // @ 0x82271340, 0x82271640
    void EvaluateVector(cmVec4* pOut) override;                // @ 0x822712A0, 0x822715A0, 0x82278D20
    void EvaluateBool(bool* pOut) override;                    // @ 0x822712F0, 0x822715F0
    void EvaluateFloat(float* pOut) override;                  // @ 0x82271250, 0x82271550, 0x82278CD0
    void EvaluateInteger(int32_t* pOut) override;              // @ 0x82271340, 0x82271640
    void Start() override;                                     // @ 0x82271188, 0x82271468, 0x82278AE0
    void TransformState(const Matrix34* pMatrix) override;   // @ 0x822711C8, 0x822714C8, 0x82278B40
    void CommitState() override;                               // @ 0x82271218, 0x82271518, 0x82278C98
    void AllocateState() override;                             // @ 0x822710B0, 0x82271390
};

/** cmRefreshableOperator — cmBufferedOperator with one port. */
class cmRefreshableOperator : public cmBufferedOperator<cmUnaryOperator> {};

/** cmRefreshableInitOperator — cmBufferedOperator with two ports; the first one is the value to start with. */
class cmRefreshableInitOperator : public cmBufferedOperator<cmBinaryOperator> {};

/** cmMemory — b as it was on the previous update; a before the first one. vtable @ 0x820548DC */
class cmMemory : public cmRefreshableInitOperator {
public:
    void Update() override { m_pState->SetFromPort(m_aPorts[1]); }  // @ 0x82278158
    void RegisterPorts() override;                                  // @ 0x82262960
};

/** cmIntegrate — a plus the integral of b over time. vtable @ 0x82054934 */
class cmIntegrate : public cmRefreshableInitOperator {
public:
    void Update() override;         // @ 0x82278420
    void RegisterPorts() override;  // @ 0x82262A60
};

/** cmIntegrate0 — integral of a over time, from zero. vtable @ 0x8205498C */
class cmIntegrate0 : public cmRefreshableOperator {
public:
    void Update() override;         // @ 0x82278510
    void RegisterPorts() override;  // @ 0x822628E0
};

/** cmTimer — common part of the timers of duration a: elapsed / a as a float, elapsed >= a as a bool. */
class cmTimer : public cmRefreshableOperator {
public:
    bool  m_useTimeScale;      // +0x20  false: advance by g_timeManager.m_realFrameTime
    float m_elapsed = 0.0f;    // +0x24

    void Start() override;     // @ 0x822785E0
    void Update() override;    // @ 0x82278630

protected:
    explicit cmTimer(bool useTimeScale) : m_useTimeScale(useTimeScale) {}
};

/** cmNormalizedTimer — elapsed time as a fraction of a, not clamped. vtable @ 0x82052DA4 */
class cmNormalizedTimer : public cmTimer {
public:
    cmNormalizedTimer() : cmTimer(true) {}
    void RegisterPorts() override;  // @ 0x822623F8
};

/** cmAlarmTimer — true once a seconds have passed. vtable @ 0x82052DFC */
class cmAlarmTimer : public cmTimer {
public:
    cmAlarmTimer() : cmTimer(true) {}
    void RegisterPorts() override;  // @ 0x82262AE0
};

/** cmUnwarpedNormalizedTimer — cmNormalizedTimer that ignores the time scale. vtable @ 0x82052E54 */
class cmUnwarpedNormalizedTimer : public cmTimer {
public:
    cmUnwarpedNormalizedTimer() : cmTimer(false) {}
    void RegisterPorts() override;  // @ 0x822623F8
};

/** cmUnwarpedAlarmTimer — cmAlarmTimer that ignores the time scale. vtable @ 0x82052EAC */
class cmUnwarpedAlarmTimer : public cmTimer {
public:
    cmUnwarpedAlarmTimer() : cmTimer(false) {}
    void RegisterPorts() override;  // @ 0x82262AE0
};

/** cmResettableTimer — cmNormalizedTimer that restarts while b is true. vtable @ 0x82056954 */
class cmResettableTimer : public cmRefreshableInitOperator {
public:
    float m_elapsed = 0.0f;  // +0x28

    void Start() override;          // @ 0x822786F8
    void Update() override;         // @ 0x82278730
    void RegisterPorts() override;  // @ 0x82277988
};

/** cmPreviousValueOperator — operator that also remembers its input from the last update. */
class cmPreviousValueOperator : public cmRefreshableOperator {
public:
    cmValue* m_pPrevious = nullptr;   // +0x20  has the input's type; not freed either
    bool     m_isFirstUpdate;         // +0x24  set by Start

    void Start() override;          // @ 0x82278018
    void AllocateState() override;  // @ 0x82278168
};

/** cmChanged — true on an update where a (int, bool or pointer) differs from the last one. vtable @ 0x820567F4 */
class cmChanged : public cmPreviousValueOperator {
public:
    cmChanged() { m_isFirstUpdate = true; }
    void Update() override;         // @ 0x82277EF0
    void RegisterPorts() override;  // @ 0x822778B8
};

/** cmTurnsOn — true on an update where the bool a became true. vtable @ 0x8205684C */
class cmTurnsOn : public cmPreviousValueOperator {
public:
    cmTurnsOn() { m_isFirstUpdate = true; }
    void Update() override;         // @ 0x82278068
    void RegisterPorts() override;  // @ 0x82277948
};

/** cmTurnsOff — true on an update where the bool a became false. vtable @ 0x820568A4 */
class cmTurnsOff : public cmPreviousValueOperator {
public:
    cmTurnsOff() { m_isFirstUpdate = true; }
    void Update() override;         // @ 0x822780E0
    void RegisterPorts() override;  // @ 0x82277948
};

/** cmDifferentiate — rate of change of a; zero on the first update. vtable @ 0x820568FC */
class cmDifferentiate : public cmPreviousValueOperator {
public:
    void Start() override;                                    // @ 0x82278220
    void TransformState(const Matrix34* pMatrix) override;  // @ 0x82278270
    void Update() override;                                   // @ 0x822782D0
    void RegisterPorts() override;                            // @ 0x822628E0
};

/** cmCapture — value that a had when the operator started. vtable @ 0x820569AC */
class cmCapture : public cmUnaryOperator {
public:
    cmValue* m_pCaptured = nullptr;  // +0x18  not freed either

    void EvaluatePointer(void** ppOut) override;              // @ 0x822789C8
    void EvaluateVector(cmVec4* pOut) override;               // @ 0x82278928
    void EvaluateBool(bool* pOut) override;                   // @ 0x82278978
    void EvaluateFloat(float* pOut) override;                 // @ 0x822788D8
    void EvaluateInteger(int32_t* pOut) override;             // @ 0x822789C8
    void Start() override;                                    // @ 0x82278880
    void TransformState(const Matrix34* pMatrix) override;  // @ 0x822788C8
    void RegisterPorts() override;                            // @ 0x822779C8
    void AllocateState() override;                            // @ 0x822787F8
};

// ── Approaches (rage_cm_approach.cpp) ────────────────────────────────────────────────────────────────────────────────
//
// Ports: a = initial value, b = target, c = rate per second (cmApproach2: duration in seconds).

/**
 * cmApproachOperator — moves at a constant rate; floats and vectors. vtable @ 0x82056A04
 * Its deleting destructor (0x8226CC20) is also that of the power, angle and pause approaches: it sets this vtable.
 */
class cmApproachOperator : public cmBufferedOperator<cmNaryOperator<3>> {
public:
    ~cmApproachOperator() override {
        delete m_pState;
        delete m_pOutput;
    }

    // Empty in the original: an approach has no value of these types.
    void EvaluatePointer(void** /*ppOut*/) override {}
    void EvaluateBool(bool* /*pOut*/) override {}
    void EvaluateInteger(int32_t* /*pOut*/) override {}
    void AllocateState() override;  // @ 0x82278A18
    void Update() override;         // @ 0x82278B90
    void RegisterPorts() override;  // @ 0x82262B20

    /** The value being moved. No caller is known, so the name is ours. cmApproach2 has it too. */
    virtual cmValue* GetState() const { return m_pState; }  // [19] @ 0x82135B18, shared code
};

/** cmPowerApproach — moves at c * distance^0.75 per second. vtable @ 0x820549E4 */
class cmPowerApproach : public cmApproachOperator {
public:
    void Update() override;  // @ 0x82278D70
};

/** cmAngleLinearApproach — cmApproachOperator along the shorter arc. vtable @ 0x82054A3C */
class cmAngleLinearApproach : public cmApproachOperator {
public:
    void Update() override;         // @ 0x82278F10
    void RegisterPorts() override;  // @ 0x82262620
};

/** cmAnglePowerApproach — cmPowerApproach along the shorter arc. vtable @ 0x82054A94 */
class cmAnglePowerApproach : public cmApproachOperator {
public:
    void Update() override;         // @ 0x82278E58
    void RegisterPorts() override;  // @ 0x82262620
};

/**
 * cmPauseApproach — follows a at once while the condition of the class holds. Afterwards it waits for b seconds and then
 * approaches a at rate c. The update works on floats only, although RegisterPorts also accepts a vector.
 */
class cmPauseApproach : public cmApproachOperator {
public:
    float m_pauseLeft;  // +0x30  set by Start

    void Start() override;          // @ 0x822791B8
    void RegisterPorts() override;  // @ 0x82262B98

protected:
    /** The three updates are this function with shouldFollow(input, current) expanded inline. */
    template <class Condition>
    void UpdateWith(Condition shouldFollow);
};

/** cmMinPauseApproach — follows a downwards. vtable @ 0x82054AEC */
class cmMinPauseApproach : public cmPauseApproach {
public:
    void Update() override;  // @ 0x82278FE8
};

/** cmMaxPauseApproach — follows a upwards. vtable @ 0x82054B44 */
class cmMaxPauseApproach : public cmPauseApproach {
public:
    void Update() override;  // @ 0x822790D0
};

/** cmExpandPauseApproach — follows a away from zero, on the same side of it. vtable @ 0x82054B9C */
class cmExpandPauseApproach : public cmPauseApproach {
public:
    void Update() override;  // @ 0x822791C8
};

/**
 * cmApproach2 — eases from the value a had at the start to b over c seconds. vtable @ 0x82056A5C
 */
class cmApproach2 : public cmNaryOperator<3> {
public:
    enum EaseType : int32_t { kLinear = 0, kEaseIn = 1, kEaseOut = 2, kEaseInOut = 3 };

    cmValue* m_pStartValue = nullptr;  // +0x28
    float    m_time = 0.0f;            // +0x2C  0 to 1
    EaseType m_ease;                   // +0x30
    bool     m_isAngle;                // +0x34

    cmApproach2(EaseType ease, bool isAngle) : m_ease(ease), m_isAngle(isAngle) {}
    ~cmApproach2() override { delete m_pStartValue; }         // deleting destructor @ 0x822792D8
    void EvaluateVector(cmVec4* pOut) override;               // @ 0x82279568
    void EvaluateFloat(float* pOut) override;                 // @ 0x82279608
    void Start() override;                                    // @ 0x822793C8
    void TransformState(const Matrix34* pMatrix) override;  // @ 0x82279418
    void Update() override;                                   // @ 0x82279428
    void RegisterPorts() override;                            // @ 0x82262B20
    void AllocateState() override;                            // @ 0x82279348
    virtual cmValue* GetState() const { return m_pStartValue; }  // [19] @ 0x82135B18, as in cmApproachOperator

private:
    float GetEasedTime() const;  // @ 0x822794A8
};

// ── Probes (rage_cm_probe.cpp) ───────────────────────────────────────────────────────────────────────────────────────

/**
 * cmProbe — a query against the physics level and its cached result. Several probe operators can share one.
 */
struct cmProbe {
    enum Shape : int32_t { kNoShape = 0, kSegment = 1, kSweptSphere = 2, kSphere = 3 };

    // The first 0x50 bytes are what the level writes (phSegmentHit).
    const void* m_pHitInstance = nullptr;  // +0x00  null when nothing was hit
    cmVec4      m_position = {};           // +0x10
    cmVec4      m_normal = {};             // +0x20
    float       m_t = 0.0f;                // +0x30  0 at the start of a segment, 1 at its end
    float       m_depth = 0.0f;            // +0x34
    int32_t     m_materialId = 0;          // +0x38
    int32_t     m_reservedAfterMaterial = -1;  // +0x3C  never read, purpose unknown
    uint16_t    m_part = 0xFFFF;           // +0x40
    uint16_t    m_feature = 0;             // +0x42
    uint8_t     m_startsOutside = 0;       // +0x44
    uint16_t    m_compositePart = 0;       // +0x46
    uint8_t     m_paddingAfterCompositePart[8];  // +0x48
    cmNodePort  m_start;                   // +0x50
    cmNodePort  m_end;                     // +0x58
    cmNodePort  m_radius;                  // +0x60
    Shape       m_shape = kNoShape;        // +0x68
    uint32_t    m_typeFlags = 0;           // +0x6C  types of instances that count, see rage::phLevel
    bool        m_hit;                     // +0x70  set by Query
    bool        m_evaluated = false;       // +0x71

    // Runs the query unless its result is already known.
    void Evaluate() {
        if (!m_evaluated) {
            Query();
            m_evaluated = true;
        }
    }

private:
    void Query();  // @ 0x822796F0
};

/** cmProbeOperator — base of the operators that report on a probe. vtable @ 0x82052B94 */
class cmProbeOperator : public cmNaryOperator<0> {
public:
    cmProbe* m_pProbe = nullptr;  // +0x0C
};

/** cmHitProbe — whether the probe hit anything. vtable @ 0x82052BEC */
class cmHitProbe : public cmProbeOperator {
public:
    void EvaluateBool(bool* pOut) override;  // @ 0x82279878
    void RegisterPorts() override;      // @ 0x82262278
};

/** cmPositionProbe — position of the hit. vtable @ 0x82052C44 */
class cmPositionProbe : public cmProbeOperator {
public:
    void EvaluateVector(cmVec4* pOut) override;  // @ 0x822798E0
    void RegisterPorts() override;          // @ 0x82262288
};

/** cmNormalProbe — surface normal at the hit. vtable @ 0x82052C9C */
class cmNormalProbe : public cmProbeOperator {
public:
    void EvaluateVector(cmVec4* pOut) override;  // @ 0x82279940
    void RegisterPorts() override;          // @ 0x82262288
};

/** cmDepthProbe — depth of the hit. vtable @ 0x82052CF4 */
class cmDepthProbe : public cmProbeOperator {
public:
    void EvaluateFloat(float* pOut) override;  // @ 0x822799A0
    void RegisterPorts() override;        // @ 0x82262298
};

/** cmMaterialProbe — whether the hit surface has the named material. vtable @ 0x82052D4C */
class cmMaterialProbe : public cmProbeOperator {
public:
    const char* m_pMaterialName = "";  // +0x10

    void EvaluateBool(bool* pOut) override;  // @ 0x82279A08
    void RegisterPorts() override;      // @ 0x82262278
};

}  // namespace rage
