/**
 * flash_setup.cpp — connects the Flash player with the rest of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "flash_setup.hpp"

#include <cstdint>

#include "game/audio/pong_audio_manager.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/swf_internal.hpp"

rage::swfINPUT* g_pFlashInput = nullptr;
bool g_bWrapFlashTextures = false;

namespace {

int32_t s_reservedFlashSetting = 0;         // @ 0x82601E54  only written, purpose unknown
grcTexture* (*s_loadTexture)(const char* name) = nullptr;       // @ 0x82602840  only written

/** @ 0x822EC220 | size: 0x74 (was cmOperatorCtor_C220_2hr) */
grcTexture* LoadFlashTexture(const char* name) {
    grcTexture* const texture = g_pGrcTextureFactory->Create(name);
    if (g_bWrapFlashTextures) {
        texture->SetWrap(true, true);
    }
    return texture;
}

/** @ 0x822EC298 | size: 0x20 (was cmOperatorCtor_C298_2h) */
void SetFlashTexture(grcTexture* texture) {
    grcState_SetTexture(0, 0, texture != nullptr ? texture : g_pNoneTexture);
}

/** For the textures within a resource file. @ 0x822EC3F0 | size: 0x28 (was cmOperatorCtor_C3F0_2h) */
void PlaceFlashTexture(const rage::datResourceMap& map, grcTexture** texture) {
    g_pGrcTextureFactory->PlaceTexture(map, texture, 1);
}

/** The original gives pongAudioManager::PlayMenuSound to the player, which has no second parameter. */
void PlayFlashSound(const char* name, bool /*loop*/) {
    pongAudioManager::PlayMenuSound(name);
}

}  // namespace

/** SetUpFlash @ 0x822EC2B8 | size: 0x138 (was cmOperatorCtor_C2B8_w). The original contains the constructor of swfINPUT. */
void SetUpFlash() {
    s_reservedFlashSetting = 0x40000;
    s_loadTexture = LoadFlashTexture;
    g_pSwfSetTexture = SetFlashTexture;
    g_pSwfFixTexture = PlaceFlashTexture;
    g_pSwfPlaySound = PlayFlashSound;
    g_pFlashInput = new rage::swfINPUT;
}
