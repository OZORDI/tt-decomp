/**
 * xam_utils.h - network session helpers and launch functions
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * The functions come from several classes whose names are not known. Objects
 * are in the original's layout, with 32-bit guest addresses.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── User and session objects ────────────────────────────────────────────── */

bool xam_9608_g(const void* object);                         /* @ 0x82369608 */
/** True if the object's user has an Xbox Live privilege. @ 0x82369758 */
bool xam_9758_g(const void* object, uint32_t privilege);
bool xam_F440_g(const void* object);                         /* @ 0x8236F440 */
bool xam_F460_g(const void* object);                         /* @ 0x8236F460 */
bool xam_F480(const void* object);                           /* @ 0x8236F480 */
bool xam_F4A0_g(const void* object);                         /* @ 0x8236F4A0 */
bool xam_F4C0_g(const void* object);                         /* @ 0x8236F4C0 */
bool xam_5FF8_w(const void* object);                         /* @ 0x82425FF8 */

/** Flags for creating an Xbox Live session. @ 0x8236FB20 and 0x8236FC58 */
uint32_t xam_FB20_g(int32_t sessionKind, const void* properties, uint32_t slotFlags, bool bRanked);
uint32_t xam_FC58(const void* session);

/* ── Named records of a session ──────────────────────────────────────────── */

bool xam_F2D8_g(const void* session, const char* name);      /* @ 0x8236F2D8 */
bool SinglesNetworkClient_F358_g(const void* session, const char* name);   /* @ 0x8236F358 */
int32_t xam_00A0_g(const void* session, const char* name);   /* @ 0x823700A0 */
void* xam_01A8_g(const void* session, const char* name);     /* @ 0x823701A8 */

/* ── Property lists ──────────────────────────────────────────────────────── */

int32_t xam_2030_g(const void* properties, uint32_t id);     /* @ 0x82372030 */
bool xam_1F78_g(const void* properties, int32_t index);      /* @ 0x82371F78 */
const void* xam_2560_g(const void* properties, int32_t index);   /* @ 0x82372560 */

/* ── Asynchronous task ───────────────────────────────────────────────────── */

void* xam_52F8_g(void* task);                                /* @ 0x823752F8 */
void* xam_18A0_fw(void* task);                               /* @ 0x823718A0 */
uint32_t xam_1978_wrh(void* task);                           /* @ 0x82371978 */
bool sysMemSimpleAllocator_7EA8_p44(void* lock);             /* @ 0x82187EA8 */

/* ── XAM library ─────────────────────────────────────────────────────────── */

/** XEnumerate. @ 0x82567948 */
uint32_t xam_7948_g(void* enumerator, void* buffer, uint32_t bufferSize, uint32_t* itemCount,
                    void* overlapped);
/** XUserCheckPrivilege. @ 0x8257B1A8 */
uint32_t xam_B1A8(uint32_t userIndex, uint32_t privilege, int32_t* pResult);
/** XLaunchNewImage. @ 0x82569010 */
void xam_9010_h(const char* path, uint32_t flags);
/** XShowDirtyDiscErrorUI. @ 0x825670E0 */
void xam_70E0(uint32_t userIndex);

#ifdef __cplusplus
}
#endif
