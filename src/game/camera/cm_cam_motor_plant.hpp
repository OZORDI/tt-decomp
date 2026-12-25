/**
 * cm_cam_motor_plant.hpp — the camera that a camera machine moves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/misc/rage_cm_motor_plant.hpp"

namespace rage {

/** cmSampleCamConfigurationState — position and lens of a camera. vtable @ 0x82037DD4, 0xF0 bytes */
class cmSampleCamConfigurationState : public cmConfigurationState {
public:
    cmSampleCamConfigurationState();                        // @ 0x82182A10

    /** The debug matrix, the shifts and the vertigo stay as they are. @ 0x82182B00 */
    void Reset() override;                                  // [0]
    /** Copies only m_reservedAtStart, the camera and its focus. */
    void CopyFrom(const cmConfigurationState& other) override;  // [1] @ 0x82182BD8

    /**
     * Makes the final camera. The vertigo effect moves it along its axis and adds the way to the focus distance.
     * @ 0x82182C38
     */
    void ApplyVertigo();

    uint32_t   m_reservedAtStart = 0;                       // +0x04  copied by CopyFrom, purpose unknown
    cmMatrix34 m_debugHead;                                 // +0x10  not set by the constructor
    cmMatrix34 m_camera;                                    // +0x50
    cmMatrix34 m_finalCamera;                               // +0x90  with the vertigo effect
    float      m_focusDistance;                             // +0xD0
    float      m_focusEdge;                                 // +0xD4  size of the view at the focus
    float      m_vertigoShift;                              // +0xD8  not set by the constructor
    float      m_focusShift;                                // +0xDC  not set by the constructor
    uint32_t   m_reservedAfterFocusShift;                   // +0xE0  not set by the constructor, purpose unknown
    float      m_vertigo;                                   // +0xE4  not set by the constructor

private:
    void SetToDefault();
};

/** cmSampleCamMotorPlant — values of cmCamSlot. vtable @ 0x82037DE4, 0x14 bytes */
class cmSampleCamMotorPlant : public cmMotorPlant {
public:
    static constexpr uint32_t kAllSlots = 0xFFFF;

    /** The position of the camera is also written to a value of the game, if one is given. */
    explicit cmSampleCamMotorPlant(cmValue* pPosition);     // expanded inline in pongCMCamera::Init
    ~cmSampleCamMotorPlant() override;                      // [0] @ 0x82182D50

    void SetState(const cmConfigurationState& state) override;  // [1] @ 0x82182F70
    void Init() override;                                   // [2] @ 0x82182DE8
    void Reset() override;                                  // [3] @ 0x82182EA8
    void Move(cmBlockUpdateData* pData, const cmBlock* pRoot) override;  // [4] @ 0x82183430
    void Apply(cmBlockUpdateData* pData) override;          // [5] @ 0x821835A0
    void ShiftOrigin(const cmVec4& position, cmValueSet* pValues) override;  // [6] @ 0x821839D8

    cmSampleCamConfigurationState* GetState() const { return static_cast<cmSampleCamConfigurationState*>(m_pState); }

    cmValue* m_pPosition;                                   // +0x10

private:
    void SetFocusToDefault();
};

/** The values of cmCamSlot with their names. @ 0x82185EE8 */
cmValueSet* cmCreateCamValues();

}  // namespace rage
