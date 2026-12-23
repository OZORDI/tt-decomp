/**
 * flash_setup.hpp — connects the Flash player with the rest of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

namespace rage {
class swfINPUT;
}

extern rage::swfINPUT* g_pFlashInput;       // @ 0x82601E58  the same object as g_pSwfInput; the game deletes it
/** What FlashMovieInfo::m_bWrapTextures says of the file that is being loaded. */
extern bool g_bWrapFlashTextures;           // @ 0x8260660D

/** Sets the functions of the player for textures and sounds, and makes its input. @ 0x822EC2B8 */
void SetUpFlash();
