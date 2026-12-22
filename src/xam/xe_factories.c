/**
 * xe_factories.c - functions that allocate and initialise game objects
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * Most are factories the game calls through tables of function pointers, one
 * for each class that a data file can name. All fields have the original's
 * 32-bit layout, and vtable fields hold the guest address of the vtable. A
 * factory returns NULL if there is no memory.
 */

#include "xam/xe_buffers.h"

#include <stddef.h>
#include <string.h>

void* rage_Alloc(uint32_t byteCount);  /* operator new @ 0x820DEC88 (was xe_EC88) */

/* Fields shared by the nodes that the game's XML reader builds. */
typedef struct XmlNodeBase {
    uint32_t m_vtable;      /* +0x00 */
    uint32_t m_unk04;       /* +0x04 */
    uint32_t m_unk08;       /* +0x08 */
    uint32_t m_unk0C;       /* +0x0C */
} XmlNodeBase;

/* ── Animation ───────────────────────────────────────────────────────────── */

typedef struct PcrEmoteData {
    XmlNodeBase m_base;     /* +0x00  vtable 0x8202EB64 */
    uint32_t    m_unk10;    /* +0x10 */
    float       m_unk14;    /* +0x14 */
} PcrEmoteData;

/** AllocatePcrEmoteData @ 0x820EB958 | size: 0x8C */
void* AllocatePcrEmoteData(void)
{
    PcrEmoteData* const data = (PcrEmoteData*)rage_Alloc(sizeof(PcrEmoteData));
    if (data != NULL) {
        *data = (PcrEmoteData){ .m_base.m_vtable = 0x8202EB64u, .m_unk14 = 0.0f };
    }
    return data;
}

/* An object with two bases. Its class is not known. */
typedef struct Object82101E48 {
    XmlNodeBase m_first;    /* +0x00  vtable 0x82030154 */
    XmlNodeBase m_second;   /* +0x10  vtable 0x820301DC */
} Object82101E48;

/** AllocateVtableTrackedStruct32 @ 0x82101E48 | size: 0xA0 */
void* AllocateVtableTrackedStruct32(void)
{
    Object82101E48* const object = (Object82101E48*)rage_Alloc(sizeof(Object82101E48));
    if (object != NULL) {
        *object = (Object82101E48){
            .m_first.m_vtable = 0x82030154u, .m_second.m_vtable = 0x820301DCu,
        };
    }
    return object;
}

/* ── Object behind g_grcDevicePtr ────────────────────────────────────────── */

/* Second word of the object at 0x825CA0F0; 0 in the image. */
extern uint32_t g_unk825CA0F4;
extern uint32_t g_grcDevicePtr;      /* @ 0x8260637C */

typedef struct Object820FD6F8 {
    uint32_t m_unk00[3];        /* +0x00000 */
    uint8_t  m_unk0C[0x84];     /* +0x0000C  not initialised here */
    uint8_t  m_unk90;           /* +0x00090  set if g_unk825CA0F4 is 0 */
    uint8_t  m_unk91[4];        /* +0x00091 */
    uint8_t  m_unk95[3];        /* +0x00095 */
    uint32_t m_unk98;           /* +0x00098 */
    uint32_t m_unk9C[16];       /* +0x0009C */
    uint8_t  m_unkDC[0x188E4];  /* +0x000DC  not initialised here */
    uint8_t  m_unk189C0;        /* +0x189C0 */
    uint8_t  m_unk189C1;        /* +0x189C1 */
    uint8_t  m_unk189C2[0x1E];  /* +0x189C2 */
} Object820FD6F8;
_Static_assert(offsetof(Object820FD6F8, m_unk189C0) == 0x189C0, "flag offset");
_Static_assert(sizeof(Object820FD6F8) == 0x189E0, "size of the object at 0x820FD6F8");

/** xe_D6F8 @ 0x820FD6F8 | size: 0xFC */
void* xe_D6F8(void)
{
    Object820FD6F8* const object = (Object820FD6F8*)rage_Alloc(sizeof(Object820FD6F8));
    /* The global has 32 bits, so a host address is cut short here. */
    g_grcDevicePtr = (uint32_t)(uintptr_t)object;
    if (object == NULL) {
        return NULL;
    }

    memset(object->m_unk00, 0, sizeof(object->m_unk00));
    object->m_unk98 = 0;
    memset(object->m_unk9C, 0, sizeof(object->m_unk9C));
    object->m_unk189C0 = 0;
    object->m_unk189C1 = 0;
    object->m_unk90 = g_unk825CA0F4 == 0;
    memset(object->m_unk91, 1, sizeof(object->m_unk91));
    return object;
}

/* ── Game data nodes ─────────────────────────────────────────────────────── */

/** gdUnlockConditionMultiBounce factory @ 0x82213CA8 | size: 0x7C */
void* xe_3CA8(void)
{
    XmlNodeBase* const node = (XmlNodeBase*)rage_Alloc(sizeof(XmlNodeBase));
    if (node != NULL) {
        *node = (XmlNodeBase){ .m_vtable = 0x8204B244u };
    }
    return node;
}

typedef struct GdCSActionCharVisibleData {
    XmlNodeBase m_base;     /* +0x00  vtable 0x82077D1C */
    uint8_t     m_unk10;    /* +0x10 */
    int32_t     m_unk14;    /* +0x14 */
    uint8_t     m_unk18;    /* +0x18 */
} GdCSActionCharVisibleData;

/** gdCSActionCharVisibleData factory @ 0x823475F8 | size: 0x90 */
void* xe_75F8(void)
{
    GdCSActionCharVisibleData* const data =
        (GdCSActionCharVisibleData*)rage_Alloc(sizeof(GdCSActionCharVisibleData));
    if (data != NULL) {
        *data = (GdCSActionCharVisibleData){
            .m_base.m_vtable = 0x82077D1Cu, .m_unk10 = 1, .m_unk14 = -1, .m_unk18 = 1,
        };
    }
    return data;
}

/* ── Tips ────────────────────────────────────────────────────────────────── */

typedef struct TipDataBase {
    uint32_t    m_vtable;      /* +0x00 */
    uint32_t    m_unk04;       /* +0x04 */
    uint32_t    m_unk08;       /* +0x08  1 */
    uint32_t    m_tipKind;     /* +0x0C  different for each class: 0..7 but not 3 */
    uint8_t     m_unk10;       /* +0x10  1 except in noSoftShotsTipData */
    XmlNodeBase m_node;        /* +0x14  second base class */
} TipDataBase;

/* The part after +0x24 differs between the classes. */
typedef struct TipData {
    TipDataBase m_base;        /* +0x00 */
    int32_t     m_values[4];   /* +0x24 */
    float       m_unk34;       /* +0x34 */
} TipData;
_Static_assert(offsetof(TipData, m_values) == 0x24, "tip values offset");

/* The factories return the second base class, m_node, not the object's start. */

static void* GetNode(TipData* tip)
{
    return tip != NULL ? &tip->m_base.m_node : NULL;
}

/** Allocates `size` bytes, enough for the first valueCount values. */
static TipData* NewTipData(uint32_t size, uint32_t vtable, uint32_t nodeVtable,
                           uint32_t tipKind, const int32_t* values, uint32_t valueCount)
{
    TipData* const tip = (TipData*)rage_Alloc(size);
    if (tip != NULL) {
        tip->m_base = (TipDataBase){
            .m_vtable = vtable, .m_unk08 = 1, .m_tipKind = tipKind, .m_unk10 = 1,
            .m_node.m_vtable = nodeVtable,
        };
        memcpy(tip->m_values, values, valueCount * sizeof(values[0]));
    }
    return tip;
}

/** hitTipData factory @ 0x82115BE8 | size: 0xD0 */
void* xe_5BE8(void)
{
    static const int32_t kValues[] = { -1, -1, -1, -1 };
    TipData* const tip = NewTipData(56, 0x82043300u, 0x8204330Cu, 0, kValues, 4);
    if (tip != NULL) {
        tip->m_unk34 = -1.0f;   /* a variable @ 0x825C5938 */
    }
    return GetNode(tip);
}

/** serveTipData factory @ 0x82115CC8 | size: 0xC4 */
void* xe_5CC8(void)
{
    static const int32_t kValues[] = { -1, -1, -1, -1 };
    return GetNode(NewTipData(52, 0x82043398u, 0x820433A4u, 1, kValues, 4));
}

/** focusMeterTipData factory @ 0x82115DA0 | size: 0xC8 */
void* xe_5DA0(void)
{
    static const int32_t kValues[] = { 3, 0, 6 };
    return GetNode(NewTipData(48, 0x82043430u, 0x8204343Cu, 2, kValues, 3));
}

/** forcedFromTableCenterTipData factory @ 0x82115E78 | size: 0xBC */
void* xe_5E78(void)
{
    static const int32_t kValues[] = { 4, 4 };
    return GetNode(NewTipData(44, 0x820434A0u, 0x820434ACu, 4, kValues, 2));
}

/** noSoftShotsTipData factory @ 0x82115F48 | size: 0xC8 */
void* xe_5F48(void)
{
    static const int32_t kValues[] = { 2, 0, 48 };
    TipData* const tip = NewTipData(48, 0x82043510u, 0x8204351Cu, 5, kValues, 3);
    if (tip != NULL) {
        tip->m_base.m_unk10 = 0;
    }
    return GetNode(tip);
}

/** tooFarFromTableTipData factory @ 0x82116020 | size: 0xC4 */
void* xe_6020(void)
{
    static const int32_t kValues[] = { 2, 50 };
    return GetNode(NewTipData(44, 0x82043580u, 0x8204358Cu, 6, kValues, 2));
}

/** badSoftShotTipData factory @ 0x821160F8 | size: 0xC4 */
void* xe_60F8(void)
{
    static const int32_t kValues[] = { 2, 52 };
    return GetNode(NewTipData(44, 0x820435F0u, 0x820435FCu, 7, kValues, 2));
}

/* ── Other objects ───────────────────────────────────────────────────────── */

/* TODO 0x8214C530: allocates `count` 80-byte elements (a 4x4 matrix and four
 * words) for the object below, among other things. Not translated yet. */
void xe_C530(void* object, uint32_t count);

/** InitStructWith10WordsZero @ 0x8214C320 | size: 0x68 - a constructor. */
void* InitStructWith10WordsZero(void* object)
{
    memset(object, 0, 40);
    xe_C530(object, 1);
    return object;
}

/* TODO 0x821CD678: part of a large object's update. Not translated yet. */
void pg_D678_gen(void* object, int32_t index, int32_t count, int32_t value, int32_t unk);

extern void* g_pongMatchTiming;      /* @ 0x8271A2E8, clock at +0x30 */

/**
 * UpdateParamOffsetState @ 0x821CD5F8 | size: 0x80
 *
 * Works on three arrays inside an object of more than 420 KB.
 */
void UpdateParamOffsetState(void* object, int32_t index)
{
    enum {
        kCounts = 0x20000 - 0x5D45,   /* word index, +0x68AEC */
        kValues = 0x20000 - 0x5D43,   /* word index, +0x68AF4 */
        kTimes  = 0x20000 - 0x5CCB    /* word index, +0x68CD4 */
    };
    int32_t* const words = (int32_t*)object;

    const int32_t count = words[kCounts + index];
    if (count > 0) {
        pg_D678_gen(object, index, count, words[kValues + index], 1);
    }
    memcpy(&words[kTimes + index], (const uint8_t*)g_pongMatchTiming + 0x30, sizeof(float));
}
