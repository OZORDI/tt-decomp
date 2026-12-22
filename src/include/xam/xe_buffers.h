/**
 * xe_buffers.h - array allocation and object factories
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * None of this belongs to the Xbox system libraries. The functions come from
 * several parts of the game and were filed here together.
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * The engine's array header (rage::atArray). On the console it takes 8 bytes,
 * with a 32-bit address at +0, the count at +4 and the capacity at +6. A host
 * pointer is wider, so do not lay this type over guest memory.
 */
typedef struct XeBuffer {
    void*    data;
    uint16_t count;
    uint16_t capacity;
} XeBuffer;

/* ── xe_buffers.c ────────────────────────────────────────────────────────── */

/** Allocates `capacity` words. The count is not changed. @ 0x820C8E30 */
void AllocateU32Buffer(XeBuffer* buffer, uint32_t capacity);
/** The same, with the words set to 0. @ 0x820F3508 */
void AllocateU32BufferZeroed(XeBuffer* buffer, uint32_t capacity);
/** Allocates 6 words. @ 0x821362D0 */
void AllocateFixed6Capacity24Bytes(XeBuffer* buffer);
/** Allocates `elementCount` words and sets count and capacity to 0. @ 0x82134408 */
void AllocateU32AlignedWithCounter(XeBuffer* buffer, uint32_t elementCount);

/* These set the count, and allocate only if the array has no memory yet. */
void EnsureBufferInit8(XeBuffer* buffer);                                  /* @ 0x820F0DA0 */
void AllocateU16BufferOnce(XeBuffer* buffer, uint32_t newCapacity);        /* @ 0x820FFF00 */
void Allocate64ByteElementBuffer(XeBuffer* buffer, uint32_t newCapacity);  /* @ 0x8213CBD8 */
void xe_5A70(XeBuffer* buffer, uint32_t newCapacity);                      /* @ 0x82115A70 */

/* Copy constructors. */
void CopyVec16Buffer(XeBuffer* dest, const XeBuffer* src);                 /* @ 0x82247E78 */
void CopyU32Buffer(XeBuffer* dest, const XeBuffer* src);                   /* @ 0x820FD100 */

/** Allocates `capacity` 56-byte records with their default values. @ 0x820F0780 */
void xe_0780(XeBuffer* buffer, uint32_t capacity);

/* ── xe_factories.c ──────────────────────────────────────────────────────── */

void* AllocatePcrEmoteData(void);            /* @ 0x820EB958 */
void* AllocateVtableTrackedStruct32(void);   /* @ 0x82101E48 */
void* xe_D6F8(void);                         /* @ 0x820FD6F8 */
void* xe_3CA8(void);                         /* @ 0x82213CA8 gdUnlockConditionMultiBounce */
void* xe_75F8(void);                         /* @ 0x823475F8 gdCSActionCharVisibleData */
/* The tips return their second base class, 20 bytes into the object. */
void* xe_5BE8(void);                         /* @ 0x82115BE8 hitTipData */
void* xe_5CC8(void);                         /* @ 0x82115CC8 serveTipData */
void* xe_5DA0(void);                         /* @ 0x82115DA0 focusMeterTipData */
void* xe_5E78(void);                         /* @ 0x82115E78 forcedFromTableCenterTipData */
void* xe_5F48(void);                         /* @ 0x82115F48 noSoftShotsTipData */
void* xe_6020(void);                         /* @ 0x82116020 tooFarFromTableTipData */
void* xe_60F8(void);                         /* @ 0x821160F8 badSoftShotTipData */
void* InitStructWith10WordsZero(void* object);                  /* @ 0x8214C320 */
void  UpdateParamOffsetState(void* object, int32_t index);      /* @ 0x821CD5F8 */

#ifdef __cplusplus
}
#endif
