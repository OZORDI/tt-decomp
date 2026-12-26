/**
 * rl_session.hpp — a session of Xbox Live, of a system link or on this console only
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * One operation runs at a time. The functions that start one return false if that is not possible;
 * otherwise Update() notices the end and tells the handlers of the session about it.
 */
#pragma once

#include <cstdint>

#include "rage/network/rl_gamer.hpp"

namespace rage {

#pragma pack(push, 4)
/** The gamers that take part in an arbitrated match. Argument of kArbitrationRegistered. */
struct rlArbitrationResults {
    uint32_t m_gamerCount;       // +0x00
    uint32_t m_paddingAfterCount;
    uint64_t m_gamerIds[1];      // +0x08  as many as there are gamers
};
#pragma pack(pop)

/** rage::rlSession, vtable @ 0x820680E8, 0xDC0 bytes */
class rlSession {
public:
    static constexpr int kMaxMembers = 32;

    enum Type : int32_t {
        kInvalidType = -1,
        kOffline     = 0,
        kOnline      = 1,
        kSystemLink  = 2,
    };
    enum State : int32_t {
        kNone       = 1,
        kIdle       = 2,
        kInProgress = 3,
    };
    enum SlotType : int32_t {
        kInvalidSlot = -1,
        kPublicSlot  = 0,
        kPrivateSlot = 1,
    };
    /** Bits of Config::m_flags. */
    enum Flags : uint32_t {
        kUsesStats           = 0x01,
        kUsesArbitration     = 0x02,
        kNoMatchmaking       = 0x04,
        kNoPresence          = 0x08,
        kNoInvites           = 0x10,
        kNoJoinViaPresence   = 0x20,
        kNoJoinInProgress    = 0x40,
    };
    /** What ChangeFlags() can change. */
    static constexpr uint32_t kChangeableFlags = 0x7C;
    enum NotifyCode {
        kCancelled                = 0,
        kHostCreated              = 2,
        kHostCreateFailed         = 3,
        kGuestCreated             = 4,
        kGuestCreateFailed        = 5,
        kResolved                 = 6,
        kResolveFailed            = 7,
        kOfflineCreated           = 8,
        kOfflineCreateFailed      = 9,
        kStarted                  = 10,
        kStartFailed              = 11,
        kEnded                    = 12,
        kEndFailed                = 13,
        kDestroyed                = 14,
        kDestroyFailed            = 15,
        kGamerJoined              = 16,
        kJoinFailed               = 17,
        kGamerLeft                = 18,
        kLeaveFailed              = 19,
        kMigrated                 = 20,
        kMigrateFailed            = 21,
        kFlagsChanged             = 22,
        kChangeFlagsFailed        = 23,
        kArbitrationRegistered    = 24,   // with rlArbitrationResults
        kArbitrationRegisterFailed = 25,
    };
    using Notifier = rlNotifier<rlSession, void>;

    struct Config {
        int32_t m_type = kInvalidType;       // +0x000
        int32_t m_publicSlots = -1;          // +0x004
        int32_t m_privateSlots = -1;         // +0x008
        rlSchema m_attributes;               // +0x00C
        uint32_t m_flags = 0;                // +0x10C
        uint64_t m_arbitrationNonce = 0;     // +0x110
    };

    struct Member {
        enum Status : int32_t { kJoining = 0, kJoined = 1, kLeaving = 2 };
        enum Location : int32_t { kLocal = 0, kRemote = 1 };

        void Clear() {
            m_localIndex = -1;
            m_location = -1;
            m_status = -1;
            m_id.m_id = 0;
            m_id.m_name[0] = '\0';
        }

        netGamerId m_id;                     // +0x00
        int32_t m_localIndex = -1;           // +0x18  not set for remote members
        int32_t m_status = -1;               // +0x1C  Status
        int32_t m_location = -1;             // +0x20  Location
        int32_t m_paddingAfterLocation;
    };

    rlSession();                             // @ 0x8236D3D0
    virtual ~rlSession();                    // [0] @ 0x8236D5C0
    void Shutdown();                         // @ 0x8236D6F0
    void Reset();                            // @ 0x8236F9B8

    // ── operations ──
    /** `type` is kOnline or kSystemLink. @ 0x8236D758 */
    bool HostOnline(const rlGamer* owner, int32_t type, int32_t publicSlots, int32_t privateSlots,
                    const rlSchema* attributes, uint32_t flags);
    /** Prepares to join the session of another console. Resolve() must follow. @ 0x8236D900 */
    bool GuestOnline(const rlGamer* owner, int32_t type, const rlSessionInfo* info, uint32_t flags,
                     bool isRanked);
    /** Completes a guest's session with what the host has told about it. @ 0x8236DAB8 */
    bool Resolve(const Config* config);
    bool HostOffline(const rlGamer* owner, const rlSchema* attributes, uint32_t flags);   // @ 0x8236DD68
    /**
     * Changes the flags from kNoMatchmaking on. That may need a new session: a guest needs the
     * `info` of the host's. @ 0x8236DF00
     */
    bool ChangeFlags(uint32_t flags, const rlSessionInfo* info, uint64_t arbitrationNonce);
    /**
     * Moves to the session of a new host, or becomes the host if `info` is null. It is read later,
     * by a worker. @ 0x8236E430
     */
    bool Migrate(const rlSessionInfo* info, uint64_t arbitrationNonce);
    bool Start();                            // @ 0x8236E6C0
    bool End();                              // @ 0x8236E920
    bool Destroy();                          // @ 0x8236EAB8
    /** Both arrays have one element. @ 0x8236EC98 */
    bool Join(const rlGamer* const* gamers, const int32_t* slotTypes);
    /** The array has one element. @ 0x8236EE00 */
    bool Leave(const rlGamer* const* gamers);
    bool RegisterForArbitration();           // @ 0x8236EFE0
    /** Gives up what the system is doing. Inlined in 0x823F3518. */
    void Cancel();
    void Update();                           // @ 0x8236F4E0

    // ── state ──
    bool CanStart() const;                                        // @ 0x8236E5B8
    bool IsOnline() const { return m_config.m_type == kOnline; }  // @ 0x8236F440
    bool IsPending() const { return (m_operation & kPending) != 0; }   // @ 0x8236F460
    bool Exists() const { return m_handle != 0; }                 // @ 0x8236F480
    bool IsInProgress() const { return m_state == kInProgress; }  // @ 0x8236F4A0
    bool IsIdle() const { return m_state == kIdle; }              // @ 0x8236F4C0
    bool IsMember(const netGamerId& id) const;                    // @ 0x8236F238
    bool IsPublicMember(const netGamerId& id) const;              // @ 0x8236F2D8
    bool IsPrivateMember(const netGamerId& id) const;             // @ 0x8236F358
    int32_t GetSlotType(const netGamerId& id) const;              // @ 0x8236F3D8
    int GetMemberCount() const { return m_publicCount + m_privateCount; }
    int GetFreePublicSlots() const { return m_config.m_publicSlots - m_publicCount; }
    int GetFreePrivateSlots() const { return m_config.m_privateSlots - m_privateCount; }
    bool IsHost() const { return m_isHost; }
    bool IsRanked() const { return m_isRanked; }
    bool IsArbitrated() const { return m_isArbitrated; }
    /** All members, those with private slots after the others. @ 0x82370240 */
    const Member* GetMember(int index) const;

    const rlGamer* GetOwner() const { return m_pOwner; }
    /** The session of the system that takes the statistics. Inlined in the original. */
    uint32_t GetStatsHandle() const { return m_arbitratedHandle != 0 ? m_arbitratedHandle : m_handle; }
    Notifier& GetNotifier() { return m_notifier; }
    void AddHandler(Notifier::NotifyHandler* handler) { m_notifier.Add(handler); }   // @ 0x823DD170
    const Config& GetConfig() const { return m_config; }
    int GetPublicMemberCount() const { return m_publicCount; }
    int GetPrivateMemberCount() const { return m_privateCount; }
    const rlSessionInfo& GetInfo() const { return m_info; }

private:
    enum Operation : int32_t {   // while none runs, m_operation is the State
        kPending                = 0x10000,
        kCreatingHost           = kPending | 1,
        kCreatingGuest          = kPending | 2,
        kResolving              = kPending | 3,
        kCreatingOffline        = kPending | 4,
        kChangingFlags          = kPending | 5,
        kDestroying             = kPending | 6,
        kJoiningGamer           = kPending | 7,
        kLeavingGamer           = kPending | 8,
        kStarting               = kPending | 9,
        kEnding                 = kPending | 10,
        kRegisteringArbitration = kPending | 11,
        kMigrating              = kPending | 12,
    };

    /** What the system can change in an existing session. */
    static constexpr uint32_t kModifiableFlags = kChangeableFlags & ~uint32_t{kNoPresence};

    /** Gamers in the form in which the system wants them, 0x210 bytes. */
    struct MemberLists {
        /** For Join: false if a gamer cannot join. @ 0x823713A0 */
        bool InitJoin(const rlSession& session, const rlGamer* const* gamers, const int32_t* slotTypes);
        /** For Leave: false if a gamer is not a member. @ 0x82371658 */
        bool InitLeave(const rlSession& session, const rlGamer* const* gamers);
        void InitAll(const rlSession& session);      // @ 0x82371790
        void AddLocal(int32_t localIndex, bool isPrivate);        // inlined in the original
        void AddRemote(uint64_t id, bool isPrivate);              // inlined in the original

        uint64_t m_remoteIds[kMaxMembers];           // +0x000
        uint32_t m_localIndices[kMaxMembers];        // +0x100
        uint32_t m_isPrivate[kMaxMembers];           // +0x180  local gamers from the beginning,
                                                     //         remote ones from the end
        uint32_t* m_pIsLocalPrivate = nullptr;       // +0x200
        uint32_t* m_pIsRemotePrivate = nullptr;      // +0x204  in the reverse order of m_remoteIds
        uint32_t m_localCount = 0;                   // +0x208
        uint32_t m_remoteCount = 0;                  // +0x20C
    };

    /** Work that needs several calls of the system. vtable @ 0x820680F4 */
    class SessionWorker : public sysThreadWorker {   // ctor @ 0x823718A0, dtor @ 0x82371900
    public:
        bool IsDone() { return m_result.IsDone(); }                 // @ 0x82371978
        bool HasSucceeded() { return m_result.HasSucceeded(); }     // @ 0x823719E0
        void SetDone(bool hasSucceeded) { m_result.Set(hasSucceeded); }   // @ 0x82371A48
        void Reset() { m_result.Reset(); }

    private:
        rlWorkResult m_result;                       // +0x18
    };
    struct JoinWorker final : SessionWorker {        // vtable @ 0x82068104
        void Run() override;                         // [1] @ 0x82371AB0

        rlSession* m_pSession = nullptr;             // +0x28
    };
    struct LeaveWorker final : SessionWorker {       // vtable @ 0x82068114
        void Run() override;                         // [1] @ 0x82371B08

        rlSession* m_pSession = nullptr;             // +0x28
    };
    struct MigrateWorker final : SessionWorker {     // vtable @ 0x82068124
        void Run() override;                         // [1] @ 0x82371B58

        rlSession* m_pSession = nullptr;             // +0x28
        const rlSessionInfo* m_pInfo = nullptr;      // +0x2C
        uint64_t m_arbitrationNonce = 0;             // +0x30
    };

    bool Configure(const rlGamer* owner, int32_t type, int32_t publicSlots, int32_t privateSlots,
                   const rlSchema* attributes, uint32_t flags, uint64_t arbitrationNonce);   // @ 0x8236F710
    /** Flags of the Xbox SDK for a new session. @ 0x8236FB20 */
    static uint32_t ToCreateFlags(int32_t type, const rlSchema* attributes, uint32_t flags, bool isRanked);
    uint32_t GetCreateFlags() const;                 // @ 0x8236FC58
    /** Waits for the session if `overlapped` is null. @ 0x8236FCD0 */
    uint32_t CreateSession(uint32_t createFlags, XOVERLAPPED* overlapped);
    bool CanChangeFlags(uint32_t flags, const rlSessionInfo* info) const;   // inlined
    bool ModifyFlags(uint32_t flags);                // inlined in the original
    bool RecreateWithFlags(uint32_t flags, const rlSessionInfo* info, uint64_t arbitrationNonce);   // inlined
    bool IsOwnerReady() const { return m_pOwner->IsOnline() || !IsOnline(); }   // inlined
    XOVERLAPPED* PrepareOverlapped();                // inlined in the original

    Member* AddMember(const rlGamer& gamer, int32_t slotType);    // @ 0x8236FE48
    void RemoveMember(const netGamerId& id);                      // @ 0x8236FF28
    /** Index in the array of public or private members. @ 0x823700A0 */
    int FindMemberIndex(const netGamerId& id) const;
    Member* FindMember(const netGamerId& id) const;               // @ 0x823701A8
    static int FindIn(const Member* members, int count, const netGamerId& id);   // inlined
    bool InitJoinWorker(const rlGamer* const* gamers, const int32_t* slotTypes);   // inlined
    void FinishJoin(bool hasSucceeded);                           // @ 0x82370330
    void FinishLeave();                                           // inlined in the original
    static bool JoinGamers(uint32_t handle, const uint32_t* localIndices, const uint64_t* remoteIds,
                           const uint32_t* isLocalPrivate, const uint32_t* isRemotePrivate,
                           uint32_t localCount, uint32_t remoteCount);   // @ 0x82370488
    static bool LeaveGamers(uint32_t handle, const uint32_t* localIndices, const uint64_t* remoteIds,
                            uint32_t localCount, uint32_t remoteCount);  // @ 0x82370608
    bool DoMigrate(const rlSessionInfo* info, uint64_t arbitrationNonce);   // @ 0x82370710
    void OnOperationDone(bool hasSucceeded);                      // @ 0x82370B40
    void SetState(State state);                                   // inlined in the original
    void FinishCreate(bool hasSucceeded);                         // inlined in the original
    void AnswerProbes();                                          // inlined in the original
    rlArbitrationResults* ReadArbitrationResults();               // inlined in the original
    void OnGamerNotify(rlGamer* gamer, rlGamer::NotifyCode code, void* argument);   // @ 0x823712B8

    int32_t m_reservedAtStart;               // +0x004  never used, purpose unknown
    Notifier m_notifier;                     // +0x008
    int32_t m_operation = 0;                 // +0x024  Operation or State
    int32_t m_state = 0;                     // +0x028  State
    rlGamer::Notifier::NotifyHandler m_ownerHandler;   // +0x02C
    const rlGamer* m_pOwner = nullptr;       // +0x044
    rlSessionInfo m_info;                    // +0x048
    Config m_config;                         // +0x0A8
    int32_t m_publicCount = 0;               // +0x1C0
    int32_t m_privateCount = 0;              // +0x1C4
    Member m_members[kMaxMembers];           // +0x1C8
    Member* m_pPublicMembers = nullptr;      // +0x6C8  these two point into m_members
    Member* m_pPrivateMembers = nullptr;     // +0x6CC
    int32_t m_localCount = 0;                // +0x6D0
    int32_t m_remoteCount = 0;               // +0x6D4
    int32_t m_startCount = 0;                // +0x6D8
    void* m_event = nullptr;                 // +0x6DC
    uint32_t m_handle = 0;                   // +0x6E0
    uint32_t m_arbitratedHandle = 0;         // +0x6E4  keeps the statistics of an arbitrated match
                                             //         whose session has migrated
    uint32_t m_oldHandle = 0;                // +0x6E8  before the last migration
    uint32_t m_createFlags = 0;              // +0x6EC
    XOVERLAPPED m_overlapped;                // +0x6F0
    alignas(XSESSION_REGISTRATION_RESULTS) uint32_t m_registrationBuffer[0x102];   // +0x70C
    XSESSION_REGISTRATION_RESULTS* m_pRegistrationResults;   // +0xB14
    MemberLists m_memberLists;               // +0xB18
    JoinWorker m_joinWorker;                 // +0xD28
    LeaveWorker m_leaveWorker;               // +0xD54
    MigrateWorker m_migrateWorker;           // +0xD80
    uint8_t m_isHost : 1 = 0;                // +0xDB8  0x80
    uint8_t m_isGameTypeRanked : 1 = 0;      //         0x40
    uint8_t m_isRanked : 1 = 0;              //         0x20; stays set
    uint8_t m_doesConfigArbitrate : 1 = 0;   //         0x10
    uint8_t m_isArbitrated : 1 = 0;          //         0x08; stays set
    uint8_t m_isRegistered : 1 = 0;          //         0x04; for arbitration
    uint8_t m_hasMigrated : 1 = 0;           //         0x02
    uint8_t m_hasOwnerLeft : 1 = 0;          //         0x01; signed out or off line
    uint8_t m_hasLeftWithoutWorker : 1 = 0;  // +0xDB9  0x80
};

} // namespace rage
