/**
 * hud.cpp — the front end screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The base class is in hud_flash_base.cpp; the other screens have files of their
 * own.
 */

#include "hud_internal.hpp"
#include "rage/resource_memory.hpp"
#include "rage/time_manager.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// hudFrontEnd
// ─────────────────────────────────────────────────────────────────────────────

/** hudFrontEnd::~hudFrontEnd @ 0x823233C8 | size: 0x7C. Does not free the movie info. */
hudFrontEnd::~hudFrontEnd() {
    if (m_array12CCapacity != 0) {
        ::operator delete(m_pArray12C);
    }
    if (m_array124Capacity != 0) {
        ::operator delete(m_pArray124);
    }
}
