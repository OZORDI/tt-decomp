/**
 * sn_gamer.cpp — a gamer that can be a member of sessions
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/sn_gamer.hpp"

#include "rage/network/sn_session_manager.hpp"

namespace rage {

/** snGamer::Release @ 0x823ED098 | size: 0xD0 */
int snGamer::Release() {
    const int refCount = --m_refCount;
    if (refCount == 0 && IsRemote()) {
        m_pManager->RemoveGamer(this);
    }
    return refCount;   // the gamer may not exist any more
}

} // namespace rage
