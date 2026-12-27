/**
 * installer_sounds.hpp — the sounds of the installer's screens
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Made in code: a ball on wood, a ball on a bat. Nothing of the game's sounds is used.
 */
#pragma once

namespace sounds {

enum class Sound { kMove, kAccept, kBack, kRefuse, kDone };

void Play(Sound sound);
/** Gives the speakers to the game. */
void Stop();

}  // namespace sounds
