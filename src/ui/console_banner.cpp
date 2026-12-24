/**
 * console_banner.cpp — the picture with which the console shows the game to other players
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "console_banner.hpp"

#include "graphics/grc_texture_xenon.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, empty in the shipped game
/** Part of the libraries of the console: locks the texture and passes its memory to the system. */
extern "C" uint32_t ActivateCustomBanner(D3DResource* texture, uint32_t flags);  // @ 0x82567100 (was Refresh_7100_w)

/** ConsoleBanner::Clear @ 0x8230A318 | size: 0x84 (was atSingleton_A318_h) */
void ConsoleBanner::Clear() {
    for (int i = 0; i < m_count; ++i) {
        m_pTextures[i]->Release();
        m_pTextures[i] = nullptr;
    }
    m_count = 0;
}

/**
 * ConsoleBanner::Load @ 0x8230A3A0 | size: 0x144 (was cmOperatorCtor_A3A0_w)
 *
 * The original has a name and a flag as parameters. The compiler gave it the name "HUD" of the only caller, and it
 * does not use the flag.
 */
void ConsoleBanner::Load() {
    grcTexture* const texture = new grcTextureXenon("HUD");
    if (texture == nullptr) {
        return;
    }
    const int height = texture->GetHeight();
    const int width = texture->GetWidth();
    rage_DebugLog("Loaded custom xenon banner image %s, width = %d, height = %d", texture->GetName(), width, height);
    m_pTextures[m_count++] = texture;

    const int index = m_count - 1;
    if (index < 0 || index >= m_count) {
        return;
    }
    const uint32_t error = ActivateCustomBanner(m_pTextures[index]->GetTexturePtr(), 0);
    if (error == 0) {
        m_active = index;
        return;
    }
    rage_DebugLog("Failed to activate custom xenon banner from %s.dds, error = %d. Check the size and format.",
                  m_pTextures[index]->GetName(), error);
}
