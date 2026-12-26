/**
 * registration_curve.hpp - how a set of similar clips is lined up
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A registration curve maps a common parameter u to a frame of every clip, so
 * that the feet of all clips are in the same phase, and to an offset for the
 * root of every clip. u runs from 0 to 1.
 *
 * Offsets are those of the original 32-bit layout; pointers are native.
 *
 * Copies of the standard library that the motion files made in the original:
 * - std::vector of 4 bytes: allocation 0x820E76D8; constructors 0x8222EA28
 *   (count and value), 0x8222EAB0 (copy); assignment 0x8222D150; resize
 *   0x820E7298, 0x822330F0; insert 0x820E7740, 0x820E7838, 0x8222D278,
 *   0x8222D7E8; erase 0x822331A8; copy of a range 0x8222DD78.
 * - std::vector of 12 bytes: resize 0x82236E40; insert 0x82237618, 0x822377E8.
 * - std::vector of 32 bytes: insert 0x82234210.
 * - std::vector of 64 bytes: resize 0x8222CD98; insert 0x8222D958, 0x8222DAF0;
 *   copy of a range 0x8222DDD0.
 * - std::vector of vectors: destructor 0x8222EB58; comparison of iterators
 *   0x82234330.
 * - std::string: storage 0x8222CEB8; constructors 0x8222CF40, 0x8222D480;
 *   assignment 0x8222CFA8; append 0x8222D5E8.
 * The three pointers of a vector in a resource are moved by 0x8222CCF8, which
 * is part of the constructors that take a ResourceMap.
 */
#pragma once

#include "rage/curve/cv_curve.hpp"

#include <cstdint>
#include <vector>

namespace rage {

class mfMotionClipRAGE;

constexpr int kMaxRegisteredClips = 30;
constexpr float kMinClipWeight = 1.1920929e-07f;  // clips below this are left out

using mfClipFrames = VectorN<kMaxRegisteredClips>;       // a frame per clip
using mfRootOffsets = VectorN<3 * kMaxRegisteredClips>;  // heading, x and z per clip

/**
 * The master clock, which some sets have besides their clips. The 2D curve
 * leads from a frame of the master clip to a frame of the clock, which goes on
 * counting from round to round. The use of the rest is not known: no curve of
 * the game has been seen with a clock. The name of the struct is made up.
 */
struct mfRegistrationTrack {
    struct Point {
        float m_values[3];
    };
    struct Position {
        float m_u;
        float m_y;
        float m_x;
    };

    mfRegistrationTrack();
    /** For an object that was loaded as a resource. @ 0x822349E0 */
    explicit mfRegistrationTrack(const ResourceMap& map);
    ~mfRegistrationTrack();                          // @ 0x82234AC8

    void Serialize(datSerialize& stream);            // @ 0x82234CF0
    /** The u where the first component of the 2D curve is x. The curve must rise. */
    float FindU(float x) const;                      // @ 0x82234BD0
    /** That u and the point there. */
    Position Find(float x) const;                    // @ 0x82234B50

    cvCurveNurbsWM<Vector3WM>* m_reservedCurve;         // +0x00  purpose unknown
    cvCurveNurbsWM<Vector2WM>* m_clockCurve;            // +0x04  the 2D curve; named by its use
    std::vector<Point>         m_firstPoints;           // +0x08  only in the files, which skip them
    std::vector<Point>         m_secondPoints;          // +0x14  the same
    int32_t                    m_reservedNumber;        // +0x20  only read from the file, purpose unknown
    int32_t                    m_reservedSecondNumber;  // +0x24  the same
    float                      m_reservedFactor;        // +0x28  the same
};

/** Vtable @ 0x8204ECD0. */
class mfRegistrationCurveData {
public:
    /** Between two values of u the event is on. */
    struct Event {
        int32_t m_id;    // +0x00
        float   m_begin;  // +0x04
        float   m_end;    // +0x08
    };

    mfRegistrationCurveData();
    /** For an object that was loaded as a resource. @ 0x8222E0C0 */
    explicit mfRegistrationCurveData(const ResourceMap& map);
    virtual ~mfRegistrationCurveData();              // [0] @ 0x8222E070 (body 0x8222E200)

    void Serialize(datSerialize& stream);            // @ 0x8222E578

    mfClipFrames GetFrames(float u) const;           // @ 0x8222E2B0
    mfRootOffsets GetRootOffsets(float u) const;     // @ 0x8222E328

    /** The u at which a clip is at a frame. Frames after the end are in the next rounds of the loop. */
    float FindU(float frame, int clip) const;        // @ 0x8222E3B8

    /** How far u moves in a time, as the weighted average of what each clip would do. */
    float GetStep(float u, float timeStep, const std::vector<float>& weights,
                  const std::vector<mfMotionClipRAGE*>& clips) const;                    // @ 0x8222E868

    cvCurveNurbsWM<mfClipFrames>*  m_frames;                    // +0x04
    cvCurveNurbsWM<mfRootOffsets>* m_rootOffsets;               // +0x08
    uint32_t                       m_reservedAfterRootOffsets;  // +0x0C  not set by the constructor, purpose unknown
    std::vector<uint64_t>          m_reservedValues;            // +0x10  8 bytes each; only freed here, purpose unknown
    int32_t                        m_clipCount;                 // +0x1C  set by Serialize
    bool                           m_isLooping;                 // +0x20  set by Serialize
    mfRegistrationTrack*           m_masterClock;               // +0x24  optional
    int32_t                        m_masterClockFrames;         // +0x28  frames in a round of the master clock
    int32_t                        m_masterClip;                // +0x2C
    std::vector<Event>             m_events;                    // +0x30
};

/** Divides the weights by their sum. @ 0x82234450 */
void NormalizeWeights(std::vector<float>& weights);

}  // namespace rage
