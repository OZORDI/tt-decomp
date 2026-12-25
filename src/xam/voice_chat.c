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
#include "xam/xapi.h"

#include <stdatomic.h>
#include <stddef.h>
#include <string.h>

typedef uint32_t GuestAddress;

static void* GuestPtr(GuestAddress address)
{
    return (void*)(uintptr_t)address;
}

static GuestAddress ToGuest(const void* object)
{
    return (GuestAddress)(uintptr_t)object;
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

/**
 * PacketQueue_Add @ 0x8256C688 (was xam_C688_w) | size: 0xA0
 *
 * Puts a packet, which is pending from now on, at the end of a queue. Fails
 * with the HRESULT of ERROR_INSUFFICIENT_BUFFER if no node is free.
 */
int32_t PacketQueue_Add(void* queue, VoicePacket* packet)
{
    PacketQueue* const self = (PacketQueue*)queue;
    const GuestAddress nodeAddress = self->m_free.m_pHead;
    if (nodeAddress == 0) {
        return (int32_t)0x8007007Au;
    }
    PopFront(&self->m_free);

    PacketNode* const node = (PacketNode*)GuestPtr(nodeAddress);
    packet->m_completedSize = 0;
    packet->m_status = PACKET_PENDING;
    node->m_pPacket = ToGuest(packet);
    node->m_pNext = 0;
    PushBack(&self->m_used, nodeAddress);
    return 0;
}

/** What a stream says about its packets. */
typedef struct StreamFormat {
    uint8_t  m_reserved[0x14];
    uint32_t m_blockSize;           /* +0x14  a packet should be a multiple of it */
    uint32_t m_packetSize;          /* +0x18 */
} StreamFormat;

typedef struct PacketStream {
    uint32_t     m_reservedAtStart; /* +0x00  purpose unknown */
    GuestAddress m_pInput;          /* +0x04  PacketQueue or null */
    GuestAddress m_pOutputs[2];     /* +0x08  PacketQueue or null */
    uint8_t      m_reservedAfterOutputs[8];
    GuestAddress m_pFormat;         /* +0x18  StreamFormat */
} PacketStream;

/** PacketStream_AddPacket @ 0x8256C1D8 (was xam_C1D8_w) | size: 0x24 - queue 2 is the input. */
int32_t PacketStream_AddPacket(void* stream, uint32_t queueIndex, VoicePacket* packet)
{
    PacketStream* const self = (PacketStream*)stream;
    return PacketQueue_Add(GuestPtr(queueIndex == 2 ? self->m_pInput : self->m_pOutputs[queueIndex]), packet);
}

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

/**
 * State of the ADPCM coder. The initial value has the numbers of G.726: 32 in all delayed
 * samples and differences, 544 as scale factor.
 */
typedef struct VoiceAdpcmState {
    uint8_t m_bytes[0x36];
} VoiceAdpcmState;

typedef struct VoiceMixer {
    GuestAddress m_pEngine;         /* +0x00  VoiceEngine */
    GuestAddress m_pTalker;         /* +0x04  VoiceTalker */
    GuestAddress m_pData;           /* +0x08  memory of all packets */
    uint32_t     m_packetCount;     /* +0x0C */
    uint32_t     m_startTick;       /* +0x10  milliseconds */
    uint8_t      m_reservedAfterTick[4];
    VoiceAdpcmState m_encoderState; /* +0x18  starts again with each new m_talkNumber */
    uint8_t      m_padding[2];
    GuestAddress m_pStreams[2];     /* +0x50  PacketStream */
    GuestAddress m_pStreamNodes[2]; /* +0x58  PacketNode, m_packetCount for each stream */
    GuestAddress m_pNodes;          /* +0x60 */
    PacketList   m_streamLists[2];  /* +0x64  one for each stream */
    PacketList   m_list;            /* +0x74 */
    GuestAddress m_pStreamPackets[2]; /* +0x7C  0x18 bytes each, one for each of those nodes */
    GuestAddress m_pPackets;        /* +0x84  MixerPacket, one for each node */
    uint32_t     m_streamCount;     /* +0x88 */
    /* What 0x82574498 finds out about each block of samples. */
    uint8_t      m_talkNumber;      /* +0x8C  one more each time the user begins to talk, and after 30 s of it */
    uint32_t     m_isTalking;       /* +0x90  IXHVEngine::IsLocalTalking returns it */
    uint32_t     m_talkThreshold;   /* +0x94  average amplitude above which it is speech: 600, while he talks 300 */
    uint32_t     m_talkHoldTime;    /* +0x98  ms that a pause may still last, 500 after each word */
    uint32_t     m_talkTime;        /* +0x9C  ms */
} VoiceMixer;
_Static_assert(offsetof(VoiceMixer, m_pStreams) == 0x50, "streams offset");
_Static_assert(offsetof(VoiceMixer, m_pPackets) == 0x84, "packets offset");
_Static_assert(offsetof(VoiceMixer, m_talkTime) == 0x9C, "mixer layout");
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

/**
 * Part of a request to Xbox Live (its constructor is 0x8256AA58), not of the voice
 * chat. Used by XFriendsCreateEnumerator and XInviteGetAcceptedInfo.
 */
typedef struct LiveRequestBuffer {
    GuestAddress m_pData;   /* +0x00  behind the request in the same block */
    uint32_t m_size;        /* +0x04  0x1000 */
    uint32_t m_usedSize;    /* +0x08  0 at the start, purpose not proven */
    uint32_t m_reserved;    /* +0x0C  always 0 */
    uint32_t m_flags;       /* +0x10  1 in both uses, purpose not proven */
} LiveRequestBuffer;

/** LiveRequestBuffer_Init @ 0x8256AB18 (was xam_AB18_2hr) | size: 0x1C */
void LiveRequestBuffer_Init(void* buffer, GuestAddress pData, uint32_t size, uint32_t usedSize, uint32_t flags)
{
    *(LiveRequestBuffer*)buffer = (LiveRequestBuffer){ pData, size, usedSize, 0, flags };
}

/* TODO 0x8256ADB0: as VoiceEndpoint_Send, but gives the packets to an XAudio
 * voice. It needs 0x8256D098, 0x8256CF88, 0x8256CA18 and 0x82460C08. Not
 * translated yet. */
int VoiceStream_ProcessOutput(void* object);
int VoiceEndpoint_Send(void* endpoint);

/** VoiceStream_Process @ 0x8256AFA0 | size: 0x14 (was xam_AFA0_sp) */
int VoiceStream_Process(void* object)
{
    const int32_t mode = *(const int32_t*)((const uint8_t*)object + 0x24);
    return mode == 1 ? VoiceStream_ProcessOutput(object) : VoiceEndpoint_Send(object);
}

/* ── Small getters of three unknown classes ──────────────────────────────── */

/**
 * VoiceDecoder_IsFrameFinished @ 0x8256F948 (was xam_F948_2hr) | size: 0x14
 *
 * A frame has two halves of 80 samples. The decoder (0x82572888) sets the word at
 * +0x5C to 0 after the first and to 1 after the second; the mixer (0x8256BF38) goes
 * on until it is 1.
 */
int VoiceDecoder_IsFrameFinished(const void* decoder, uint8_t* pIsFinished)
{
    const GuestAddress address = *(const GuestAddress*)((const uint8_t*)decoder + 0x10);
    *pIsFinished = (uint8_t)*(const uint16_t*)((const uint8_t*)GuestPtr(address) + 0x5C);
    return 0;
}

/** VoiceChatEffect_GetObjectSize @ 0x8256D760 | size: 0x18 (was xam_D760_sp) */
int VoiceChatEffect_GetObjectSize(const void* object, uint32_t* pSize)
{
    (void)object;
    if (pSize != NULL) {
        *pSize = 6172;
    }
    return 0;
}

/** VoiceChatEffect_GetContext @ 0x8256D818 | size: 0x18 (was xam_D818_sp) — slot 5, as in IXAudioEffect */
int VoiceChatEffect_GetContext(const void* object, uint32_t* pValue)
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

/** Settings of a user, from his profile and his privileges (0x8256FC50). */
enum VoiceSettings {
    kVoiceMuted          = 1 << 0,
    kVoiceThroughSpeakers = 1 << 1,
    kVoiceThroughHeadset = 1 << 2,
    kVoiceVolumeShift    = 8,                  /* 0 to 100 */
    kVoiceFriendsOnly    = 1 << 16,
    kVoiceEveryone       = 2 << 16,
    kVoiceAllowedMask    = 0x000F0000,         /* 0: he may not talk to anybody */
    kVoiceDefaultSettings = kVoiceEveryone | 100 << kVoiceVolumeShift | kVoiceThroughHeadset,
};

typedef struct VoiceTalker {
    uint32_t     m_userIndex;       /* +0x00  kNoUser when free */
    GuestAddress m_pMixer;          /* +0x04  VoiceMixer */
    uint32_t     m_voice;           /* +0x08  XVOICE_HANDLE */
    GuestAddress m_pEffects[5];     /* +0x0C  objects; the constructor makes 2 at most */
    uint32_t     m_effectCount;     /* +0x20 */
    GuestAddress m_pStreams[2];     /* +0x24  PacketStream */
    uint32_t     m_streamCount;     /* +0x2C */
    GuestAddress m_pPacketPool;     /* +0x30  memory of the 5 packets of m_freePackets */
    PacketList   m_freePackets;     /* +0x34 */
    uint8_t      m_reservedAfterPackets[0x0C];
    _Atomic uint32_t m_state;       /* +0x48  TalkerState */
    uint8_t      m_reservedAfterState[8];
    VoiceAdpcmState m_decoderState; /* +0x54 */
    uint8_t      m_padding[2];
    uint32_t     m_packetContext;   /* +0x8C  given to each packet of the mixer */
    GuestAddress m_pEngine;         /* +0x90  VoiceEngine */
    uint8_t      m_overlapped[0x1C];/* +0x94  request for the settings */
    GuestAddress m_pProfileSettings;     /* +0xB0  its result: voice muted, through speakers, volume */
    uint32_t     m_profileSettingsSize;  /* +0xB4 */
    float        m_volume;          /* +0xB8  0 to 1 */
    uint32_t     m_isReadingSettings;    /* +0xBC */
    uint32_t     m_isHeadsetPresent;     /* +0xC0  IXHVEngine::IsHeadsetPresent returns it */
    uint32_t     m_voiceSettings;   /* +0xC4  VoiceSettings */
} VoiceTalker;
_Static_assert(offsetof(VoiceTalker, m_overlapped) == 0x94, "request offset");
_Static_assert(offsetof(VoiceTalker, m_voiceSettings) == 0xC4, "talker layout");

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

/* ── Packets of the mixer ────────────────────────────────────────────────── */

typedef struct MixerPacket {
    VoicePacket m_packet;           /* +0x00 */
    uint32_t    m_reservedAfterPacket; /* +0x10  purpose unknown */
    uint32_t    m_context;          /* +0x14  that of the talker, 0 before it is submitted for the first time */
    uint32_t    m_reservedAtEnd;    /* +0x18  purpose unknown */
} MixerPacket;
_Static_assert(sizeof(MixerPacket) == 0x1C, "mixer packet layout");

/* Attributes of the three allocations, see XMemAlloc. */
#define MIXER_DATA_ATTRIBUTES    0x608A2002u
#define MIXER_PACKET_ATTRIBUTES  0x618A0009u
#define MIXER_NODE_ATTRIBUTES    0x618A0003u

/**
 * VoiceMixer_CreatePackets @ 0x825742A8 (was msgMsgSink_42A8_w) | size: 0x1F0
 *
 * Allocates the packets, unless it has them already, and gives each its part of
 * the memory. Returns E_OUTOFMEMORY if there is not enough.
 */
int32_t VoiceMixer_CreatePackets(void* mixer)
{
    VoiceMixer* const self = (VoiceMixer*)mixer;
    const uint32_t count = self->m_packetCount;

    uint32_t packetSize = 0;
    for (uint32_t i = 0; i < self->m_streamCount; ++i) {
        const PacketStream* const stream = (const PacketStream*)GuestPtr(self->m_pStreams[i]);
        const uint32_t size = ((const StreamFormat*)GuestPtr(stream->m_pFormat))->m_packetSize;
        if (size > packetSize) {
            packetSize = size;
        }
    }
    for (uint32_t i = 0; i < self->m_streamCount; ++i) {
        const PacketStream* const stream = (const PacketStream*)GuestPtr(self->m_pStreams[i]);
        const uint32_t blockSize = ((const StreamFormat*)GuestPtr(stream->m_pFormat))->m_blockSize;
        if (packetSize % blockSize != 0) {
            packetSize *= blockSize;
        }
    }

    if (self->m_pData == 0) {
        self->m_pData = ToGuest(XMemAlloc(packetSize * count, MIXER_DATA_ATTRIBUTES));
        self->m_pPackets = ToGuest(XMemAlloc(count * (uint32_t)sizeof(MixerPacket), MIXER_PACKET_ATTRIBUTES));
        self->m_pNodes = ToGuest(XMemAlloc(count * (uint32_t)sizeof(PacketNode), MIXER_NODE_ATTRIBUTES));
        if (self->m_pData == 0 || self->m_pPackets == 0 || self->m_pNodes == 0) {
            if (self->m_pNodes != 0) {
                XMemFree(GuestPtr(self->m_pNodes), MIXER_NODE_ATTRIBUTES);
                self->m_pNodes = 0;
            }
            if (self->m_pPackets != 0) {
                XMemFree(GuestPtr(self->m_pPackets), MIXER_PACKET_ATTRIBUTES);
                self->m_pPackets = 0;
            }
            if (self->m_pData != 0) {
                XMemFree(GuestPtr(self->m_pData), MIXER_DATA_ATTRIBUTES);
                self->m_pData = 0;
            }
            return (int32_t)0x8007000Eu;
        }
    }

    uint8_t* const data = (uint8_t*)GuestPtr(self->m_pData);
    MixerPacket* const packets = (MixerPacket*)GuestPtr(self->m_pPackets);
    PacketNode* const nodes = (PacketNode*)GuestPtr(self->m_pNodes);
    memset(data, 0, packetSize * count);
    memset(packets, 0, count * sizeof(MixerPacket));
    memset(nodes, 0, count * sizeof(PacketNode));
    for (uint32_t i = 0; i < count; ++i) {
        packets[i].m_packet.m_dataSize = packetSize;
        packets[i].m_packet.m_pData = ToGuest(data + i * packetSize);
        nodes[i].m_pPacket = ToGuest(&packets[i]);
    }
    return 0;
}

/**
 * VoiceMixer_SubmitPacket @ 0x82574630 (was xam_4630) | size: 0xD0
 *
 * Gives a packet to the voice of the talker and puts it in the list. If that is
 * not possible the packet is cancelled.
 */
void VoiceMixer_SubmitPacket(void* mixer, void* packetNode)
{
    VoiceMixer* const self = (VoiceMixer*)mixer;
    PacketNode* const node = (PacketNode*)packetNode;
    MixerPacket* const packet = (MixerPacket*)GuestPtr(node->m_pPacket);
    const VoiceTalker* const talker = (const VoiceTalker*)GuestPtr(self->m_pTalker);

    if (packet->m_context == 0) {
        packet->m_packet.m_dataSize /= 4;
    }
    packet->m_context = talker->m_packetContext;

    int32_t result = (int32_t)0x80004005u;
    if (talker->m_voice != 0 && (talker->m_voiceSettings & kVoiceAllowedMask) != 0) {
        result = XamVoiceSubmitPacket((XVOICE_HANDLE)(uintptr_t)talker->m_voice, 1, packet);
    }
    if (talker->m_voice == 0 || result < 0) {
        packet->m_packet.m_completedSize = packet->m_packet.m_dataSize;
        packet->m_packet.m_status = PACKET_CANCELLED;
    }
    node->m_pNext = 0;
    PushBack(&self->m_list, ToGuest(node));
}

/** VoiceMixer_Start @ 0x82574E80 (was xam_4E80_w) | size: 0x98 - submits all packets. Returns 0. */
int32_t VoiceMixer_Start(void* mixer)
{
    VoiceMixer* const self = (VoiceMixer*)mixer;
    const uint32_t count = self->m_packetCount;

    VoiceMixer_CancelAll(self);
    VoiceMixer_CreatePackets(self);
    for (uint32_t i = 0; i < count; ++i) {
        VoiceMixer_SubmitPacket(self, (PacketNode*)GuestPtr(self->m_pNodes) + i);
    }
    self->m_talkNumber = 0;
    self->m_isTalking = 0;
    self->m_talkHoldTime = 0;
    self->m_talkTime = 0;
    self->m_talkThreshold = 600;
    self->m_startTick = GetTickCount();
    return 0;
}

/** @ 0x82022BC4 */
static const VoiceAdpcmState kInitialAdpcmState = {{
    [27] = 0x20, [29] = 0x20, [31] = 0x20, [33] = 0x20, [35] = 0x20, [37] = 0x20,
    [43] = 0x20, [45] = 0x20, [50] = 0x02, [51] = 0x20, [52] = 0x02, [53] = 0x20,
}};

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
        result = VoiceMixer_Start(GuestPtr(self->m_pMixer));
        self->m_userIndex = userIndex;
        self->m_voiceSettings = kVoiceDefaultSettings;
        atomic_store(&self->m_state, kActive);
        memcpy(&self->m_decoderState, &kInitialAdpcmState, sizeof(self->m_decoderState));
    }
    if (result < 0 && self->m_voice != 0) {
        XamVoiceClose((XVOICE_HANDLE)(uintptr_t)self->m_voice);
        self->m_voice = 0;
    }
    return result;
}

typedef struct VoiceEngine {
    uint8_t      m_reservedAtStart[4];
    uint32_t     m_refCount;            /* +0x004 */
    uint32_t     m_remoteTalkerCount;   /* +0x008  the XHV_INIT_PARAMS begin here */
    uint32_t     m_talkerCount;         /* +0x00C */
    uint8_t      m_reservedAfterCounts[0x30];
    uint32_t     m_pTickVoice;          /* +0x040  XAudio voice; the end of each packet starts the next update */
    uint8_t      m_tickData[0x400];     /* +0x044  the packet */
    uint32_t     m_isTickQueued;        /* +0x444  see VoiceEngine_OnTickPlayed */
    GuestAddress m_pFreeTalkers[4];     /* +0x448 */
    GuestAddress m_pUserTalkers[4];     /* +0x458  by user index */
    GuestAddress m_pRemoteTalkers[8];   /* +0x468  m_remoteTalkerCount of them */
    uint8_t      m_reservedAfterTalkers[0x6C];
    uint32_t     m_dataReadyFlags;      /* +0x4F4  bit n: a packet of talker n was queued; see IXHVEngine */
    RTL_CRITICAL_SECTION m_lock;        /* +0x4F8 */
    uint8_t      m_reservedAfterLock[0x10];
    /* +0x524  after a change of the talkers, the sign-ins, the profiles or the friends */
    uint32_t     m_isSettingsUpdateNeeded;
} VoiceEngine;
_Static_assert(offsetof(VoiceEngine, m_pUserTalkers) == 0x458, "user talkers offset");
_Static_assert(offsetof(VoiceEngine, m_lock) == 0x4F8, "lock offset");
_Static_assert(offsetof(VoiceEngine, m_isSettingsUpdateNeeded) == 0x524, "engine layout");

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
            self->m_isSettingsUpdateNeeded = 1;
        }
    }
    RtlLeaveCriticalSection(&self->m_lock);
    return result;
}

/**
 * VoiceEngine_OnTickPlayed @ 0x8256DA10 | size: 0x10 (was msgMsgSink_DA10_p46)
 *
 * Callback of XAudio for the packet of m_pTickVoice (registered at 0x8256DCA0). The first
 * word of what it gets is the context, the engine.
 */
void VoiceEngine_OnTickPlayed(const GuestAddress* pContext)
{
    ((VoiceEngine*)GuestPtr(*pContext))->m_isTickQueued = 0;
}

/* ── Packets for the engine ──────────────────────────────────────────────── */

typedef struct VoiceEndpoint {
    uint32_t     m_reservedAtStart;     /* +0x00  purpose unknown */
    GuestAddress m_pTalker;             /* +0x04  VoiceTalker */
    GuestAddress m_pStream;             /* +0x08  PacketStream */
    uint32_t     m_queueIndex;          /* +0x0C  see PacketStream_AddPacket */
    uint8_t      m_reservedAfterQueue[0x10];
    GuestAddress m_pEngine;             /* +0x20  VoiceEngine */
    int32_t      m_mode;                /* +0x24 */
    uint8_t      m_reservedAfterMode[4];
    PacketList   m_filling;             /* +0x2C  the stream writes them */
    PacketList   m_sending;             /* +0x34 */
    uint8_t      m_talkNumber;          /* +0x3C  that of the mixer */
    uint16_t     m_sequence;            /* +0x3E  number of the next packet */
} VoiceEndpoint;
_Static_assert(offsetof(VoiceEndpoint, m_pEngine) == 0x20, "engine offset");
_Static_assert(offsetof(VoiceEndpoint, m_sequence) == 0x3E, "endpoint layout");

/**
 * VoiceEndpoint_Refill @ 0x8256AB80 (was util_AB80) | size: 0x9C
 *
 * Clears a packet and gives it to the stream again. If the stream does not take
 * it, it counts as filled with silence.
 */
void VoiceEndpoint_Refill(void* endpoint, void* packetNode)
{
    VoiceEndpoint* const self = (VoiceEndpoint*)endpoint;
    PacketNode* const node = (PacketNode*)packetNode;
    VoicePacket* const packet = (VoicePacket*)GuestPtr(node->m_pPacket);

    memset(GuestPtr(packet->m_pData), 0, packet->m_completedSize);
    if (PacketStream_AddPacket(GuestPtr(self->m_pStream), self->m_queueIndex, packet) < 0) {
        packet->m_status = STATUS_SUCCESS;
        packet->m_completedSize = packet->m_dataSize;
    }
    node->m_pNext = 0;
    PushBack(&self->m_filling, ToGuest(node));
}

/** The first packet of a list, or null if it is still pending or there is none. */
static VoicePacket* FirstFinished(const PacketList* list)
{
    if (list->m_pHead == 0) {
        return NULL;
    }
    VoicePacket* const packet = (VoicePacket*)GuestPtr(((PacketNode*)GuestPtr(list->m_pHead))->m_pPacket);
    return packet->m_status != PACKET_PENDING ? packet : NULL;
}

/**
 * VoiceEndpoint_Send @ 0x8256AC20 (was phInst_AC20_p39) | size: 0x190
 *
 * Refills the packets that were sent, then numbers the packets that the stream
 * has filled and passes them on.
 */
int VoiceEndpoint_Send(void* endpoint)
{
    VoiceEndpoint* const self = (VoiceEndpoint*)endpoint;

    while (FirstFinished(&self->m_sending) != NULL) {
        void* const node = GuestPtr(self->m_sending.m_pHead);
        PopFront(&self->m_sending);
        VoiceEndpoint_Refill(self, node);
    }

    VoicePacket* packet;
    while ((packet = FirstFinished(&self->m_filling)) != NULL) {
        const GuestAddress nodeAddress = self->m_filling.m_pHead;
        PopFront(&self->m_filling);
        if (packet->m_status != STATUS_SUCCESS) {
            VoiceEndpoint_Refill(self, GuestPtr(nodeAddress));
            continue;
        }

        const VoiceTalker* const talker = (const VoiceTalker*)GuestPtr(self->m_pTalker);
        self->m_talkNumber = ((const VoiceMixer*)GuestPtr(talker->m_pMixer))->m_talkNumber;
        if (self->m_sequence > 0x1000) {
            self->m_sequence = 0;
        }
        /* The header is the word in front of the data. */
        ((uint16_t*)GuestPtr(packet->m_pData))[-1] =
            (uint16_t)((self->m_talkNumber << 12) | (self->m_sequence & 0x0FFF));
        ++self->m_sequence;

        packet->m_status = PACKET_PENDING;
        packet->m_completedSize = 0;
        PushBack(&self->m_sending, nodeAddress);
        ((VoiceEngine*)GuestPtr(self->m_pEngine))->m_dataReadyFlags |= 1u << talker->m_userIndex;
    }
    return 0;
}
