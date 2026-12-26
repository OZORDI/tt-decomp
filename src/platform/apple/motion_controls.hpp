/**
 * motion_controls.hpp — Motion Controls: flicks of the controller instead of the right stick
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The menus (controls_page.cpp) switch it, host_input.mm asks for it. The setting is in a file
 * of its own next to the saved games, so the save file of the game stays as it is.
 */
#pragma once

namespace motion {

/** The first call reads the file. Any thread. */
bool IsOn();
void Set(bool isOn);
/** Writes the file if something is new. */
void Save();

/** Switched on, and a match is being played. In menus and pauses the sensors stay off, which saves the controller's battery. */
bool IsWanted();

}  // namespace motion
