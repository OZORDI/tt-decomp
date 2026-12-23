/**
 * rage_cm_motor_plant.cpp — what a machine moves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_cm_motor_plant.hpp"

namespace rage {

/** cmMotorPlant::SetState @ 0x82279DB0 | size: 0x14 */
void cmMotorPlant::SetState(const cmConfigurationState& state) {
    m_pState->CopyFrom(state);
}

/** cmMotorPlant::Reset @ 0x82279D98 | size: 0x14 */
void cmMotorPlant::Reset() {
    m_pState->Reset();
}

}  // namespace rage
