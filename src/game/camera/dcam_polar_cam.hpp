/**
 * dcam_polar_cam.hpp — Debug camera that orbits a target
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <cstdint>

#include "game/pong_controls.hpp"
#include "rage/io_mapper.hpp"
#include "rage/misc/rage_cm_types.hpp"

struct dcamSphere {
    rage::cmVec4 m_center;  // +0x00
    float        m_radius;  // +0x10
};

namespace rage {

/** What the debug cameras have in common.  [vtable @ 0x82056E68] */
class dcamCam {
public:
    virtual ~dcamCam() = default;                                                     // [0]
    virtual void LookAt(const rage::cmVec4* pPosition, const rage::cmVec4* pTarget) = 0;  // [1]
    virtual void OnReservedBeforeUpdate() {}                                          // [2] no caller found, purpose unknown
    virtual bool Update(float deltaTime) = 0;                                         // [3]
    virtual void Reset() = 0;                                                         // [4]
    virtual rage::Matrix34* GetMatrix() = 0;                                        // [5]
    virtual void SetMatrix(const rage::Matrix34* pMatrix) = 0;                      // [6]
    virtual void FrameSphere(const dcamSphere* pSphere) = 0;                          // [7]
    virtual void DrawHelp(int x, int y, float opacity) = 0;                           // [8]
    virtual void DrawTitle(int x, int y, float opacity);                              // [9]  @ 0x8227DD98
    virtual const char* GetName() const = 0;                                          // [10]
    virtual void OnReservedAfterDraw() {}                                             // [11] no caller found, purpose unknown
    virtual void OnReservedLast() {}                                                  // [12] no caller found, purpose unknown

    uint8_t             m_paddingAtStart[0x0C];  // +0x04
    bool                m_zUp;             // +0x10  z is up instead of y
    uint8_t             m_paddingAfterZUp[0x0F];
    rage::cmVec4        m_reservedAxis;    // +0x20  (0, 1, 0, 0); nothing reads it, purpose unknown
};

/**
 * dcamPolarCam — vtable @ 0x82056E04, 0x450 bytes.
 */
class dcamPolarCam : public dcamCam {
public:
    dcamPolarCam();                                                                   // @ 0x8227DFD8
    ~dcamPolarCam() override = default;                                               // [0]  @ 0x8227E148
    void LookAt(const rage::cmVec4* pPosition, const rage::cmVec4* pTarget) override;  // [1]  @ 0x823F6FA0
    bool Update(float deltaTime) override;                                            // [3]  @ 0x823F7700
    /** dcamPolarCam::Reset @ 0x823F7110 */
    void Reset() override { SetPolar(m_defaultTarget, m_defaultDistance, m_defaultAzimuth, m_defaultIncline); }  // [4]
    rage::Matrix34* GetMatrix() override { return &m_matrix; }                      // [5]  @ 0x8227E1A0
    void SetMatrix(const rage::Matrix34* pMatrix) override;                         // [6]  @ 0x8227E1A8
    void FrameSphere(const dcamSphere* pSphere) override;                             // [7]  @ 0x823F77D0
    void DrawHelp(int x, int y, float opacity) override;                              // [8]  @ 0x823F7B08
    const char* GetName() const override { return "Polar Cam"; }                      // [10] @ 0x8227E190

    void SetPolar(const rage::cmVec4& target, float distance, float azimuth, float incline);  // @ 0x823F6920

    bool                m_acceptsInput;    // +0x30
    float               m_distance;        // +0x34  the camera looks along -z from here to the target
    float               m_azimuth;         // +0x38
    float               m_followAzimuth;   // +0x3C  azimuth taken from m_pFollowAxis
    float               m_incline;         // +0x40
    float               m_moveSpeed;       // +0x44
    float               m_turnSpeed;       // +0x48
    float               m_followRate;      // +0x4C
    rage::cmVec4        m_target;          // +0x50
    const rage::cmVec4* m_pTrackPosition;  // +0x60  the matrix position is relative to this, if set
    bool                m_isTargetTurning; // +0x64  the target turns with the camera
    const rage::cmVec4* m_pFollowAxis;     // +0x68
    float               m_defaultDistance; // +0x6C
    float               m_defaultAzimuth;  // +0x70
    float               m_defaultIncline;  // +0x74
    rage::cmVec4        m_defaultTarget;   // +0x80
    float               m_view[4][4];      // +0x90   the inverse of m_matrix
    rage::Matrix34    m_matrix;          // +0xD0
    rage::ioMapper      m_mapper;          // +0x110
    ButtonState         m_buttons[11];     // +0x418  Button

private:
    enum Button {
        kMoveAway,
        kMoveCloser,
        kTurnLeft,
        kTurnRight,
        kTiltUp,
        kTiltDown,
        kPanMode,
        kFast,
        kFaster,
        kRaiseTarget,
        kLowerTarget,
    };

    bool IsActive(Button button) const;
    /** Moves the camera by its buttons. Returns true if anything changed. @ 0x823F7128 */
    bool ProcessInput(float deltaTime);
    /** The matrix of a camera that looks at the origin. @ 0x823F7A10 */
    void BuildMatrix(float distance, float azimuth, float incline, rage::Matrix34* pMatrix) const;
    void UpdateMatrix();                   // @ 0x823F7880
};

}  // namespace rage

using rage::dcamCam;
using rage::dcamPolarCam;
