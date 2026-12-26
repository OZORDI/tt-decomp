/**
 * motion_clip.hpp - clips of the motion framework and the skeletons that play them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The motion framework ("mf") blends several similar clips at once, such as
 * walks into different directions. See registration_curve.hpp for how they
 * are kept in step and registered_playback.hpp for the playing.
 *
 * Offsets are those of the original 32-bit layout; pointers are native.
 */
#pragma once

#include "rage/animation/motion_clip_factory.hpp"
#include "rage/animation/motion_points.hpp"
#include "rage/animation/anim_frame.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace rage {

struct ResourceMap;

/** A std::string, which takes 0x18 bytes in the original. */
struct mfName {
    /** Takes the characters from `first` up to `last`: std::string::assign, 0x8222CFA8 in the original. */
    void Set(const char* first, const char* last);

    std::string m_text;
    uint8_t     m_paddingAfterText[0x0C];
};

/** A clip and some measures of it. Vtable @ 0x82059FE0. */
class mfMotionClip {
public:
    explicit mfMotionClip(int id);
    /** For an object that was loaded as a resource. @ 0x822DF348 */
    explicit mfMotionClip(const ResourceMap& map);

    virtual int GetPointCount() const = 0;                     // [0]  points that GetPoints adds
    virtual int GetBoneCount() const = 0;                      // [1]
    virtual int GetPoints(mfPointCloud* points, int frame) = 0;  // [2]  returns the number of bones
    virtual ~mfMotionClip();                                   // [3] @ 0x822DF2F8 (body 0x822DF238)

    float GetFirstTime() const { return static_cast<float>(m_firstFrame) / static_cast<float>(m_frameRate); }
    float GetLength() const {
        return static_cast<float>(m_lastFrame) / static_cast<float>(m_frameRate) - GetFirstTime();
    }

    uint8_t                   m_paddingAtStart[0x0C];         // +0x04
    float                     m_travel = 0.0f;                // +0x10  how far the root bone gets over the ground
    float                     m_stepTravel = 0.0f;            // +0x14  a tenth of that
    float                     m_turn = 0.0f;                  // +0x18  a tenth of the angles by which its path bends
    int32_t                   m_cycleCount = 1;               // +0x1C  number of rounds of the pose
    int32_t                   m_id;                           // +0x20
    int32_t                   m_frameRate = 0;                // +0x24
    int32_t                   m_firstFrame = 0;               // +0x28
    int32_t                   m_lastFrame = 0;                // +0x2C
    bool                      m_reservedFlag = false;         // +0x30  purpose unknown
    std::vector<mfPointCloud> m_clouds;                       // +0x34
    mfBox                     m_reservedBoxAfterClouds;       // +0x40  purpose unknown
    mfBox                     m_reservedBoxBeforeValues;      // +0x60  purpose unknown
    std::vector<uint32_t>     m_reservedValues;               // +0x80  only freed here; type of the elements unknown
    mfName                    m_name;                         // +0x8C  of the animation
    mfName                    m_reservedName;                 // +0xA4  purpose unknown
    uint8_t                   m_paddingAfterReservedName[4];  // +0xBC
};

/** A clip that is a RAGE animation. Vtable @ 0x8205A074. */
class mfMotionClipRAGE : public mfMotionClip {
public:
    explicit mfMotionClipRAGE(int id);                         // @ 0x822DF910
    /** For an object that was loaded as a resource. Only in 0x82232F18. */
    explicit mfMotionClipRAGE(const ResourceMap& map)
        : mfMotionClip(map),
          m_hierarchy(m_hierarchy),
          m_animation(m_animation),
          m_frame(map),
          m_time(m_time),
          m_interpolates(m_interpolates),
          m_isBorrowed(m_isBorrowed),
          m_isLowerBody(m_isLowerBody),
          m_reservedRootValues(RestoreVector(m_reservedRootValues, map)) {
        Relocate(m_hierarchy, map);
        Relocate(m_animation, map);
    }

    int GetPointCount() const override;                        // [0] @ 0x822E02B0
    int GetBoneCount() const override;                         // [1] @ 0x822E02C8
    int GetPoints(mfPointCloud* points, int frame) override;   // [2] @ 0x822E02E0
    ~mfMotionClipRAGE() override;                              // [3] @ 0x822DFA98 (body 0x822DFAE8)

    /** Takes over an animation. False for one that loops, which is not supported. @ 0x822DFBB0 */
    bool Init(crAnimation* animation, mfHierarchyRAGE* hierarchy, int frameRate, int unused);

    /** Samples the pose into m_frame. The time counts from the first frame. @ 0x822E0458 */
    void SetTime(float time);
    /** The matrix of the mover at a frame, which counts from the first one. @ 0x822E05D0 */
    mfMatrix GetMoverMatrix(float frame) const;
    /** The same for the root. @ 0x822E06B0 */
    mfMatrix GetRootMatrix(float frame) const;

    mfHierarchyRAGE*     m_hierarchy = nullptr;     // +0xC0
    crAnimation*            m_animation = nullptr;     // +0xC4  counted reference
    crAnimFrame            m_frame;                   // +0xC8  the pose at m_time
    float                m_time = 0.0f;             // +0xD8
    bool                 m_interpolates = true;     // +0xDC  otherwise SetTime rounds to a whole frame
    bool                 m_isBorrowed = false;      // +0xDD  m_animation is not released
    bool                 m_isLowerBody = false;     // +0xDE  GetPoints only takes hips and legs
    mfMatrix             m_displacement;            // +0xE0  root of the first frame relative to the last
    std::vector<uint32_t> m_reservedRootValues;     // +0x120  only freed here, purpose unknown
    uint32_t             m_paddingAfterRootValues;  // +0x12C
    float                m_reservedMatrix[4][4];    // +0x130  only cleared, purpose unknown

private:
    void Measure();             // @ 0x822DFD20
    int CountPoseTurns();       // @ 0x822DF6E8
};

/** Plays something on a skeleton of its own. Vtable @ 0x8205A054. */
class mfAnimationController {
public:
    explicit mfAnimationController(crSkeletonData* bones);
    explicit mfAnimationController(const ResourceMap& map) : m_skeleton(map) {}
    mfAnimationController(const mfAnimationController&) = delete;

    virtual ~mfAnimationController();                 // [0] @ 0x822DF638 (body 0x822DF5D8)
    virtual void ApplyFrame(const crAnimFrame* frame);  // [1] @ 0x822E1118
    virtual void Start() = 0;                         // [2]
    virtual void Update(float timeStep) = 0;          // [3]
    virtual float GetLength() const = 0;              // [4]
    virtual crAnimFrame* GetFrame() = 0;                // [5]

    AnimSkeleton m_skeleton;  // +0x04
};

/** Plays one clip over and over. Vtable @ 0x8205A08C. */
class mfNativeAnimationController : public mfAnimationController {
public:
    explicit mfNativeAnimationController(mfMotionClipRAGE* clip);  // @ 0x822E0CF0
    /** For an object that was loaded as a resource. Only in 0x8222AF98. */
    explicit mfNativeAnimationController(const ResourceMap& map) : mfAnimationController(map) {
        Relocate(m_clip, map);
    }

    ~mfNativeAnimationController() override = default;  // [0] @ 0x822DF688
    void Start() override;                              // [2] @ 0x822E0D60
    void Update(float timeStep) override;               // [3] @ 0x822E0DC8
    float GetLength() const override;                   // [4] @ 0x822E0FB0
    crAnimFrame* GetFrame() override;                     // [5] @ 0x822E1010

    mfMotionClipRAGE* m_clip;  // +0x2C
};

}  // namespace rage
