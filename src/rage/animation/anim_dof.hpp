/**
 * anim_dof.hpp - degrees of freedom of an animation frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A dof (rage::crAnimDof) holds one sampled value: a number, a vector or a
 * rotation. The operations take another dof as their source and ask it for a
 * value of their own kind, so dofs of different kinds can be combined; one
 * without a value of that kind gives zero.
 *
 * Offsets in comments are those of the original 32-bit layout.
 */
#pragma once

#include "rage/animation/anim_channel.hpp"
#include "rage/resource_pointer.hpp"

#include <cstdint>

// Values of crAnimDof::m_type and AnimTrack::m_type that this code tests for.
enum AnimDofType : uint8_t {
    kAnimDofTranslation = 0,
    kAnimDofRotation    = 1,
    kAnimDofMoverTranslation = 5,  // root motion, id 0
    kAnimDofMoverRotation    = 6,
};

/** Which subclass a dof is; also the lower four bits of AnimTrack::m_format. */
enum AnimDofKind : uint8_t {
    kAnimDofVector     = 0,
    kAnimDofQuaternion = 1,
    kAnimDofFloat      = 2,
};

/** A channel in a resource is restored in place, by its own class. Part of 0x8224DFC0. */
namespace rage { void ConstructInResource(crAnimChannel* channel, const rage::ResourceMap& map); }

/** The values of one dof in a clip. */
struct AnimTrack {
    // Lower four bits of m_format: an AnimDofKind. Upper four bits: what m_channels holds.
    enum Format : uint8_t {
        kFormatMask       = 0xF0,
        kOneChannel       = 0x00,  // one channel gives the whole value
        kChannelPerLane   = 0x10,  // three channels for a vector, four for a rotation
        kChannelsWithoutW = 0x20,  // rotations only: w follows from the unit length
    };

    AnimTrack() = default;
    /** Copies the channels as well. Expanded inline. */
    AnimTrack(const AnimTrack& other);
    /** For a track that was loaded as a resource. Part of 0x8224A6D0. */
    explicit AnimTrack(const rage::ResourceMap& map);
    AnimTrack& operator=(const AnimTrack&) = delete;
    ~AnimTrack();
    void Clear();  // @ 0x8224D5B8

    /** A channel for the values; the track itself is not used. */
    crAnimChannel* CreateFloatChannel(const float* values, int count, int skip, float tolerance) const;  // @ 0x8224D850
    // These replace the track by one value for each key frame.
    void SetFloats(uint8_t type, uint16_t id, const atArray<float>& values, float tolerance);
    void SetVectors(uint8_t type, uint16_t id, const atArray<AnimChannelLanes>& values,
                    float tolerance);      // @ 0x8224DA80
    /** Changes the signs of the values. */
    void SetQuaternions(uint8_t type, uint16_t id, atArray<AnimChannelLanes>& values,
                        float tolerance);  // @ 0x8224DB50

    void Serialize(AnimArchive& archive);  // @ 0x8224D670

    int GetFormat() const { return m_format & kFormatMask; }
    int GetKind() const { return m_format & 0x0F; }

    uint8_t                     m_type;      // +0x00
    uint8_t                     m_format;    // +0x01
    uint16_t                    m_id;        // +0x02
    atArray<rage::ResourceOwner<crAnimChannel>> m_channels;  // +0x04  Create @ 0x8224DDE8, Append @ 0x8224DE98
};

namespace rage {

/** rage::crAnimDof (vtable @ 0x82027B44). Slots 1 to 13 are pure virtual there. */
struct crAnimDof {
    /** Leaves the type and the id alone. */
    explicit crAnimDof(AnimDofKind kind) : m_kind(kind) {}
    crAnimDof(AnimDofKind kind, uint8_t type, uint16_t id) : m_kind(kind), m_type(type), m_id(id) {}
    crAnimDof(const crAnimDof&) = default;
    /** For the subclasses: the fields keep the values that were loaded. */
    explicit crAnimDof(const rage::ResourceMap&) : m_kind(m_kind), m_type(m_type), m_id(m_id) {}

    virtual ~crAnimDof() = default;                                  // [0]  @ 0x8216EE20
    /** Turns the memory of a dof that was loaded as a resource into an object again. */
    virtual void RestoreInPlace(const rage::ResourceMap& map) = 0;  // [1]
    /** A copy made with new. */
    virtual crAnimDof* Clone() const = 0;                            // [2]
    /** Size of the object in the original. */
    virtual int GetSize() const = 0;                               // [3]
    /** Reads the value of a track; an unknown format leaves the dof alone. */
    virtual void SampleTrack(float time, const AnimTrack* track) = 0;                 // [4]
    /** Moves the value towards that of a track. */
    virtual void BlendToTrack(float time, const AnimTrack* track, float weight) = 0;  // [5]
    virtual void CopyFrom(const crAnimDof* other) = 0;               // [6]
    /** Moves the value towards another dof's; 0 keeps it, 1 replaces it. */
    virtual void BlendTo(const crAnimDof* other, float weight) = 0;  // [7]
    /** Adds another dof's value times a factor. Rotations are multiplied instead. */
    virtual void AddScaled(const crAnimDof* other, float scale) = 0;  // [8]
    /** Copies the other dof if a value is larger than the limit; see the classes for which. */
    virtual void ReplaceIfLarger(const crAnimDof* other, float limit) = 0;  // [9]
    virtual void Scale(float scale) = 0;                           // [10]
    /** Mirrors the value at the plane x = 0. */
    virtual void MirrorX() = 0;                                    // [11]
    virtual void Swap(crAnimDof* other) = 0;                         // [12]
    /** Zero, or no rotation. */
    virtual void SetToIdentity() = 0;                              // [13]
    virtual const float* GetVector() const;                        // [14] @ 0x820C4688
    virtual const float* GetQuaternion() const;                    // [15] @ 0x820C46C8
    virtual float GetFloat() const { return 0.0f; }                // [16] @ 0x8228CE28
    virtual void SetVector(const float*) {}                        // [17] empty
    virtual void SetQuaternion(const float*) {}                    // [18] empty
    virtual void SetFloat(float) {}                                // [19] empty

    int GetKind() const { return m_kind; }

    uint8_t         : 4;  // +0x04  never set
    uint8_t  m_kind : 4;   //        an AnimDofKind
    uint8_t  m_type;  // +0x05
    uint16_t m_id;    // +0x06  usually of a bone
};

/** rage::crAnimDofVector3 (vtable @ 0x82027B9C) */
struct crAnimDofVector3 : crAnimDof {
    crAnimDofVector3() : crAnimDof(kAnimDofVector) {}
    crAnimDofVector3(uint8_t type, uint16_t id) : crAnimDof(kAnimDofVector, type, id) {}
    explicit crAnimDofVector3(const rage::ResourceMap& map) : crAnimDof(map) {}

    void RestoreInPlace(const rage::ResourceMap& map) override;             // [1]  @ 0x8224C7E0
    crAnimDof* Clone() const override;                                        // [2]  @ 0x820C46F0
    int GetSize() const override { return 0x20; }                           // [3]  @ 0x820C4BE8
    void SampleTrack(float time, const AnimTrack* track) override;    // [4]  @ 0x820C47A0
    void BlendToTrack(float time, const AnimTrack* track, float weight) override;  // [5] @ 0x820C47B0
    void CopyFrom(const crAnimDof* other) override;                           // [6]  @ 0x820C4850
    void BlendTo(const crAnimDof* other, float weight) override;              // [7]  @ 0x820C4898
    void AddScaled(const crAnimDof* other, float scale) override;             // [8]  @ 0x820C4948
    /** Compares the length of its own value. */
    void ReplaceIfLarger(const crAnimDof* other, float limit) override;       // [9]  @ 0x820C49D0
    void Scale(float scale) override;                                       // [10] @ 0x820C4A38
    void MirrorX() override;                                                // [11] @ 0x820C4A60
    void Swap(crAnimDof* other) override;                                     // [12] @ 0x820C4A78
    void SetToIdentity() override;                                          // [13] @ 0x820C4AF8
    const float* GetVector() const override { return m_value; }             // [14] @ 0x823D8CD0
    void SetVector(const float* value) override;                            // [17] @ 0x820C4B10

    alignas(16) float m_value[4];  // +0x10  the fourth lane is carried along
};

/** rage::crAnimDofQuaternion (vtable @ 0x82027BF4) */
struct crAnimDofQuaternion : crAnimDof {
    crAnimDofQuaternion() : crAnimDof(kAnimDofQuaternion) {}
    crAnimDofQuaternion(uint8_t type, uint16_t id) : crAnimDof(kAnimDofQuaternion, type, id) {}
    explicit crAnimDofQuaternion(const rage::ResourceMap& map) : crAnimDof(map) {}

    void RestoreInPlace(const rage::ResourceMap& map) override;             // [1]  @ 0x8224C7C8
    crAnimDof* Clone() const override;                                        // [2]  @ 0x820C4B20
    int GetSize() const override { return 0x20; }                           // [3]  @ 0x820C4BE8
    void SampleTrack(float time, const AnimTrack* track) override;    // [4]  @ 0x820C4BF0
    void BlendToTrack(float time, const AnimTrack* track, float weight) override;  // [5] @ 0x820C4C00
    void CopyFrom(const crAnimDof* other) override;                           // [6]  @ 0x820C4D30
    void BlendTo(const crAnimDof* other, float weight) override;              // [7]  @ 0x820C4D80
    /** Follows its own rotation by the other one with its angle scaled. */
    void AddScaled(const crAnimDof* other, float scale) override;             // [8]  @ 0x820C4EC8
    /** Compares the angle of its own rotation. */
    void ReplaceIfLarger(const crAnimDof* other, float limit) override;       // [9]  @ 0x820C5120
    void Scale(float scale) override;                                       // [10] @ 0x820C51A0
    void MirrorX() override;                                                // [11] @ 0x820C51A8
    void Swap(crAnimDof* other) override;                                     // [12] @ 0x820C5220
    void SetToIdentity() override;                                          // [13] @ 0x820C52B0
    const float* GetQuaternion() const override { return m_value; }         // [15] @ 0x823D8CD0
    void SetQuaternion(const float* value) override;                        // [18] @ 0x820C52D8
    /** Declared only here and in the class of the numbers: the base and the vectors have no such function. No caller is known. */
    virtual int GetClassKind() const { return kAnimDofQuaternion; }         // [20] @ 0x8210CBD0

    alignas(16) float m_value[4];  // +0x10  x, y, z, w
};

/** rage::crAnimDofFloat (vtable @ 0x82036884) */
struct crAnimDofFloat : crAnimDof {
    crAnimDofFloat() : crAnimDof(kAnimDofFloat) {}
    crAnimDofFloat(uint8_t type, uint16_t id) : crAnimDof(kAnimDofFloat, type, id) {}
    explicit crAnimDofFloat(const rage::ResourceMap& map) : crAnimDof(map), m_value(m_value) {}

    void RestoreInPlace(const rage::ResourceMap& map) override;             // [1]  @ 0x8224C7F8
    crAnimDof* Clone() const override;                                        // [2]  @ 0x8216EA78
    int GetSize() const override { return 0x0C; }                           // [3]  @ 0x8216EB20
    void SampleTrack(float time, const AnimTrack* track) override;    // [4]  @ 0x8216EB28
    void BlendToTrack(float time, const AnimTrack* track, float weight) override;  // [5] @ 0x8216EB58
    void CopyFrom(const crAnimDof* other) override;                           // [6]  @ 0x8216EBF0
    void BlendTo(const crAnimDof* other, float weight) override;              // [7]  @ 0x8216EC30
    void AddScaled(const crAnimDof* other, float scale) override;             // [8]  @ 0x8216ECA8
    /** Compares the value of the other dof. */
    void ReplaceIfLarger(const crAnimDof* other, float limit) override;       // [9]  @ 0x8216ED00
    void Scale(float scale) override { m_value *= scale; }                  // [10] @ 0x8216ED80
    void MirrorX() override {}                                              // [11] empty
    void Swap(crAnimDof* other) override;                                     // [12] @ 0x8216ED90
    void SetToIdentity() override { m_value = 0.0f; }                       // [13] @ 0x8216EE00
    float GetFloat() const override { return m_value; }                     // [16] @ 0x8216EE10
    void SetFloat(float value) override { m_value = value; }                // [19] @ 0x8216EE18
    /** See crAnimDofQuaternion. */
    virtual int GetClassKind() const { return kAnimDofFloat; }              // [20] @ 0x8210CC08

    float m_value;  // +0x08
};

}  // namespace rage

using rage::crAnimDof;
using rage::crAnimDofVector3;
using rage::crAnimDofQuaternion;
using rage::crAnimDofFloat;
