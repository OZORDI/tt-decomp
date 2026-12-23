/**
 * voice_chat.c - parts of the voice chat library linked into the game
 * Rockstar Presents Table Tennis
 *
 * Code between 0x8256A000 and 0x82575000. All structures have the original's
 * layout with 32-bit guest addresses. Class and field names are not known
 * except where a comment gives the reason.
 */

#include "xam/kernel.h"
#include "xam/voice.h"

#include <stdatomic.h>
#include <stddef.h>
#include <string.h>

typedef uint32_t GuestAddress;

static void* GuestPtr(GuestAddress address)
{
    return (void*)(uintptr_t)address;
}

/* ── Packet queues ───────────────────────────────────────────────────────── */

/* Status words of a packet are NTSTATUS codes. */
#define PACKET_PENDING   0x00000103u    /* STATUS_PENDING */
#define PACKET_CANCELLED 0xC0000001u    /* STATUS_UNSUCCESSFUL */

typedef struct VoicePacket {
    uint32_t     m_status;          /* +0x00 */
    uint32_t     m_completedSize;   /* +0x04 */
    GuestAddress m_pData;           /* +0x08 */
    uint32_t     m_dataSize;        /* +0x0C */
} VoicePacket;

typedef struct PacketNode {
    GuestAddress m_pPacket;         /* +0x00  VoicePacket */
    GuestAddress m_pNext;           /* +0x04 */
} PacketNode;

typedef struct PacketList {
    GuestAddress m_pHead;           /* +0x00 */
    GuestAddress m_pTail;           /* +0x04 */
} PacketList;

typedef struct PacketQueue {
    PacketList m_free;              /* +0x00 */
    PacketList m_used;              /* +0x08 */
} PacketQueue;

/** Takes the first node off a list, which must not be empty. */
static void PopFront(PacketList* list)
{
    PacketNode* const node = (PacketNode*)GuestPtr(list->m_pHead);
    if (list->m_pHead == list->m_pTail) {
        list->m_pTail = 0;
    }
    list->m_pHead = node->m_pNext;
    node->m_pNext = 0;
}

static void PushBack(PacketList* list, GuestAddress address)
{
    PacketNode* const tail = (PacketNode*)GuestPtr(list->m_pTail);
    if (tail != NULL) {
        tail->m_pNext = address;
    } else {
        list->m_pHead = address;
    }
    list->m_pTail = address;
}

/**
 * GetLinkedListCount @ 0x8256C5E8 | size: 0x20
 */
int GetLinkedListCount(const void* list)
{
    int count = 0;
    GuestAddress address = ((const PacketList*)list)->m_pHead;
    while (address != 0) {
        address = ((const PacketNode*)GuestPtr(address))->m_pNext;
        ++count;
    }
    return count;
}

/**
 * PacketQueue_FinishPacket @ 0x8256C608 (was xam_C608_2h) | size: 0x80
 *
 * Finishes the packet of a node and moves the node to the free list. A packet
 * that is still pending is marked as done. The node must be the first one in
 * use, or in no list. Returns the next node in use.
 */
GuestAddress PacketQueue_FinishPacket(void* queue, GuestAddress nodeAddress)
{
    PacketQueue* const self = (PacketQueue*)queue;
    PacketNode* const node = (PacketNode*)GuestPtr(nodeAddress);
    VoicePacket* const packet = (VoicePacket*)GuestPtr(node->m_pPacket);

    if (packet->m_status == PACKET_PENDING) {
        packet->m_status = STATUS_SUCCESS;
    }
    node->m_pPacket = 0;
    if (nodeAddress == self->m_used.m_pHead) {
        PopFront(&self->m_used);
    }
    node->m_pNext = 0;
    PushBack(&self->m_free, nodeAddress);
    return self->m_used.m_pHead;
}

typedef struct PacketStream {
    uint32_t     m_unk00;           /* +0x00 */
    GuestAddress m_pInput;          /* +0x04  PacketQueue or null */
    GuestAddress m_pOutputs[2];     /* +0x08  PacketQueue or null */
} PacketStream;

/** Cancels the first packet of a queue and returns it, or 0. */
static GuestAddress CancelFirst(PacketQueue* queue)
{
    const GuestAddress nodeAddress = queue->m_used.m_pHead;
    if (nodeAddress == 0) {
        return 0;
    }
    const GuestAddress packetAddress = ((PacketNode*)GuestPtr(nodeAddress))->m_pPacket;
    ((VoicePacket*)GuestPtr(packetAddress))->m_status = PACKET_CANCELLED;
    PacketQueue_FinishPacket(queue, nodeAddress);
    return packetAddress;
}

static void CancelAll(PacketQueue* queue)
{
    while (CancelFirst(queue) != 0) {
    }
}

/**
 * PacketStream_CancelPackets @ 0x8256C328 (was xam_C328_fw) | size: 0x130
 *
 * Cancels packets. With ppInput null, all packets of the input queue are
 * cancelled; otherwise the first one, which is returned there. ppOutput does
 * the same for the output queues, but then only outputIndex is looked at.
 */
int PacketStream_CancelPackets(void* stream, GuestAddress* ppInput, GuestAddress* ppOutput, uint32_t outputIndex)
{
    PacketStream* const self = (PacketStream*)stream;

    if (ppInput != NULL) {
        *ppInput = 0;
    }
    if (ppOutput != NULL) {
        *ppOutput = 0;
    }

    PacketQueue* const input = (PacketQueue*)GuestPtr(self->m_pInput);
    if (input != NULL) {
        if (ppInput != NULL) {
            *ppInput = CancelFirst(input);
        } else {
            CancelAll(input);
        }
    }

    for (uint32_t i = 0; i < 2; ++i) {
        PacketQueue* const output = (PacketQueue*)GuestPtr(self->m_pOutputs[i]);
        if (output == NULL) {
            continue;
        }
        if (ppOutput == NULL) {
            CancelAll(output);
        } else if (i == outputIndex) {
            *ppOutput = CancelFirst(output);
        }
    }
    return 0;
}

typedef struct VoiceMixer {
    uint8_t      m_unk00[0x50];
    GuestAddress m_pStreams[4];     /* +0x50  PacketStream; room for 4 at most */
    GuestAddress m_pNodes;          /* +0x60 */
    PacketList   m_streamLists[2];  /* +0x64  one for each stream */
    PacketList   m_list;            /* +0x74 */
    uint8_t      m_unk7C[0x0C];
    uint32_t     m_streamCount;     /* +0x88 */
} VoiceMixer;
_Static_assert(offsetof(VoiceMixer, m_streamCount) == 0x88, "stream count offset");

/**
 * VoiceMixer_CancelAll @ 0x82574780 (was xam_4780) | size: 0xBC - cancels everything and empties the lists.
 */
void VoiceMixer_CancelAll(void* mixer)
{
    VoiceMixer* const self = (VoiceMixer*)mixer;

    for (uint32_t i = 0; i < self->m_streamCount; ++i) {
        PacketStream_CancelPackets(GuestPtr(self->m_pStreams[i]), NULL, NULL, 0);
        while (self->m_streamLists[i].m_pHead != 0) {
            PopFront(&self->m_streamLists[i]);
        }
    }
    while (self->m_list.m_pHead != 0) {
        PopFront(&self->m_list);
    }
}

/* ── Packet descriptor and dispatch ──────────────────────────────────────── */

typedef struct PacketDescriptor {
    uint32_t m_unk00;       /* +0x00 */
    uint32_t m_unk04;       /* +0x04 */
    uint32_t m_unk08;       /* +0x08 */
    uint32_t m_unk0C;       /* +0x0C */
    uint32_t m_unk10;       /* +0x10 */
} PacketDescriptor;

/** xam_AB18_2hr @ 0x8256AB18 | size: 0x1C */
void xam_AB18_2hr(void* descriptor, uint32_t unk00, uint32_t unk04, uint32_t unk08, uint32_t unk10)
{
    *(PacketDescriptor*)descriptor = (PacketDescriptor){ unk00, unk04, unk08, 0, unk10 };
}

/* TODO 0x8256ADB0 and 0x8256AC20: move packets between the lists at +0x2C and
 * +0x34 of the object. Not translated yet. */
int xam_ADB0_g(void* object);
int phInst_AC20_p39(void* object);

/** xam_AFA0_sp @ 0x8256AFA0 | size: 0x14 */
int xam_AFA0_sp(void* object)
{
    const int32_t mode = *(const int32_t*)((const uint8_t*)object + 0x24);
    return mode == 1 ? xam_ADB0_g(object) : phInst_AC20_p39(object);
}

/* ── Small getters of three unknown classes ──────────────────────────────── */

/** xam_F948_2hr @ 0x8256F948 | size: 0x14 */
int xam_F948_2hr(const void* object, uint8_t* pValue)
{
    const GuestAddress address = *(const GuestAddress*)((const uint8_t*)object + 0x10);
    *pValue = (uint8_t)*(const uint16_t*)((const uint8_t*)GuestPtr(address) + 0x5C);
    return 0;
}

/** xam_D760_sp @ 0x8256D760 | size: 0x18 */
int xam_D760_sp(const void* object, uint32_t* pSize)
{
    (void)object;
    if (pSize != NULL) {
        *pSize = 6172;
    }
    return 0;
}

/** xam_D818_sp @ 0x8256D818 | size: 0x18 */
int xam_D818_sp(const void* object, uint32_t* pValue)
{
    if (pValue != NULL) {
        *pValue = *(const uint32_t*)((const uint8_t*)object + 8);
    }
    return 0;
}

/* ── Talkers ─────────────────────────────────────────────────────────────── */

enum { kNoUser = 4 };

/* How a worker shares a talker with the thread that resets it. */
enum TalkerState { kIdle = 0, kActive = 1, kInUse = 2, kStopping = 3 };

typedef struct VoiceTalker {
    uint32_t     m_userIndex;       /* +0x00  kNoUser when free */
    GuestAddress m_pMixer;          /* +0x04  VoiceMixer */
    uint32_t     m_voice;           /* +0x08  XVOICE_HANDLE */
    GuestAddress m_pEffects[5];     /* +0x0C  objects; the true limit is not known */
    uint32_t     m_effectCount;     /* +0x20 */
    uint8_t      m_unk24[0x24];
    _Atomic uint32_t m_state;       /* +0x48  TalkerState */
    uint8_t      m_unk4C[8];
    uint8_t      m_unk54[0x36];     /* +0x54 */
    uint8_t      m_unk8A[0x0A];
    uint8_t      m_overlapped[0x30];/* +0x94  request in progress; size not known */
    uint32_t     m_unkC4;           /* +0xC4 */
} VoiceTalker;
_Static_assert(offsetof(VoiceTalker, m_overlapped) == 0x94, "request offset");
_Static_assert(offsetof(VoiceTalker, m_unkC4) == 0xC4, "talker layout");

/** VoiceTalker_Stop @ 0x82570258 (was xam_0258) | size: 0x118 - stops a talker and frees it. */
void VoiceTalker_Stop(void* talker)
{
    VoiceTalker* const self = (VoiceTalker*)talker;
    XMsgCancelIORequest(self->m_overlapped, 1);

    while (atomic_load(&self->m_state) != kIdle) {
        uint32_t expected = kInUse;
        if (atomic_compare_exchange_strong(&self->m_state, &expected, kStopping)) {
            while (atomic_load(&self->m_state) != kIdle) {
                /* the worker sets it when it has finished */
            }
            break;
        }
        expected = kActive;
        atomic_compare_exchange_strong(&self->m_state, &expected, kIdle);
    }

    if (self->m_voice != 0) {
        XamVoiceClose((XVOICE_HANDLE)(uintptr_t)self->m_voice);
        self->m_voice = 0;
    }
    VoiceMixer_CancelAll(GuestPtr(self->m_pMixer));
    self->m_userIndex = kNoUser;

    for (uint32_t i = 0; i < self->m_effectCount; ++i) {
        void* const effect = GuestPtr(self->m_pEffects[i]);
        const GuestAddress* const vtable =
            (const GuestAddress*)GuestPtr(*(const GuestAddress*)effect);
        ((void (*)(void*))GuestPtr(vtable[3]))(effect);
    }
}

/* TODO 0x82574E80: clears a mixer, allocates its packets with 0x825742A8 and
 * queues them. Not translated yet. */
int32_t xam_4E80_w(void* mixer, uint32_t userIndex);

/* @ 0x82022BC4. Initial value of the talker's m_unk54; the meaning is not known. */
static const uint8_t kUnk82022BC4[0x36] = {
    [27] = 0x20, [29] = 0x20, [31] = 0x20, [33] = 0x20, [35] = 0x20, [37] = 0x20,
    [43] = 0x20, [45] = 0x20, [50] = 0x02, [51] = 0x20, [52] = 0x02, [53] = 0x20,
};

/** VoiceTalker_Start @ 0x82570968 (was xam_0968) | size: 0xB4 - gives a talker to a user. */
int32_t VoiceTalker_Start(void* talker, uint32_t userIndex)
{
    VoiceTalker* const self = (VoiceTalker*)talker;
    VoiceTalker_Stop(self);

    /* The original passes the address of m_voice. */
    XVOICE_HANDLE voice = NULL;
    int32_t result = XamVoiceCreate(userIndex, 15, &voice);
    self->m_voice = (uint32_t)(uintptr_t)voice;
    if (result >= 0) {
        result = xam_4E80_w(GuestPtr(self->m_pMixer), userIndex);
        self->m_userIndex = userIndex;
        self->m_unkC4 = 0x00026404;
        atomic_store(&self->m_state, kActive);
        memcpy(self->m_unk54, kUnk82022BC4, sizeof(self->m_unk54));
    }
    if (result < 0 && self->m_voice != 0) {
        XamVoiceClose((XVOICE_HANDLE)(uintptr_t)self->m_voice);
        self->m_voice = 0;
    }
    return result;
}

typedef struct VoiceEngine {
    uint8_t      m_unk000[0x0C];
    uint32_t     m_talkerCount;         /* +0x00C */
    uint8_t      m_unk010[0x438];
    GuestAddress m_pFreeTalkers[4];     /* +0x448 */
    GuestAddress m_pUserTalkers[4];     /* +0x458  by user index */
    uint8_t      m_unk468[0x90];
    RTL_CRITICAL_SECTION m_lock;        /* +0x4F8 */
    uint8_t      m_unk514[0x10];
    uint32_t     m_unk524;              /* +0x524  set to 1 once a user has a talker */
} VoiceEngine;
_Static_assert(offsetof(VoiceEngine, m_pUserTalkers) == 0x458, "user talkers offset");
_Static_assert(offsetof(VoiceEngine, m_lock) == 0x4F8, "lock offset");
_Static_assert(offsetof(VoiceEngine, m_unk524) == 0x524, "engine layout");

/**
 * VoiceEngine_AddTalker @ 0x8256DFF8 (was xam_DFF8_w) | size: 0xB8
 *
 * Takes the first free talker and gives it to a user. Returns E_FAIL if all
 * are taken. If it cannot be started the user keeps it all the same.
 */
int32_t VoiceEngine_AddTalker(void* engine, uint32_t userIndex)
{
    VoiceEngine* const self = (VoiceEngine*)engine;
    int32_t result = (int32_t)0x80004005u;

    RtlEnterCriticalSection(&self->m_lock);
    uint32_t index = 0;
    while (index < self->m_talkerCount && self->m_pFreeTalkers[index] == 0) {
        ++index;
    }
    if (index != self->m_talkerCount) {
        self->m_pUserTalkers[userIndex] = self->m_pFreeTalkers[index];
        self->m_pFreeTalkers[index] = 0;
        result = VoiceTalker_Start(GuestPtr(self->m_pUserTalkers[userIndex]), userIndex);
        if (result >= 0) {
            self->m_unk524 = 1;
        }
    }
    RtlLeaveCriticalSection(&self->m_lock);
    return result;
}
