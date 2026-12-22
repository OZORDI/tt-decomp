/**
 * training_hud_values.hpp — values the drills show on the training HUD
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Members of hudTrainingHUD in the original. They are free functions here
 * because only the drills use them and the class belongs to the HUD sources.
 */
#pragma once

#include <cstdint>

class hudTrainingHUD;

extern hudTrainingHUD* g_pTrainingHud;      // @ 0x82606614

// Selects the texts of one drill, -1 for none. "training_state" @ 0x822FA718
void TrainingHud_SetDrill(hudTrainingHUD& hud, int drillType);
// Tries that are left. "possible" @ 0x822FA7B8
void TrainingHud_SetTriesLeft(hudTrainingHUD& hud, int tries);
// "completed" @ 0x822FA818
void TrainingHud_SetSuccesses(hudTrainingHUD& hud, int successes);
// Marks the clock as urgent. "time_low" @ 0x822FA878
void TrainingHud_SetTimeLow(hudTrainingHUD& hud, bool isLow);
// Shows the arrow direction stored in the HUD; the callers pass an unused 0.
// "arrow_direction" @ 0x822FA8F0
void TrainingHud_ShowArrow(hudTrainingHUD& hud);
// Full charges so far. "charging_score" @ 0x822FAC08
void TrainingHud_SetFullCharges(hudTrainingHUD& hud, int count);

// The two below are expanded inline by the drills in the original.

// Sets one int variable of the HUD's movie under the movie lock.
void TrainingHud_SetValue(hudTrainingHUD& hud, const char* name, int value);
// Text of the clock, minutes and seconds rounded up.
void TrainingHud_SetClock(hudTrainingHUD& hud, float seconds);
