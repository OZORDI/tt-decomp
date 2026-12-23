/**
 * pcr_anim_events.hpp - events tied to frames of an animation clip
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * An event file lists clips (pcrAnimObserved), each with its events
 * (pcrAnimEvent). A creature owns one pcrAnimObserver, which looks up the
 * played clip in every loaded file and fires the events that were passed.
 *
 * The pcr classes are read from XML, so they derive from xmlDataNode. Offsets
 * in comments are those of the original 32-bit layout.
 */
#pragma once

#include "game/data/xml_data_node.hpp"
#include "game/data/xml_tree.hpp"

#include <cstdint>

struct AnimClip;
struct pcrAnimObserver;
struct pongCreature;

/** Type ids: each is the address of the variable that identifies the class. */
enum AnimEventTypeId : uint32_t {
    kTypeAnimEventMsg     = 0x825C9A7C,
    kTypeAnimEventMsgStr  = 0x825C9A80,
    kTypeAnimEventFootAud = 0x825C9A84,
    kTypeAnimEvent        = 0x825C9C60,
    kTypeAnimObserved     = 0x825C9D40,
};

/** Value of pcrAnimEvent::m_kind in a loaded resource. */
enum AnimEventKind : uint32_t {
    kEventFootContact = 0,
    kEventFootScuff   = 1,
    kEventFootStep    = 2,
    kEventFootStomp   = 3,
    kEventMsg         = 4,
    kEventMsgStr      = 5,
};

/** Base of all events (vtable @ 0x82028CE4). */
struct pcrAnimEvent : xmlDataNode {
    uint32_t  m_kind = 0;           // +0x10  AnimEventKind, used when a resource is loaded
    int32_t*  m_frames = nullptr;   // +0x14  XML "Frames": key frames that fire the event
    uint16_t  m_frameCount = 0;     // +0x18
    uint16_t  m_frameCapacity = 0;  // +0x1A
    float*    m_phases = nullptr;   // +0x1C  m_frames as fractions of the clip
    uint16_t  m_phaseCount = 0;     // +0x20
    uint16_t  m_phaseCapacity = 0;  // +0x22
    AnimClip* m_clip = nullptr;     // +0x24

    ~pcrAnimEvent() override;                      // [0]  @ 0x820DE640 (body 0x820DE690)
    bool IsType(uint32_t typeId) const override;   // [20] @ 0x820DE7D8
    void RegisterFields() override;                // [21] @ 0x820DE820
    virtual void Fire(pcrAnimObserver* observer) = 0;  // [23]

    /** Fires if a key lies between the two phases, both ends included. @ 0x820DE6F8 */
    bool FireIfPassed(pcrAnimObserver* observer, float previousPhase, float phase);

    /** Name used by msg_event_handler.cpp for slot 20. */
    bool MatchesType(uint32_t typeId) const { return IsType(typeId); }
};

/** Sound event of a foot (vtable @ 0x8202EBDC). */
struct pcrAnimEventFootAud : pcrAnimEvent {
    float m_volume = 0.0f;  // +0x28  XML "Volume"

    ~pcrAnimEventFootAud() override;               // [0]  @ 0x820EBD48
    bool IsType(uint32_t typeId) const override;   // [20] @ 0x820EBBD8
    void RegisterFields() override;                // [21] @ 0x820EBC30
    void Fire(pcrAnimObserver* observer) override;  // [23] @ 0x820EBC80
    virtual int GetMessageId() const = 0;          // [24]
};

/** Vtable @ 0x8202EC4C. */
struct pcrAnimEventFootContact : pcrAnimEventFootAud {
    const char* GetTypeName() const override;      // [22] @ 0x820DEAD8 (was GetKey)
    int GetMessageId() const override;             // [24] @ 0x820EBDA8
};

/** Vtable @ 0x8202ECBC. */
struct pcrAnimEventFootScuff : pcrAnimEventFootAud {
    const char* GetTypeName() const override;      // [22] @ 0x820DEAE8 (was GetKey)
    int GetMessageId() const override;             // [24] @ 0x820EBDB0
};

/** Vtable @ 0x8202ED2C. */
struct pcrAnimEventFootStep : pcrAnimEventFootAud {
    const char* GetTypeName() const override;      // [22] @ 0x820DEAF8 (was GetKey)
    int GetMessageId() const override;             // [24] @ 0x820EBDB8
};

/** Vtable @ 0x8202ED9C. */
struct pcrAnimEventFootStomp : pcrAnimEventFootAud {
    const char* GetTypeName() const override;      // [22] @ 0x820DEB08 (was GetKey)
    int GetMessageId() const override;             // [24] @ 0x820EBDC0
};

/** Posts a game message (vtable @ 0x8202EE3C). */
struct pcrAnimEventMsg : pcrAnimEvent {
    char*    m_messageName = nullptr;  // +0x28  XML "MsgName"
    uint16_t m_messageId = 0;          // +0x2C  0 = the name is unknown

    ~pcrAnimEventMsg() override;                   // [0]  @ 0x820EBDC8
    void PostLoadProperties() override;            // [2]  @ 0x820EBED8 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;   // [20] @ 0x820EBE30
    void RegisterFields() override;                // [21] @ 0x820EBE88
    const char* GetTypeName() const override;      // [22] @ 0x820DEB18 (was GetKey)
    void Fire(pcrAnimObserver* observer) override;  // [23] @ 0x820EBF30
    virtual void Post(pcrAnimObserver* observer);  // [24] @ 0x820EBF50
};

/** Posts a game message that carries a string (vtable @ 0x8202EEAC). */
struct pcrAnimEventMsg_s : pcrAnimEventMsg {
    char* m_payload = nullptr;  // +0x30  XML "PayloadStr"

    ~pcrAnimEventMsg_s() override;                 // [0]  @ 0x820EBF70
    bool IsType(uint32_t typeId) const override;   // [20] @ 0x820EBFF0
    void RegisterFields() override;                // [21] @ 0x820EC010
    const char* GetTypeName() const override;      // [22] @ 0x820DEB28 (was GetKey)
    void Post(pcrAnimObserver* observer) override;  // [24] @ 0x820EC088
};

/** The events of one clip (vtable @ 0x82028354). */
struct pcrAnimObserved : xmlDataNode {
    bool           m_isExclusive = false;  // +0x10  XML "Mutex": stop at the first event that fires
    char*          m_animName = nullptr;   // +0x14  XML "AnimName"
    pcrAnimEvent** m_events = nullptr;     // +0x18
    uint16_t       m_eventCount = 0;       // +0x1C
    uint16_t       m_eventCapacity = 0;    // +0x1E

    ~pcrAnimObserved() override;                   // [0]  @ 0x820CECA8
    void PostLoadChildren() override;              // [3]  @ 0x820CEDE8 (was OnChildrenLoaded)
    bool IsType(uint32_t typeId) const override;   // [20] @ 0x820CED38
    void RegisterFields() override;                // [21] @ 0x820CED80
    const char* GetTypeName() const override;      // [22] @ 0x820CED28 (was GetKey)
};

/** One loaded event file (vtable @ 0x820283C4). */
struct pcrAnimObserverHash {
    char*    m_name = nullptr;       // +0x04
    struct {
        void**   m_buckets = nullptr;
        uint16_t m_bucketCount = 0;
        uint16_t m_entryCount = 0;
    } m_observedByClip;              // +0x08  clip name to pcrAnimObserved*
    XmlTree  m_tree;                 // +0x10  owns the events

    virtual ~pcrAnimObserverHash();                // [0]  @ 0x820CF038
};

/** Fires the events of the clips that one creature plays (vtable @ 0x820283B8). */
struct pcrAnimObserver {
    int32_t               m_playerIndex = 0;    // +0x04
    pongCreature*         m_creature = nullptr;  // +0x08
    pcrAnimObserverHash** m_files = nullptr;    // +0x0C  not owned one by one
    uint16_t              m_fileCount = 0;      // +0x10
    uint16_t              m_fileCapacity = 0;   // +0x12

    virtual ~pcrAnimObserver();                    // [0]  @ 0x820CF3A8

    /** Fires the clip's events between two phases. @ 0x820CF420 */
    void OnClipPlayed(const char* clipName, float previousPhase, float phase);
};
