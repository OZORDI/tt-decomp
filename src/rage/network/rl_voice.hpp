/**
 * rl_voice.hpp — voice chat between the gamers of a session
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/net_io_bit_buffer.hpp"
#include "rage/at_pool.hpp"
#include "rage/intrusive_list.hpp"
#include "rage/intrusive_map.hpp"
#include "rage/network/rl_gamer.hpp"
#include "xam/xhv.h"

namespace rage {

/**
 * rage::rlVoice, 0x58 bytes
 *
 * Sends what the gamers of this console say to those on other consoles, over a socket of its own.
 * Everybody who takes part is registered as a talker. The name is from the RTTI of the notifier.
 */
class rlVoice {
public:
    enum NotifyCode {
        kMuted   = 0,   // the gamer has muted the other one
        kTalking = 1,   // something was heard from the gamer since the last update
    };
    /** rage::rlVoice::Notification */
    struct Notification {
        const rlGamer* m_pGamer;        // +0x00
        const rlGamer* m_pMutedGamer;   // +0x04  only for kMuted
    };
    using Notifier = rlNotifier<rlVoice, NotifyCode, const Notification>;

    static constexpr int kMaxTalkers = 32;
    static constexpr int kPort = 1001;

    rlVoice() : m_isEnabled(0), m_isTimerRunning(0) {}   // inlined in 0x822BFBC8
    rlVoice(const rlVoice&) = delete;
    rlVoice& operator=(const rlVoice&) = delete;
    ~rlVoice() {                                          // inlined in 0x822BC850
        Shutdown();
        m_remoteTalkers.Clear();
        m_localTalkers.Clear();
    }

    /**
     * Opens the socket and, if the voices of this console are wanted, creates the engine. True if that was
     * done before. @ 0x8236A4D0
     */
    bool Init(int maxTalkers, int port, bool isEnabled);
    void Shutdown();                                      // @ 0x8236A720
    /** Exchanges what was said since the last call. Does nothing until the interval is over. @ 0x8236A7D8 */
    void Update(uint32_t time);

    /** `ip` is the address of the gamer's console, unless he plays on this one. @ 0x8236AD30 */
    bool AddTalker(const rlGamer* gamer, uint32_t ip);
    bool RemoveTalker(const netGamerId& id);              // @ 0x8236B278
    void RemoveAllTalkers();                              // @ 0x8236B550
    bool IsTalker(const rlGamer* gamer) const;            // @ 0x8236B660
    /** The listener does not want to hear the talker. @ 0x8236B6F0 */
    bool IsMuted(const netGamerId& listener, const netGamerId& talker) const;
    /** Something can be heard from a talker right now. Inlined in the original. */
    bool IsTalking(const rlGamer* gamer) const {
        if (!m_isEnabled) {
            return false;
        }
        return (gamer->IsLocal() ? m_pEngine->IsLocalTalking(static_cast<uint32_t>(gamer->GetLocalIndex()))
                                 : m_pEngine->IsRemoteTalking(gamer->GetId().m_id)) != 0;
    }

    Notifier& GetNotifier() { return m_notifier; }

private:
    static constexpr int kMaxMuters = rlGamer::kMaxLocalGamers;

    /** A gamer who takes part, 0xB8 bytes */
    struct Talker {
        Talker() : m_isTalking(0) {}

        bool IsMutedBy(const netGamerId& listener) const;   // @ 0x8236A0F8
        void RemoveMuter(const netGamerId& listener);       // @ 0x8236A008

        const rlGamer* m_pGamer = nullptr;      // +0x00
        uint32_t m_ip = 0;                      // +0x04  0 for a gamer of this console
        MapLink<Talker, netGamerId> m_byId;     // +0x08  in m_localTalkers
        MapLink<Talker, uint64_t> m_byXuid;     // +0x30  in m_remoteTalkers
        ListLinks<Talker> m_links;              // +0x48  in the list of those who were heard
        netGamerId m_muters[kMaxMuters];        // +0x50  gamers of this console who do not want to hear him
        int32_t m_muterCount = 0;               // +0xB0
        uint8_t m_isTalking : 1;                // +0xB4
    };
    using LocalTalkers = IntrusiveMap<Talker, netGamerId, &Talker::m_byId>;
    using RemoteTalkers = IntrusiveMap<Talker, uint64_t, &Talker::m_byXuid>;
    using TalkerList = IntrusiveList<Talker, &Talker::m_links>;

    /**
     * What is sent, at most 512 bytes: a number that is not used, the length, the XUID of the
     * gamer who speaks and the output of the engine.
     */
    class Packet : public netBitBuffer {
    public:
        static constexpr int kMaxSize = 0x200;
        static constexpr int kHeaderSize = 12;

        Packet() : netBitBuffer{} { m_pAllocator = &g_netDefaultBufferAllocator; }
        ~Packet() { Clear(); }

        void Reset();                           // @ 0x8236A448
        int GetSize();                          // @ 0x8236A3A0
        int GetVoiceSize();                     // @ 0x8236A3F0
        // The next ones are inlined in the original.
        void Start(uint64_t sender);
        uint64_t GetSender();
        bool HasRoom(int size) const;
        void AddVoice(const void* data, int size);
        uint8_t* GetData() { return m_storage; }
        const uint8_t* GetVoice() { return GetVoiceSize() > 0 ? m_storage + kHeaderSize : nullptr; }

    private:
        uint8_t m_storage[kMaxSize];            // +0x28
    };

    Talker* FindTalker(const netGamerId& id) const;       // inlined in the original
    void SendLocalVoices(Packet& packet, TalkerList& heard);        // inlined in the original
    void ReceiveVoices(Packet& packet, TalkerList& heard);          // inlined in the original
    static void AddHeard(TalkerList& heard, Talker* talker);        // inlined in the original
    /** To all who have not been muted by the sender. @ 0x8236B758 */
    void Send(const netGamerId& sender, Packet& packet);
    /** False if there is none or if it is not valid. @ 0x8236B8F8 */
    bool Receive(Packet& packet);
    /** Reads the lists of the console again when one of them was changed. @ 0x8236BA60 */
    void UpdateMutes();
    /** Takes over what the list of a gamer of this console says about somebody. Inlined in the original. */
    void ReadMute(Talker* listener, Talker* talker);
    bool SetMuted(Talker* listener, Talker* talker, bool isMuted);   // @ 0x8236BC68

    Notifier m_notifier;                        // +0x00
    atHeapPool<Talker>* m_pPool = nullptr;      // +0x1C
    LocalTalkers m_localTalkers;                // +0x20
    RemoteTalkers m_remoteTalkers;              // +0x2C
    int32_t m_updateInterval = 100;             // +0x38  in milliseconds
    uint32_t m_nextUpdateTime = 0;              // +0x3C
    int32_t m_socket = -1;                      // +0x40
    int32_t m_port = 0;                         // +0x44
    IXHVEngine* m_pEngine = nullptr;            // +0x48
    void* m_pEngineThread = nullptr;            // +0x4C
    void* m_pNotificationListener = nullptr;    // +0x50
    uint8_t m_isEnabled : 1;                    // +0x54  0x80; there is an engine
    uint8_t m_isTimerRunning : 1;               //        0x40
};

} // namespace rage

extern rage::rlVoice* g_pVoice;                 // @ 0x8271A828
/** Makes g_pVoice, which gameLoop then initialises. The name is ours. @ 0x822BFBC8 */
void CreateVoice();
