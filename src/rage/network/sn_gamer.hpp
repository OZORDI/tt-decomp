/**
 * sn_gamer.hpp — a gamer that can be a member of sessions
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/network/rl_gamer.hpp"

namespace rage {

struct netBitBuffer;
class snSessionManager;

/**
 * rage::snGamer, vtable @ 0x82073E64, size 0x1C0, destructor @ 0x823ED038.
 * The game derives its own class from this one.
 */
class snGamer : public rlGamer {
public:
    /** Data for the other consoles, sent when the gamer joins. */
    virtual const netBitBuffer* GetData() const { return nullptr; }   // [5] @ 0x8210CAF8

    void Retain() { ++m_refCount; }
    /** Called for each session that the gamer leaves. Deletes a remote gamer after the last one. @ 0x823ED098 */
    int Release();

    snSessionManager* m_pManager = nullptr;   // +0x1B8  not set for local gamers
    int32_t m_refCount = 0;                   // +0x1BC  sessions with the gamer
};

} // namespace rage
