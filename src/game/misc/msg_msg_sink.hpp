/**
 * msg_msg_sink.hpp — Message sink and event handler layouts
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <stdint.h>

// ── msgEventHandler  [2 vtables — template/MI] ──────────────────────────
// Object size: 28 bytes (0x1C)
// Factory: msgEventHandler::Create() @ 0x8225EC68
struct msgEventHandler {
    void**      vtable;           // +0x00  primary vtable
    void**      m_ppHandlers;     // +0x04  array of handler object pointers
    uint16_t    m_nHandlers;      // +0x08  handler count
    uint8_t     _pad0A[2];        // +0x0A
    void*       m_pMsgChain;      // +0x0C  linked list head for message dispatch
    void**      vtable2;          // +0x10  secondary vtable (MI)
    void*       m_pOwnedData;     // +0x14  heap-allocated data (freed in dtor)
    uint16_t    m_field_18;       // +0x18
    uint16_t    m_ownedFlag;      // +0x1A  if non-zero, m_pOwnedData is freed

    // ── virtual methods ──
    virtual ~msgEventHandler();                  // [0] @ 0x8225eb50
    virtual void PostLoadChildren();  // [3] @ 0x8225ed50 — cleanup + dispatch (was vfn_3)
    virtual void IsType(uint32_t msgType); // [20] @ 0x8225ed08 (was AcceptsMessage)
    virtual const char* GetTypeName();  // [22] @ 0x8225ec58 (was GetName)

    // ── non-virtual methods ──
    static msgEventHandler* Create();            // @ 0x8225ec68 — allocate + init
    void Unregister();                           // @ 0x8225e8c0 — remove from global array
    void DispatchMessage(void* msg);             // rtti_01A8_1 — dispatch to handlers
};

// ── msgMsgSink  [vtable @ 0x82027B34] ──────────────────────────
// Constructor: @ 0x822EC7F8 | Destructor: @ 0x822808A0
// ── MsgSlot ──────────────────────────────────────────────────────────
// 1152-byte (0x480) message slot entry within msgMsgSink.
// 32 slots form the array at offset +0x360 of msgMsgSink.
// Only the first 64 bytes carry structured fields; the remaining
// 1088 bytes are payload/buffer space for message data.
struct MsgSlot {
    float        m_initFloat;      // +0x00  initialised from g_msgSinkInitFloat
    uint32_t     m_field04;        // +0x04  (ctor: 0)
    uint32_t     m_field08;        // +0x08  (ctor: 0)
    uint32_t     m_field0C;        // +0x0C  (ctor: 0)
    uint32_t     m_field10;        // +0x10  (ctor: 0)
    uint32_t     m_activeFlag;     // +0x14  (ctor: 1) — 1 = slot active
    uint32_t     m_template[4];    // +0x18  16-byte template copied from g_msgSinkTemplate
    uint32_t     m_field28;        // +0x28  (ctor: 0)
    int32_t      m_sentinel;       // +0x2C  (ctor: -1) — sentinel / linked-list terminator
    uint32_t     m_field30;        // +0x30  (ctor: 0)
    uint8_t      m_flagByte;       // +0x34  (ctor: 0)
    uint8_t      _pad35[3];        // +0x35  alignment padding
    uint32_t     m_field38;        // +0x38  (ctor: 0)
    uint32_t     m_field3C;        // +0x3C  (ctor: 0)
    uint8_t      m_payload[1088];  // +0x40  payload buffer (1152 - 64 = 1088)
};  // sizeof == 0x480 (1152)

// Massive object (~38 KB).  Offsets +0x18 through +0x35F are zeroed
// in the ctor.  Offset +0x360 starts a 32-element MsgSlot array with
// 1152-byte stride (32 x 0x480 = 0x9000 bytes, ending at +0x9360).
struct msgMsgSink {
    void**       vtable;              // +0x0000  runtime vtable (ctor: 0x8205B0D0)
    uint32_t     m_subVtable;         // +0x0004  secondary vtable / refcount
    uint8_t      m_controlByte;       // +0x0008  control flags (ctor: 0)
    uint8_t      _pad0009[2];         // +0x0009
    uint16_t     m_field0x0b;         // +0x000B
    uint32_t     m_pSubVtable;        // +0x000C  sub-object vtable region at +12
    uint32_t     m_field0x10;         // +0x0010
    uint32_t     m_field0x14;         // +0x0014  (ctor: 0)
    uint32_t     m_eventSink;         // +0x0018  event sink sub-object / network mgr (zeroed block start)
    uint32_t     m_field0x1c;         // +0x001C  in zeroed block w/ m_eventSink
    uint32_t     m_field0x20;         // +0x0020
    uint16_t     m_field0x22;         // +0x0022
    void*        m_pNestedObject;     // +0x0024  nested object ptr (dispatched via vtable)
    void*        m_pAttachedObject;   // +0x0028  attached object (released in SetActiveAndRelease)
    uint32_t     m_field0x2c;         // +0x002C
    uint8_t      m_field0x2d;         // +0x002D
    void*        m_pStateObject;      // +0x0030  state object / message buffer base
    void*        m_pDelegate;         // +0x0034  delegate / message object
    void*        m_pSessionMgr;       // +0x0038  session mgr (has crit section at +144)
    int32_t      m_mode;              // +0x003C  connection mode (3 = disconnecting)
    uint32_t     m_field0x40;         // +0x0040
    uint32_t     m_initZero44;        // +0x0044  (InitializeExtended zeros +68..+96)
    uint32_t     m_initZero48;        // +0x0048
    uint32_t     m_initZero4c;        // +0x004C
    uint32_t     m_initZero50;        // +0x0050
    uint32_t     m_initZero54;        // +0x0054
    uint32_t     m_initZero58;        // +0x0058
    uint32_t     m_initZero5c;        // +0x005C
    uint32_t     m_initZero60;        // +0x0060
    uint32_t     m_initZero64;        // +0x0064
    uint32_t     m_pCounterArray;     // +0x0068  counter array ptr
    uint32_t     m_field0x6c;         // +0x006C
    uint32_t     m_initZero70;        // +0x0070 (InitializeExtended zeros +112..+200)
    uint32_t     m_initZero74;        // +0x0074
    uint32_t     m_initZero78;        // +0x0078
    void*        m_pHandler;          // +0x007C  message handler object
    uint32_t     m_listAnchor;        // +0x0080  intrusive list anchor
    uint32_t     m_listHead;          // +0x0084  intrusive list head
    uint32_t     m_field0x88;         // +0x0088
    uint32_t     m_field0x8c;         // +0x008C
    uint32_t     m_field0x90;         // +0x0090
    uint8_t      _pad0094[64];        // +0x0094
    uint8_t      m_flagsD4;           // +0x00D4  flag byte (upper 5 bits cleared in InitializeExtended)
    uint8_t      _pad00D5[8];         // +0x00D5
    uint32_t     m_listHead2;         // +0x00E0  linked list head (vfn_79: +224)
    uint32_t     m_listHead3;         // +0x00E4  linked list head (vfn_125: +228)
    uint32_t     m_field0xec;         // +0x00EC
    void*        m_pConnectionData;   // +0x00F0  connection data
    uint32_t     m_field0xf4;         // +0x00F4
    uint32_t     m_field0xf8;         // +0x00F8
    uint32_t     m_fieldFC;           // +0x00FC  (vfn_6080: +252)
    uint32_t     m_field0x100;        // +0x0100
    uint32_t     m_field0x104;        // +0x0104
    uint32_t     m_pLinkedList108;    // +0x0108  (vfn_43: +264 linked list)
    uint16_t     m_field0x10c;        // +0x010C
    uint32_t     m_field0x114;        // +0x0114
    uint32_t     m_connectionHandle;  // +0x011C  connection handle (vfn_36: +284)
    uint32_t     m_sessionId;         // +0x0120  session ID (+288)
    uint16_t     m_gamerIndex;        // +0x0124  gamer index (0xFFFF = invalid, +292)
    uint8_t      m_connectionFlags;   // +0x0128  connection flags byte (+296)
    uint8_t      _pad0129[3];         // +0x0129
    void*        m_pDataBuffer;       // +0x012C  data buffer ptr (+300)
    uint32_t     m_field0x130;        // +0x0130
    uint32_t     m_pendingRequest;    // +0x0134  pending disconnect flag (+308)
    uint32_t     m_listSentinel;      // +0x0138  linked list sentinel (+312)
    uint32_t     m_listNext;          // +0x013C  linked list next (+316)
    void*        m_pSession;          // +0x0144  session pointer (+324)
    uint8_t      m_headerTag;         // +0x0148  header tag byte (+328)
    uint8_t      _pad0149[3];         // +0x0149
    void*        m_pMsgBuffer;        // +0x014C  message buffer (+332)
    uint32_t     m_dirtyFlag;         // +0x0150  dirty flag (+336)
    uint8_t      _pad0154[4];         // +0x0154
    uint32_t     m_field0x158;           // +0x0158
    uint32_t     m_field0x15c;           // +0x015C
    uint32_t     m_field0x160;           // +0x0160
    uint32_t     m_field0x164;           // +0x0164
    uint32_t     m_field0x168;           // +0x0168
    uint32_t     m_field0x16c;           // +0x016C
    uint32_t     m_field0x170;           // +0x0170
    uint32_t     m_field0x174;           // +0x0174
    uint32_t     m_field0x178;           // +0x0178
    uint32_t     m_field0x17c;           // +0x017C
    uint32_t     m_field0x180;           // +0x0180
    uint32_t     m_field0x184;           // +0x0184
    uint32_t     m_field0x188;           // +0x0188
    uint32_t     m_field0x18c;           // +0x018C
    uint32_t     m_field0x190;           // +0x0190
    uint16_t     m_field0x194;        // +0x0194
    uint16_t     m_field0x196;        // +0x0196
    uint32_t     m_field0x198;           // +0x0198
    uint32_t     m_field0x19c;           // +0x019C
    uint32_t     m_field0x1a0;           // +0x01A0
    uint32_t     m_field0x1a4;           // +0x01A4
    uint8_t      _pad01A8[0x1B8];     // +0x01A8  padding to offset 0x360
    MsgSlot      m_slots[32];         // +0x0360  32 message slots (32 x 1152 = 36864 bytes)
    uint32_t     m_slotSentinel;      // +0x9360  sentinel after slot array
    uint8_t      _pad9364[0x44];      // +0x9364  padding
    uint32_t     m_tailSentinel;      // +0x93A8  tail sentinel
    // NOTE: Old field_0x0a20..field_0x3c40 entries were all within the
    // m_slots[32] array region (0x360-0x9360) and are now accessed via
    // m_slots[N].m_fieldXX instead. Some (0x35a8 = offset 13736) map to
    // specific slot payload offsets used by msgMsgSink_EF60_wrh.

    // ── constructor ──
    msgMsgSink();                               // @ 0x822ec7f8

    // ── virtual methods ──
    virtual ~msgMsgSink();                  // [0] @ 0x822808a0
    virtual void ScalarDtor(int flags); // [1] @ 0x82430180
    virtual int32_t vfn_3();  // [3] @ 0x82454b78
    virtual void InitializeExtendedSink(uint32_t autoRegisterFlag = 0);      // [8]  @ 0x82455698
    virtual int32_t BuildAllEvents(uint32_t userParam);                       // [9]  @ 0x824557c8
    virtual void* GetPayloadPtr();                                            // [11] @ 0x82455688
    virtual uint16_t GetPeerDataSize();                                       // [12] @ 0x82455630
    virtual uint16_t GetFieldTypeCode();                                      // [13] @ 0x82455640  (was: GetName)
    virtual void NotifySessionEvent();                                        // [14] @ 0x82455540
    virtual void InitializeExtendedSinkAlt(uint32_t autoRegisterFlag = 0);    // [17] @ 0x824559f0
    virtual int32_t CreateEvent(uint32_t userParam);                          // [18] @ 0x82455ab0
    virtual uint32_t GetSerializedSize();                                     // [19] @ 0x82455a60
    virtual void PostLoadProperties();  // [20] @ 0x8244ee88
    virtual void Validate();  // [21] @ 0x8244ee90
    virtual uint32_t CheckAndProcess();  // [22] @ 0x8244dd50
    virtual uint32_t ProcessMessage(uint32_t messageFlags);  // [23] @ 0x8244ddf8
    virtual int32_t GetStateFlagsLocked(uint32_t* outFlags);  // [24] @ 0x8244dff8
    virtual int32_t GenerateAndCleanup();  // [25] @ 0x8244dcf0
    virtual int32_t GetConnectionInfo(void* bufferOut, uint32_t sizeParam, uint32_t* totalSizeOut);  // [26] @ 0x8244e160
    virtual int32_t vfn_27(void* evtParam);  // [27] @ 0x8244e3b0
    virtual uint32_t UpdatePrioritiesLocked(void* priorityData);  // [28] @ 0x8244e4c0
    virtual uint32_t ApplyPrioritiesLocked(void* priorityData);  // [29] @ 0x8244e568
    virtual int32_t FindValidMessageSlot(uint32_t searchKey);  // [30] @ 0x8244e6d0
    virtual uint32_t SetPropertyLocked(uint32_t key, float value);  // [31] @ 0x8244f268
    virtual uint32_t GetPropertyLocked(uint32_t key, float* outValue);  // [32] @ 0x8244f330
    virtual uint32_t ProcessWithLock(uint32_t param);  // [33] @ 0x8244dec0
    virtual uint32_t SetMessageBuffer(void* param);  // [34] @ 0x8244e1d8
    virtual int32_t vfn_35(void* evtParam);  // [35] @ 0x8244e2a0
    virtual int32_t vfn_36(void* out);  // [36] @ 0x8244ea58
    virtual int32_t vfn_37();  // [37] @ 0x8244ef20
    virtual uint32_t GetStateFlags();  // [38] @ 0x8244df58
    virtual void ProcessPendingMessages();  // [39] @ 0x8244e050
    virtual void CleanupIfReady();  // [40] @ 0x8244e0c0
    virtual void ForwardToMatchHandler();  // [41] @ 0x82456688
    virtual uint32_t DispatchEventDefault();  // [42] @ 0x8244ed38
    virtual void ClearPointers();  // [43] @ 0x8244e138
    virtual int32_t vfn_44();  // [44] @ 0x82457b40
    virtual int32_t vfn_45(uint32_t flag);  // [45] @ 0x824577d0
    virtual uint32_t GetNestedObjectValue();  // [46] @ 0x8244e148
    virtual void FlushAndDisconnect();  // [49] @ 0x8244e628
    virtual void BeginDisconnect();  // [50] @ 0x8244e680
    virtual void SendEvent();  // [52] @ 0x8244db58
    virtual void* GetSessionPointer();  // [54] @ 0x8244ef38
    virtual void ForwardProcessMessage();  // [55] @ 0x8244f8a8
    virtual void vfn_56();  // [56] @ 0x82456e38
    virtual void vfn_57();  // [57] @ 0x82456eb0
    virtual void DispatchDefaultHandler();  // [59] @ 0x821efd10
    virtual void vfn_60();  // [60] @ 0x824564c0
    virtual void vfn_61();  // [61] @ 0x82457130
    virtual void vfn_62();  // [62] @ 0x82457c10
    virtual void vfn_63();  // [63] @ 0x82457540
    virtual void vfn_65();  // [65] @ 0x82456810
    virtual void vfn_66();  // [66] @ 0x82456920
    virtual void vfn_67();  // [67] @ 0x82456968
    virtual void ForwardMessageToSession(uint32_t param);  // [68] @ 0x82456f28
    virtual void vfn_75();  // [75] @ 0x82456278
    virtual void ForwardToLeaderboard();  // [77] @ 0x82457dd0
    virtual void ForwardToRageHandler();  // [78] @ 0x824514e8
    virtual void vfn_79();  // [79] @ 0x824513d0
    virtual void ForwardDispatchMessage();  // [89] @ 0x8244f8b0
    virtual void ForwardToStatsHandler();  // [95] @ 0x82457ff0
    virtual void vfn_105();  // [105] @ 0x82457ff8
    virtual void vfn_108();  // [108] @ 0x824580c0
    virtual void vfn_109();  // [109] @ 0x82456378
    virtual void vfn_113();  // [113] @ 0x82458218
    virtual void vfn_114();  // [114] @ 0x82458708
    virtual uint32_t GetNameLength();  // [115] @ 0x8244f7b8
    virtual void ForwardToSessionSync();  // [116] @ 0x824584f0
    virtual uint32_t Release();  // [118] @ 0x8246bc00
    virtual void* SendPulseToConnection();  // [119] @ 0x8244f768
    virtual void DispatchEventWithSessionInfo();  // [120] @ 0x824564a0
    virtual void vfn_121();  // [121] @ 0x82458a88
    virtual void vfn_122();  // [122] @ 0x824598a0
    virtual void DisconnectMatchingHandlers(void* key);  // [123] @ 0x82450610
    virtual void vfn_125();  // [125] @ 0x824505d0
    virtual void vfn_126();  // [126] @ 0x8244ff38
    virtual void vfn_128();  // [128] @ 0x8244fc80
    virtual int32_t RegisterMessageHandler(void* handler, uint32_t flags);  // [129] @ 0x8244fe80
    virtual uint32_t FlushPendingMessagesLocked();  // [130] @ 0x8244f9e8
    virtual int32_t QueryConnectionState(uint32_t* outConnected);  // [131] @ 0x8244fee8
    virtual void ForwardCleanupMessage();  // [147] @ 0x824505c8
    virtual void ForwardFinalizeMessage();  // [148] @ 0x824508a8

    // ── non-virtual methods (implemented) ──
    void InitializeExtended();  // @ 0x8245C078
    void ProcessMessageWithIndex(uint32_t param1, uint16_t msgIndex, uint32_t param2);  // @ 0x8244E978
    void DispatchVirtualMethod();  // @ 0x824542D0 [related to vtable slot 12]
    uint16_t GetNestedValue(void* dataPtr);  // @ 0x8244F490
    int32_t GenerateWithLock();  // @ 0x8244DCF0 (non-virtual wrapper)
    void CleanupSession();
    void SetActiveAndReleaseObject();
    void OnDisconnect();
    void OnReconnect();
    void ResetEventDispatch();
    uint32_t GetConnectionCount();
    void NotifyStateChange();
    void* CreateSessionLocked(uint32_t sessionParam, uint32_t flags);
    uint32_t QueryConnectionStatus(uint32_t* outStatus);
    uint16_t FindGamerByIndex(uint16_t index);
    void* GetSessionData();
    void ForwardToBaseWrite();
    void ForwardToBaseUpdate();
    void ForwardToBaseNotify();
    void ForwardToBaseProcess();
    void ForwardToEmbeddedObject();
    void* GetSessionLock();
    void* GetMessageBufferPtr();
    // GetPeerDataPtr() removed — unified with virtual slot 11 GetPayloadPtr().
    void ReplaceMessageObject(void* newObj);
};
