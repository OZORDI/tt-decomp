/**
 * anim_channel.hpp - channels: how the tracks of an animation clip store their values
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A channel gives a value for any time, counted in key frames. The kinds
 * differ in how much memory the keys take. AnimTrack::SetVectors and its
 * neighbors look for the smallest one that is exact enough.
 */
#pragma once

#include "rage/at_array.hpp"
#include "rage/data/resource_map.hpp"

#include <cstdint>

struct fiStream;

/** Reads or writes the fields of a binary clip file. The numbers in it are little-endian. */
struct AnimArchive {
    uint16_t     m_isLoading;  // +0x00  only the lowest bit counts
    uint16_t     m_version;    // +0x02
    fiStream* m_stream;     // +0x04

    bool IsLoading() const { return (m_isLoading & 1) != 0; }  // @ 0x82244D18
    bool IsStoring() const { return !IsLoading(); }            // @ 0x8224D588

    void Byte(uint8_t& value);
    void Short(uint16_t& value);      // @ 0x82244D38
    void Int(uint32_t& value);
    void Float(float& value);
    void Vector(float* value);        // @ 0x82244DB8  three lanes
    void Quaternion(float* value);    // @ 0x82244EA0
};

namespace rage {

/** rage::crAnimChannel (vtable @ 0x8204F724). A class answers only the calls for its own kind of value. */
struct crAnimChannel {
    enum Type : uint8_t {
        kRawFloat         = 1,
        kRawVector        = 2,
        kRawQuaternion    = 3,
        kStaticFloat      = 4,
        kCurveFloat       = 5,
        kQuantizeFloat    = 6,
        kRawInt           = 7,
        kRawBool          = 8,
        kStaticQuaternion = 9,
    };

    /** A new channel without values; nullptr for an unknown type. @ 0x82244FC8 */
    static crAnimChannel* Create(uint8_t type);

    /** Turns the memory of a channel that was loaded as a resource into an object again. @ 0x82245278 */
    static void Restore(crAnimChannel* channel, const rage::ResourceMap& map);

    explicit crAnimChannel(Type type) : m_type(type) {}
    crAnimChannel(const crAnimChannel&) = default;
    /** For the subclasses: the fields keep the values that were loaded. */
    explicit crAnimChannel(const rage::ResourceMap&) : m_reservedBeforeType(m_reservedBeforeType), m_type(m_type), m_reservedAfterType(m_reservedAfterType) {}
    /** For the subclasses with arrays, when they are restored: the type is cleared. */
    crAnimChannel() : m_reservedBeforeType(0), m_type(0), m_reservedAfterType(m_reservedAfterType) {}
    crAnimChannel& operator=(const crAnimChannel&) = delete;

    virtual ~crAnimChannel() = default;                            // [0]  @ 0x82244040
    /** Restore for a channel whose class is known. */
    virtual void RestoreInPlace(const rage::ResourceMap& map) = 0;  // [1]
    /** A copy made with new. */
    virtual crAnimChannel* Clone() const = 0;                      // [2]

    virtual void GetVector(float /*time*/, float* /*out*/) const {}      // [3]
    virtual void GetQuaternion(float /*time*/, float* /*out*/) const {}  // [4]
    virtual void GetFloat(float /*time*/, float* /*out*/) const {}       // [5]
    virtual void GetInt(float /*time*/, int32_t* /*out*/) const {}       // [6]
    virtual void GetBool(float /*time*/, bool* /*out*/) const {}         // [7]

    // Each of these stores one value per key frame. They return false when this
    // kind of channel cannot do so with an error below the tolerance.
    /** skip is the number of floats between two values. */
    virtual bool SetFloats(const float* /*values*/, int /*count*/, int /*skip*/, float /*tolerance*/) {  // [8]
        return false;
    }
    virtual bool SetVectors(const float* /*values*/, int /*count*/, float /*tolerance*/) { return false; }      // [9]
    virtual bool SetQuaternions(const float* /*values*/, int /*count*/, float /*tolerance*/) { return false; }  // [10]
    virtual bool SetInts(const int32_t* /*values*/, int /*count*/) { return false; }  // [11]
    virtual bool SetBools(const bool* /*values*/, int /*count*/) { return false; }    // [12]

    /** About how many bytes the channel takes. */
    virtual int GetSize() const { return 0; }                    // [13]
    virtual void Serialize(AnimArchive& /*archive*/) {}          // [14]

    uint8_t  m_reservedBeforeType;  // +0x04  neither these nor the type are part of a file
    uint8_t  m_type;   // +0x05  Type; 0 in resources
    uint16_t m_reservedAfterType;  // +0x06
};

}  // namespace rage

using rage::crAnimChannel;

/** One value per key frame: the common part of the raw channels. */
template <class T>
struct AnimChannelRaw : crAnimChannel {
    explicit AnimChannelRaw(Type type) : crAnimChannel(type) {}
    AnimChannelRaw(const AnimChannelRaw&) = default;
    explicit AnimChannelRaw(const rage::ResourceMap& map) : m_values(map) {}

    atArray<T> m_values;  // +0x08
};

struct alignas(16) AnimChannelLanes {
    float m_lanes[4];
};

namespace rage {

/** rage::crAnimChannelRawFloat (vtable @ 0x8204F76C) */
struct crAnimChannelRawFloat : AnimChannelRaw<float> {
    crAnimChannelRawFloat() : AnimChannelRaw(kRawFloat) {}
    crAnimChannelRawFloat(const crAnimChannelRawFloat&) = default;
    explicit crAnimChannelRawFloat(const rage::ResourceMap& map) : AnimChannelRaw(map) {}

    ~crAnimChannelRawFloat() override = default;                         // [0]  @ 0x82244180
    void RestoreInPlace(const rage::ResourceMap& map) override;        // [1]  @ 0x822454C8
    crAnimChannel* Clone() const override;                               // [2]  @ 0x82244088
    void GetFloat(float time, float* out) const override;              // [5]  @ 0x82245520
    bool SetFloats(const float* values, int count, int skip, float tolerance) override;  // [8] @ 0x82245650
    int GetSize() const override { return (m_values.GetCount() + 4) * 4; }  // [13] @ 0x822461F8
    void Serialize(AnimArchive& archive) override;                     // [14] @ 0x82245758
};

/** rage::crAnimChannelRawVector3 (vtable @ 0x8204F7B4) */
struct crAnimChannelRawVector3 : AnimChannelRaw<AnimChannelLanes> {
    crAnimChannelRawVector3() : AnimChannelRaw(kRawVector) {}
    crAnimChannelRawVector3(const crAnimChannelRawVector3&) = default;
    explicit crAnimChannelRawVector3(const rage::ResourceMap& map) : AnimChannelRaw(map) {}

    ~crAnimChannelRawVector3() override = default;                        // [0]  @ 0x822442A8
    void RestoreInPlace(const rage::ResourceMap& map) override;        // [1]  @ 0x82245820
    crAnimChannel* Clone() const override;                               // [2]  @ 0x822441F8
    /** The fourth lane is left alone between two key frames. */
    void GetVector(float time, float* out) const override;             // [3]  @ 0x82245878
    bool SetVectors(const float* values, int count, float tolerance) override;  // [9] @ 0x822459E0
    int GetSize() const override { return (m_values.GetCount() + 1) * 16; }  // [13] @ 0x82246018
    void Serialize(AnimArchive& archive) override;                     // [14] @ 0x82245A58
};

/** rage::crAnimChannelRawQuaternion (vtable @ 0x8204F7FC). Copies are made by 0x82244410. */
struct crAnimChannelRawQuaternion : AnimChannelRaw<AnimChannelLanes> {
    crAnimChannelRawQuaternion() : AnimChannelRaw(kRawQuaternion) {}
    crAnimChannelRawQuaternion(const crAnimChannelRawQuaternion&) = default;
    explicit crAnimChannelRawQuaternion(const rage::ResourceMap& map) : AnimChannelRaw(map) {}

    ~crAnimChannelRawQuaternion() override = default;                    // [0]  @ 0x82244398
    void RestoreInPlace(const rage::ResourceMap& map) override;        // [1]  @ 0x82245AF0
    crAnimChannel* Clone() const override;                               // [2]  @ 0x82244320
    void GetQuaternion(float time, float* out) const override;         // [4]  @ 0x82245B48
    bool SetQuaternions(const float* values, int count, float tolerance) override;  // [10] @ 0x82245CD8
    int GetSize() const override { return (m_values.GetCount() + 1) * 16; }  // [13] @ 0x82246018
    void Serialize(AnimArchive& archive) override;                     // [14] @ 0x82246028
};

/** rage::crAnimChannelRawInt (vtable @ 0x8204F844) */
struct crAnimChannelRawInt : AnimChannelRaw<int32_t> {
    crAnimChannelRawInt() : AnimChannelRaw(kRawInt) {}
    crAnimChannelRawInt(const crAnimChannelRawInt&) = default;
    explicit crAnimChannelRawInt(const rage::ResourceMap& map) : AnimChannelRaw(map) {}

    ~crAnimChannelRawInt() override = default;                           // [0]  @ 0x822445A8
    void RestoreInPlace(const rage::ResourceMap& map) override;        // [1]  @ 0x822460C0
    crAnimChannel* Clone() const override;                               // [2]  @ 0x822444F8
    void GetInt(float time, int32_t* out) const override;              // [6]  @ 0x82246118
    bool SetInts(const int32_t* values, int count) override;           // [11] @ 0x82246180
    int GetSize() const override { return (m_values.GetCount() + 4) * 4; }  // [13] @ 0x822461F8
    void Serialize(AnimArchive& archive) override;                     // [14] @ 0x82245758
};

/** rage::crAnimChannelRawBool (vtable @ 0x8204F88C). Eight key frames per byte. 0x82247C98 sets the size of its array. */
struct crAnimChannelRawBool : AnimChannelRaw<uint8_t> {
    crAnimChannelRawBool() : AnimChannelRaw(kRawBool) {}
    crAnimChannelRawBool(const crAnimChannelRawBool&) = default;
    explicit crAnimChannelRawBool(const rage::ResourceMap& map) : AnimChannelRaw(map) {}

    ~crAnimChannelRawBool() override = default;                          // [0]  @ 0x82244710
    void RestoreInPlace(const rage::ResourceMap& map) override;        // [1]  @ 0x82246208
    crAnimChannel* Clone() const override;                               // [2]  @ 0x82244620
    void GetBool(float time, bool* out) const override;                // [7]  @ 0x82246260
    bool SetBools(const bool* values, int count) override;             // [12] @ 0x822462C8
    int GetSize() const override { return m_values.GetCount() + 16; }     // [13] @ 0x822464A0
    void Serialize(AnimArchive& archive) override;                     // [14] @ 0x822464B0
};

/** rage::crAnimChannelStaticFloat (vtable @ 0x8204F8D4): the same value for every key frame. */
struct crAnimChannelStaticFloat : crAnimChannel {
    crAnimChannelStaticFloat() : crAnimChannel(kStaticFloat) {}
    crAnimChannelStaticFloat(const crAnimChannelStaticFloat&) = default;
    explicit crAnimChannelStaticFloat(const rage::ResourceMap& map) : crAnimChannel(map), m_value(m_value) {}

    void RestoreInPlace(const rage::ResourceMap& map) override;        // [1]  @ 0x82246578
    crAnimChannel* Clone() const override;                               // [2]  @ 0x82244788
    void GetFloat(float /*time*/, float* out) const override { *out = m_value; }  // [5] @ 0x82246590
    bool SetFloats(const float* values, int count, int skip, float tolerance) override;  // [8] @ 0x822465A0
    int GetSize() const override { return 0x0C; }                      // [13] @ 0x8216EB20
    void Serialize(AnimArchive& archive) override;                     // [14] @ 0x82246600

    float m_value;  // +0x08
};

/** rage::crAnimChannelStaticQuaternion (vtable @ 0x8204F91C) */
struct crAnimChannelStaticQuaternion : crAnimChannel {
    crAnimChannelStaticQuaternion() : crAnimChannel(kStaticQuaternion) {}
    crAnimChannelStaticQuaternion(const crAnimChannelStaticQuaternion&) = default;
    explicit crAnimChannelStaticQuaternion(const rage::ResourceMap& map) : crAnimChannel(map), m_value(m_value) {}

    void RestoreInPlace(const rage::ResourceMap& map) override;        // [1]  @ 0x82246640
    crAnimChannel* Clone() const override;                               // [2]  @ 0x82244830
    void GetQuaternion(float time, float* out) const override;         // [4]  @ 0x82246658
    bool SetQuaternions(const float* values, int count, float tolerance) override;  // [10] @ 0x82246670
    int GetSize() const override { return 0x20; }                      // [13] @ 0x820C4BE8
    void Serialize(AnimArchive& archive) override;                     // [14] @ 0x82246720

    AnimChannelLanes m_value;  // +0x10
};

}  // namespace rage

using rage::crAnimChannelRawFloat;
using rage::crAnimChannelRawVector3;
using rage::crAnimChannelRawQuaternion;
using rage::crAnimChannelRawInt;
using rage::crAnimChannelRawBool;
using rage::crAnimChannelStaticFloat;
using rage::crAnimChannelStaticQuaternion;

/** A polynomial for the key frames up to m_lastFrame. */
struct AnimCurveSegment {
    AnimCurveSegment() = default;
    AnimCurveSegment(const AnimCurveSegment&) = delete;
    ~AnimCurveSegment() { delete[] m_coefficients; }
    /** The target has no coefficients yet: they are not deleted. @ 0x822476B0 */
    void operator=(const AnimCurveSegment& other);

    void Serialize(AnimArchive& archive);  // @ 0x82247768

    uint16_t m_lastFrame = 0;           // +0x00
    uint8_t  m_degree = 0;              // +0x02
    uint8_t  m_reservedAfterDegree = 0;  // +0x03  copied, but not in files; purpose unknown
    float*   m_coefficients = nullptr;  // +0x04  m_degree + 1, the highest power first
};

namespace rage {

/** rage::crAnimChannelCurveFloat (vtable @ 0x8204F964): polynomials, scaled to the range of the values. */
struct crAnimChannelCurveFloat : crAnimChannel {
    crAnimChannelCurveFloat() : crAnimChannel(kCurveFloat) {}
    crAnimChannelCurveFloat(const crAnimChannelCurveFloat&) = default;
    explicit crAnimChannelCurveFloat(const rage::ResourceMap& map);      // @ 0x82246740

    ~crAnimChannelCurveFloat() override = default;                       // [0]  @ 0x822449B8
    void RestoreInPlace(const rage::ResourceMap& map) override;        // [1]  @ 0x82246730
    crAnimChannel* Clone() const override;                               // [2]  @ 0x822448F8
    void GetFloat(float time, float* out) const override;              // [5]  @ 0x822467F8
    /** Refuses a tolerance of 0. */
    bool SetFloats(const float* values, int count, int skip, float tolerance) override;  // [8] @ 0x82246938
    int GetSize() const override;                                      // [13] @ 0x82247560
    void Serialize(AnimArchive& archive) override;                     // [14] @ 0x822475A0

    // Copies of the array's members: copy constructor 0x82247F28, allocation 0x82247DA8, resize 0x82247C98,
    // destructor of the elements 0x82247D00.
    atArray<AnimCurveSegment> m_segments;  // +0x08
    float                           m_scale;     // +0x10
    float                           m_offset;    // +0x14

private:
    struct SegmentList;

    // Neither of them uses the channel.
    bool Fit(const float* values, int first, int last, int degree, float* coefficients);          // @ 0x822470D8
    bool FitSegments(const float* values, int first, int last, float tolerance, SegmentList* segments);  // @ 0x82246CB0
};

/** rage::crAnimChannelQuantizeFloat (vtable @ 0x8204F9AC): 16 bits per key frame. Copies are made by 0x82244B18. */
struct crAnimChannelQuantizeFloat : crAnimChannel {
    crAnimChannelQuantizeFloat() : crAnimChannel(kQuantizeFloat) {}
    crAnimChannelQuantizeFloat(const crAnimChannelQuantizeFloat&) = default;
    explicit crAnimChannelQuantizeFloat(const rage::ResourceMap& map)
        : m_values(map), m_scale(m_scale), m_offset(m_offset) {}

    ~crAnimChannelQuantizeFloat() override = default;                    // [0]  @ 0x82244AA0
    void RestoreInPlace(const rage::ResourceMap& map) override;        // [1]  @ 0x82247888
    crAnimChannel* Clone() const override;                               // [2]  @ 0x82244A28
    void GetFloat(float time, float* out) const override;              // [5]  @ 0x822478E0
    /** Refuses a tolerance that is smaller than one step of a range of 1; the range of the values does not matter. */
    bool SetFloats(const float* values, int count, int skip, float tolerance) override;  // [8] @ 0x822479B0
    int GetSize() const override { return (m_values.GetCount() + 6) * 2; }  // [13] @ 0x82247B00
    void Serialize(AnimArchive& archive) override;                     // [14] @ 0x82247B10

    /** The value of a key frame; one outside gives the first or the last. @ 0x82244CB8 */
    float GetKey(int frame) const;

    atArray<uint16_t> m_values;  // +0x08
    float                   m_scale;   // +0x10
    float                   m_offset;  // +0x14
};

}  // namespace rage

using rage::crAnimChannelCurveFloat;
using rage::crAnimChannelQuantizeFloat;

// ── Shared by the two source files ──────────────────────────────────────────

/** Frames closer to a key frame than this get its value. */
constexpr float kAnimKeyBefore = 0.001f;  // @ 0x8202D168
constexpr float kAnimKeyAfter  = 0.999f;  // @ 0x82079C48

/** A time as key frame and distance to the next. Expanded inline. */
struct AnimKeyTime {
    explicit AnimKeyTime(float time);

    /** Whether the value lies between two key frames; else m_frame is the right one. */
    bool IsBetweenKeys() const { return m_fraction > kAnimKeyBefore; }

    int   m_frame;
    float m_fraction;  // 0 when time is so close to the next key frame that m_frame is that one
};

/** Index of the array element for a key frame. Expanded inline. */
inline int AnimKeyIndex(int frame, int count) {
    return frame < 0 ? 0 : frame > count - 1 ? count - 1 : frame;
}
