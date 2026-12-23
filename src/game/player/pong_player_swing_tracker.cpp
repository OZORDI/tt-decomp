/**
 * pong_player_swing_tracker.cpp — Object at +0x1EC of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Turns input into a shot target and a spin value. It owns two target grids.
 */

#include "pong_player_internal.hpp"

#include <cmath>

using namespace pongGuest;

extern const float g_kFloatMinusOne;         // @ 0x825C5938  -1.0

extern void* g_pVibMgr;              // @ 0x8271A3A8  controllers at +0x1C

/** One controller as the vibration sees it. */
struct PadVibration {
    uint8_t  m_unk00[0x1E];
    uint8_t  m_isChanged;          // +0x1E
    uint8_t  m_unk1F;
    uint16_t m_leftMotor;          // +0x20
    uint16_t m_rightMotor;         // +0x22
};
extern PadVibration g_controllerInputs[4];  // @ 0x82619AF0

/**
 * pongSwingTracker::UpdateTimingAdjustment @ 0x8219FAB8 | size: 0x11C
 *
 * Works out how far a shot at the current angle and side offset passes from
 * 45% of the table width, and keeps that distance, at most 0.5, as the margin.
 * An angle of zero leaves the margin alone.
 */
void pongSwingTracker::UpdateTimingAdjustment() {
    alignas(16) const vec3 target = ShotEntry(m_pOwner->m_inputSlotIdx)->GetTargetPosition(0);

    const float depth = TableDims()->m_extentZ * 0.9f;                      // @ 0x825C4930
    const float halfAngle = m_angleDegrees * 0.5f * 0.017453292f;           // @ 0x82079BAC
    const float spread = static_cast<float>(std::tan(static_cast<double>(halfAngle))) * depth;
    if (!(std::fabs(spread) > 0.0f))
        return;

    const float shift = spread / depth * std::fabs(target.z);
    const float distance = m_offsetX * target.x >= 0.0f ? m_offsetX + shift : shift - m_offsetX;
    const float limit = TableDims()->m_extentX * 0.45f;                     // @ 0x82079CD8
    if (distance < limit)
        m_marginX = limit - distance;
    m_marginX = ClampToRange(m_marginX, 0.0f, 0.5f);
}

/**
 * pongSwingTracker::ProcessInputVector @ 0x821A0050 | size: 0x2A0
 *
 * Stores the scaled input as offset B of the owner's shot entry, updates the
 * tracker position from it and converts X to the spin value of the entry,
 * -31 to 31.
 *
 * Below a magnitude of 1 the spin is 0. Positive spin is capped at 3 and
 * negative spin grows with |Y|. With `flags` set, spin becomes 31 while +0x80
 * of the current input slot's entry is above 10, and is otherwise not positive
 * when +0x9C of the entry is 3. m_unk19E2 of the owner limits it to -4 and up.
 */
void pongSwingTracker::ProcessInputVector(uint8_t flags, float x, float y, float z, float /*unused1*/,
                                          float /*unused2*/) {
    pongBallHitData* entry = ShotEntry(m_pOwner->m_inputSlotIdx);
    const float currentSlotValue = ShotEntry(g_currentInputSlot)->m_postHitSpeed;

    const float inputX = m_scaleX * x * g_kFloatMinusOne;
    const float inputY = m_scaleX * y * g_kFloatMinusOne;
    entry->m_tableTargetKick.x = m_scaleZ * z;
    entry->m_tableTargetKick.z = inputY;

    alignas(16) const vec3 target = entry->GetTargetPosition(0);
    const vec3& offset = entry->m_tableTargetKick;
    m_position = { target.x + offset.x, target.y + offset.y, target.z + offset.z,
                   target._pad + offset._pad };

    const float side = FieldAt<float>(MatchSlots()->GetPlayerMatrix(m_pOwner->m_inputSlotIdx), 0x38);
    const int32_t direction = side * inputX >= 0.0f ? -1 : 1;

    int32_t spin = 0;
    if (std::fabs(inputX) >= 1.0f) {
        const float scale = direction > 0 ? 5.0f / 31.0f : 1.0f / 31.0f;  // @ 0x82079FF8, 0x82079FFC
        const float magnitude = ClampToRange(std::fabs(inputX) * scale, 0.0f, 1.0f);
        spin = static_cast<int32_t>(magnitude * 31.0f) * direction;
        if (spin < 0)
            spin -= static_cast<int32_t>(std::fabs(inputY));
        else if (spin > 3)
            spin = 3;

        if (spin < -31)
            spin = -31;
        else if (spin > 31)
            spin = 31;
    }

    if (flags) {
        if (currentSlotValue > 10.0f)  // @ 0x825C8A50
            spin = 31;
        else if (entry->m_swingType == 3 && spin >= 0)
            spin = 0;
    }

    if (m_pOwner->m_unk19E2 && spin < -4)
        spin = -4;
    entry->m_kickPitchOffset = spin;
}

/**
 * pongSwingTracker::ResetTrackingState @ 0x8219FA40 | size: 0x74
 */
void pongSwingTracker::ResetTrackingState() {
    m_unk0008 = g_kFloatZero;
    m_unk0004 = g_kFloatZero;
    m_unk0054 = 0;
    m_unk0040 = g_kFloatZero;
    m_unk0056 = 0;
    m_offsetX = g_kFloatZero;
    m_unk0055 = 0;
    m_unk004C = g_kFloatZero;
    m_marginX = g_kFloatZero;
    m_gridA.Clear();
    m_gridB.Clear();
    m_unk1589 = 0;
}

/**
 * pongSwingTracker::FinalizeServeSetup @ 0x8219F9C0 | size: 0x80
 *
 * Passes the byte at +0x1580 to the owner's shot entry and resets the tracker.
 */
void pongSwingTracker::FinalizeServeSetup() {
    if (m_pOwner->m_inputSlotIdx != -1)
        ShotEntry(m_pOwner->m_inputSlotIdx)->Reset();

    ShotEntry(m_pOwner->m_inputSlotIdx)->m_bUseFixedTarget = m_unk1580;
    m_pOwner->m_unk18EC = 0;
    ResetTrackingState();
    m_unk1588 = 0;
    m_unk1580 = 1;
    StopVibration();
}

/**
 * pongSwingTracker::StopVibration @ 0x8219FCD8 | size: 0xF4 (was ref_fi_FCD8)
 *
 * Ends the vibration of the controller of a person.
 */
void pongSwingTracker::StopVibration() {
    const int32_t slot = m_pOwner->m_inputSlotIdx;
    if (MatchSlots()->m_controlModes[slot] != 1)
        return;

    void* const vibration = ReadGuestPtr<void>(g_pVibMgr, 0x1C + 4 * PlayerRecordIndex(slot));
    FieldAt<float>(vibration, 0x14)   = 0.0f;
    FieldAt<uint32_t>(vibration, 0x10) = 0;
    FieldAt<uint8_t>(vibration, 0x04)  = 0;
    FieldAt<uint32_t>(vibration, 0x08) = 0;
    FieldAt<uint32_t>(vibration, 0x0C) = 0;
    PadVibration& pad = g_controllerInputs[FieldAt<int32_t>(vibration, 0x18)];
    pad.m_leftMotor  = 0;
    pad.m_isChanged  = 1;
    pad.m_rightMotor = 0;
}
