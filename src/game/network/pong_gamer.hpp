/**
 * pong_gamer.hpp — a gamer of this console, or one of another console that we have met in a session
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "game/network/pong_gamer_settings.hpp"
#include "rage/network/sn_gamer.hpp"
#include "rage/network/sn_gamer_data.hpp"
#include "xam/session.h"

class PongNetMessage;

/**
 * Gamer — vtable @ 0x8206E7E0, 0xAE0 bytes
 *
 * The values in m_netData are read and written with the functions of pong_net_gamer_data.hpp.
 */
class Gamer final : public rage::snGamer {
public:
    /** What he does in one of the two sessions. */
    struct SessionFlags {
        bool m_unk00 = false;           // +0x00
        bool m_isMember = false;        // +0x01
        bool m_hasQuit = false;         // +0x02
    };
    /** Sends the changes to the others, true if that has worked. */
    struct ChangeHandler {
        void* m_object = nullptr;                                                   // +0x00
        bool (*m_function)(void* object, const netGamerId& gamer) = nullptr;        // +0x04
    };

    /** What the leaderboards say about him. */
    enum Total {
        SKILL_A,                        // two leaderboards; which is which is not known
        SKILL_B,
        WEEKLY_WINS,
        WEEKLY_LOSSES,
        YEARLY_WINS,
        YEARLY_LOSSES,
        TOTAL_COUNT
    };

    Gamer();                                        // @ 0x823B4048
    ~Gamer() override;                              // [0] @ 0x823B40D8
    void Update() override;                         // [4] @ 0x823B4150
    const rage::netBitBuffer* GetData() const override { return &m_netData; }   // [5] @ 0x823B48C0

    /** Forgets everything about him; ends with Shutdown(). @ 0x823B4280 */
    void Reset();
    /** The others get the new value. Inlined in the original. */
    void SetTotal(Total total, int32_t value) {
        constexpr uint32_t kTotalsChanged = 0x2000;   // pongnet::kGamerStatisticsChanged
        m_totals[total] = value;
        if (IsLocal() && m_isShared) {
            m_changes |= kTotalsChanged;
        }
    }

    SessionFlags m_sessions[2];         // +0x1C0  of the match, and of those who watch
    bool m_isReady;                     // +0x1C6
    bool m_isShared;                    // +0x1C7  the others get his data
    uint32_t m_changes;                 // +0x1C8  what they have not got yet, see pongnet::netGamerChange
    PongNetMessage* m_pInvitation = nullptr;   // +0x1CC  to watch; used when he has a number in the match
    int32_t m_unk1D0;                   // +0x1D0  -1
    GamerSettings m_settings = {};      // +0x1D4
    uint8_t m_unk1E0[0xC8] = {};        // +0x1E0  the values of m_settings are here
    XONLINE_FRIEND m_friends[10] = {};  // +0x2A8
    int32_t m_friendCount;              // +0xA50
    ChangeHandler m_onChange;           // +0xA54
    rage::snGamerData m_netData;        // +0xA5C
    int32_t m_totals[TOTAL_COUNT];      // +0xAC4
};
