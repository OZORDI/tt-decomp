/**
 * registration_curve.cpp - how a set of similar clips is lined up
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "registration_curve.hpp"

#include "motion_clip.hpp"

#include <new>

extern "C" void rage_DebugLog(const char* format, ...);  // debug output, empty in this build

namespace rage {

namespace {

constexpr int kSearchSteps = 13;

/**
 * Finds where a rising function reaches a value: 13 halvings of [0, 1], then
 * a straight line between the two neighbors.
 */
template <class Function>
float FindParameter(float value, Function&& function) {
    float step = 0.5f;
    uint32_t index = 0;
    for (int i = 0; i < kSearchSteps; i++) {
        const uint32_t next = index | 1;
        if (function((float)next * step) < value) {
            index = next;
        }
        step *= 0.5f;
        index <<= 1;
    }
    const float first = function((float)index * step);
    const float second = function((float)(index | 1) * step);
    return ((value - first) / (second - first) + (float)index) * step;
}

/** @ 0x82237480 | size: 0x78 */
datSerialize& SerializePoint(datSerialize& stream, mfRegistrationTrack::Point& point) {
    for (float& value : point.m_values) {
        stream.Float(value);
    }
    return stream;
}

/** @ 0x82236BF0 | size: 0x9C. Reads an array and, as in the original, drops it. */
void SkipPoints(datSerialize& stream) {
    if (stream.IsLoading()) {
        uint32_t count;
        stream.UnsignedInt(count);
        stream.NewLine();
        for (uint32_t i = 0; i < count; i++) {
            mfRegistrationTrack::Point point;
            SerializePoint(stream, point);
        }
    }
}

/** @ 0x82236C90 | size: 0xD0 */
datSerialize& SerializePoints(datSerialize& stream, std::vector<mfRegistrationTrack::Point>& points) {
    uint32_t count = (uint32_t)points.size();
    stream.UnsignedInt(count);
    stream.NewLine();
    if (stream.IsLoading()) {
        points.resize(count);
    }
    for (uint32_t i = 0; i < count; i++) {
        SerializePoint(stream, points[i]);
    }
    return stream;
}

}  // namespace

/** NormalizeWeights @ 0x82234450 | size: 0x68 */
void NormalizeWeights(std::vector<float>& weights) {
    float sum = 0.0f;
    for (float weight : weights) {
        sum += weight;
    }
    const float scale = 1.0f / sum;
    for (float& weight : weights) {
        weight *= scale;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// mfRegistrationTrack
// ─────────────────────────────────────────────────────────────────────────────

mfRegistrationTrack::mfRegistrationTrack()
    : m_reservedCurve(nullptr), m_clockCurve(nullptr), m_reservedNumber(-1), m_reservedSecondNumber(-1), m_reservedFactor(0.0f) {}

/** mfRegistrationTrack::mfRegistrationTrack @ 0x822349E0 | size: 0xE8 */
mfRegistrationTrack::mfRegistrationTrack(const ResourceMap& map)
    : m_reservedCurve(m_reservedCurve),
      m_clockCurve(m_clockCurve),
      m_reservedNumber(m_reservedNumber),
      m_reservedSecondNumber(m_reservedSecondNumber),
      m_reservedFactor(m_reservedFactor) {
    RelocateObject(m_reservedCurve, map);
    RelocateObject(m_clockCurve, map);
}

/** mfRegistrationTrack::~mfRegistrationTrack @ 0x82234AC8 | size: 0x88 */
mfRegistrationTrack::~mfRegistrationTrack() {
    delete m_reservedCurve;
    delete m_clockCurve;
}

/** mfRegistrationTrack::Serialize @ 0x82234CF0 | size: 0x1F8 */
void mfRegistrationTrack::Serialize(datSerialize& stream) {
    if (m_reservedCurve == nullptr) {
        m_reservedCurve = new cvCurveNurbsWM<Vector3WM>;
    }
    m_reservedCurve->Serialize(stream);
    if (m_clockCurve == nullptr) {
        m_clockCurve = new cvCurveNurbsWM<Vector2WM>;
    }
    m_clockCurve->Serialize(stream);

    bool isPresent = true;
    stream.Bool(isPresent);
    if (stream.IsLoading()) {
        SkipPoints(stream);
        SkipPoints(stream);
    } else {
        SerializePoints(stream, m_firstPoints);
        SerializePoints(stream, m_secondPoints);
    }
    stream.Int(m_reservedNumber);
    stream.Int(m_reservedSecondNumber);
    stream.Float(m_reservedFactor);
}

/** mfRegistrationTrack::FindU @ 0x82234BD0 | size: 0x120 */
float mfRegistrationTrack::FindU(float x) const {
    return FindParameter(x, [this](float u) {
        Vector2WM point;
        m_clockCurve->cvCurveNurbs::Evaluate(&point, 0, u, 0.0f, nullptr);
        return point.m_x;
    });
}

/** mfRegistrationTrack::Find @ 0x82234B50 | size: 0x80 */
mfRegistrationTrack::Position mfRegistrationTrack::Find(float x) const {
    const float u = FindU(x);
    Vector2WM point;
    m_clockCurve->cvCurveNurbs::Evaluate(&point, 0, u, 0.0f, nullptr);
    return {u, point.m_y, point.m_x};
}

// ─────────────────────────────────────────────────────────────────────────────
// mfRegistrationCurveData
// ─────────────────────────────────────────────────────────────────────────────

/** Inline in the original, for example in LocomotionStateMf::Load at 0x820E1A24. */
mfRegistrationCurveData::mfRegistrationCurveData()
    : m_frames(nullptr), m_rootOffsets(nullptr), m_clipCount(0), m_isLooping(false), m_masterClock(nullptr),
      m_masterClockFrames(-1), m_masterClip(-1) {}

/** mfRegistrationCurveData::mfRegistrationCurveData @ 0x8222E0C0 | size: 0x140. The arrays are not kept. */
mfRegistrationCurveData::mfRegistrationCurveData(const ResourceMap& map)
    : m_frames(m_frames), m_rootOffsets(m_rootOffsets), m_masterClock(m_masterClock),
      m_masterClockFrames(m_masterClockFrames),
      m_masterClip(m_masterClip) {
    RelocateObject(m_frames, map);
    RelocateObject(m_rootOffsets, map);
    RelocateObject(m_masterClock, map);
}

/** mfRegistrationCurveData::~mfRegistrationCurveData @ 0x8222E200 | size: 0xB0, deleting destructor @ 0x8222E070 */
mfRegistrationCurveData::~mfRegistrationCurveData() {
    delete m_masterClock;
    delete m_frames;
    delete m_rootOffsets;
}

/** mfRegistrationCurveData::Serialize @ 0x8222E578 | size: 0x2EC */
void mfRegistrationCurveData::Serialize(datSerialize& stream) {
    char tag[] = "REGC";
    int32_t tagSize = sizeof(tag);
    datSerializeText tagField = {tag, tagSize, nullptr, &tagSize};
    SerializeText(stream, tagField);

    int32_t version = 1;
    stream.Label("registrationcurve_version").Int(version);
    int32_t maxClipCount = kMaxRegisteredClips;
    stream.Int(maxClipCount);

    stream.Int(m_clipCount);
    stream.Bool(m_isLooping);
    stream.Int(m_masterClip);

    bool hasTrack = m_masterClock != nullptr;
    stream.Bool(hasTrack);
    if (hasTrack) {
        if (m_masterClock == nullptr) {
            m_masterClock = new mfRegistrationTrack;
        }
        m_masterClock->Serialize(stream);
        stream.Int(m_masterClockFrames);
    }

    if (m_frames == nullptr) {
        m_frames = new cvCurveNurbsWM<mfClipFrames>;
    }
    m_frames->Serialize(stream);
    if (m_rootOffsets == nullptr) {
        m_rootOffsets = new cvCurveNurbsWM<mfRootOffsets>;
    }
    m_rootOffsets->Serialize(stream);
}

/** mfRegistrationCurveData::GetFrames @ 0x8222E2B0 | size: 0x78 */
mfClipFrames mfRegistrationCurveData::GetFrames(float u) const {
    return m_frames->GetPoint(u);
}

/** mfRegistrationCurveData::GetRootOffsets @ 0x8222E328 | size: 0x90 */
mfRootOffsets mfRegistrationCurveData::GetRootOffsets(float u) const {
    return m_rootOffsets->GetPoint(u);
}

/** mfRegistrationCurveData::FindU @ 0x8222E3B8 | size: 0x1C0 */
float mfRegistrationCurveData::FindU(float frame, int clip) const {
    const float lastFrame = m_frames->GetPoint(1.0f)[clip];
    float rounds = 0.0f;
    while (frame > lastFrame) {
        frame -= lastFrame;
        rounds += 1.0f;
    }
    return FindParameter(frame, [this, clip](float u) { return m_frames->GetPoint(u)[clip]; }) + rounds;
}

/** mfRegistrationCurveData::GetStep @ 0x8222E868 | size: 0x1C0 */
float mfRegistrationCurveData::GetStep(float u, float timeStep, const std::vector<float>& weights,
                                       const std::vector<mfMotionClipRAGE*>& clips) const {
    if (u < 0.0f || u > 1.0f) {
        rage_DebugLog("[RSV] currentU (%f) out of expected range.", u);
    }
    std::vector<float> clipWeights = weights;
    NormalizeWeights(clipWeights);

    std::vector<float> steps(m_clipCount, 0.0f);
    const mfClipFrames frames = GetFrames(u);
    for (int i = 0; i < m_clipCount; i++) {
        if (clipWeights[i] <= kMinClipWeight) {
            steps[i] = 0.0f;
            continue;
        }
        const float step = FindU((float)clips[i]->m_frameRate * timeStep + frames[i], i) - u;
        if (step <= 0.0f) {
            rage_DebugLog("[RSV] u must strictly increase");
        }
        steps[i] = step * clipWeights[i];
    }

    float sum = 0.0f;
    for (float step : steps) {
        sum += step;
    }
    return sum;
}

}  // namespace rage
