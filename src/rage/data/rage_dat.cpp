/**
 * rage_dat.cpp — bit-buffer allocators and debug text
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_dat.hpp"

#include "graphics/grc_font.hpp"
#include <math.h>
#include <cstddef>
#include <cstdint>

extern "C" void sysMemAllocator_InitMainThread(void);
extern "C" void rage_free(void* ptr);
extern "C" std::uint32_t* g_sda_base;

namespace {

class MainThreadHeapAllocator {
public:
    virtual ~MainThreadHeapAllocator() = default;
    virtual void* Allocate(std::uint32_t sizeBytes, std::uint32_t alignment) = 0;
};

MainThreadHeapAllocator* GetMainThreadHeapAllocator() {
    if (g_sda_base == nullptr || g_sda_base[0] == 0u) {
        return nullptr;
    }

    auto* allocatorState = reinterpret_cast<std::uint32_t*>(
        static_cast<std::uintptr_t>(g_sda_base[0])
    );
    if (allocatorState[1] == 0u) {
        return nullptr;
    }

    return reinterpret_cast<MainThreadHeapAllocator*>(
        static_cast<std::uintptr_t>(allocatorState[1])
    );
}

constexpr std::uint32_t kBitBufferAlignment = 16u;

} // namespace

namespace rage {

bool datBitBufferDefaultAllocator::CanAllocate(std::uint32_t sizeBytes) const {
    return sizeBytes > 0u;
}

/** datBitBufferDefaultAllocator::Allocate @ 0x822600D8 | size: 0x50. The original does not check the allocator. */
void* datBitBufferDefaultAllocator::Allocate(std::uint32_t sizeBytes) {
    sysMemAllocator_InitMainThread();

    MainThreadHeapAllocator* allocator = GetMainThreadHeapAllocator();
    if (allocator == nullptr) {
        return nullptr;
    }

    return allocator->Allocate(sizeBytes, kBitBufferAlignment);
}

void datBitBufferDefaultAllocator::Free(void* memory) {
    if (memory != nullptr) {
        rage_free(memory);
    }
}


} // namespace rage

/**
 * DrawDebugText @ 0x8227DEC0 | size: 0x118
 *
 * Draws text at a screen position with a black shadow of the same opacity,
 * unless it is fully transparent. Returns the y position of the next line.
 */
int DrawDebugText(int x, int y, const char* text, std::uint32_t color) {
    const grcFont* const font = g_pGrcFont;

    const std::uint32_t alpha = color >> 24;
    if (alpha != 0) {
        const float screenX = static_cast<float>(x);
        const float screenY = static_cast<float>(y);
        font->Draw(screenX + 1.0f, screenY + 2.0f, 0.0f, alpha << 24, 1.0f, 1.0f, text);
        font->Draw(screenX, screenY, 0.0f, color, 1.0f, 1.0f, text);
    }

    return y + static_cast<int>(static_cast<float>(font->m_charHeight) * font->m_scale) + 2;
}
