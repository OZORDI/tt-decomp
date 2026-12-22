/**
 * training_hud_values.cpp — values the drills show on the training HUD
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/drill/training_hud_values.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "ui/hud.hpp"

namespace {

// The part of hudTrainingHUD after hudFlashBase; hud.hpp only has its size.
struct TrainingHudFields {
    int32_t m_unk60;            // +0x60
    int32_t m_drillType;        // +0x64
    int32_t m_drillStates[11];  // +0x68  value of "training_state" for each drill
    int32_t m_noDrillState;     // +0x94  the same when there is no drill
    char    m_clockText[32];    // +0x98
    int32_t m_arrowDirection;   // +0xB8
};
static_assert(sizeof(TrainingHudFields) == 0xBC - 0x60, "wrong TrainingHudFields layout");
static_assert(sizeof(TrainingHudFields) <= sizeof(hudTrainingHUD::m_unk60), "fields do not fit");

TrainingHudFields& Fields(hudTrainingHUD& hud) {
    return *reinterpret_cast<TrainingHudFields*>(hud.m_unk60);
}

}  // namespace

void TrainingHud_SetValue(hudTrainingHUD& hud, const char* name, int value) {
    const bool isLocked = hud.LockFlash();
    FlashContext_SetInt(hud.GetFlashContext(), name, value);
    if (isLocked) {
        hud.UnlockFlash();
    }
}

/** TrainingHud_SetDrill @ 0x822FA718 | size: 0xA0 */
void TrainingHud_SetDrill(hudTrainingHUD& hud, int drillType) {
    TrainingHudFields& fields = Fields(hud);
    TrainingHud_SetValue(hud, "training_state",
                         drillType == -1 ? fields.m_noDrillState : fields.m_drillStates[drillType]);
    fields.m_drillType = drillType;     // stored before the lock is released in the original
}

/** TrainingHud_SetTriesLeft @ 0x822FA7B8 | size: 0x60 */
void TrainingHud_SetTriesLeft(hudTrainingHUD& hud, int tries) {
    TrainingHud_SetValue(hud, "possible", tries);
}

/** TrainingHud_SetSuccesses @ 0x822FA818 | size: 0x60 */
void TrainingHud_SetSuccesses(hudTrainingHUD& hud, int successes) {
    TrainingHud_SetValue(hud, "completed", successes);
}

/** TrainingHud_SetTimeLow @ 0x822FA878 | size: 0x74 */
void TrainingHud_SetTimeLow(hudTrainingHUD& hud, bool isLow) {
    TrainingHud_SetValue(hud, "time_low", isLow ? 1 : 0);
}

/** TrainingHud_ShowArrow @ 0x822FA8F0 | size: 0x60 */
void TrainingHud_ShowArrow(hudTrainingHUD& hud) {
    TrainingHud_SetValue(hud, "arrow_direction", Fields(hud).m_arrowDirection);
}

/** TrainingHud_SetFullCharges @ 0x822FAC08 | size: 0x60 */
void TrainingHud_SetFullCharges(hudTrainingHUD& hud, int count) {
    TrainingHud_SetValue(hud, "charging_score", count);
}

void TrainingHud_SetClock(hudTrainingHUD& hud, float seconds) {
    const float wholeSeconds = std::ceil(seconds);
    const int time = static_cast<int>(wholeSeconds < 0.0f ? wholeSeconds - 0.5f : wholeSeconds + 0.5f);
    const int minutes = time / 60;
    const int rest = time % 60;

    char text[32];
    std::snprintf(text, sizeof(text), rest < 10 ? "%d:0%d" : "%d:%d", minutes, rest);
    std::strncpy(Fields(hud).m_clockText, text, sizeof(Fields(hud).m_clockText));
}
