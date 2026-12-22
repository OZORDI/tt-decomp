/**
 * xam_shims.c - XAM and Win32 imports for the host
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * Input and users are in input.c, networking in network.c.
 */

#include "xam/input.h"
#include "xam/kernel.h"

#include <stdio.h>
#include <stdlib.h>

void Crt_SetLastError(int32_t error);
void XamLoaderTerminateTitle(void);
void game_CrtFatalExit_thunk(int32_t status);   /* records an NTSTATUS as last error @ 0x8242BF10 */

/**
 * CreateEventA @ 0x82566C88 | size: 0x98
 *
 * Returns a handle for NtSetEvent and NtWaitForSingleObjectEx, or NULL. Names
 * are not supported: the event is made without one.
 */
void* xam_CreateEvent(void* attributes, int manualReset, int initialState, const char* name)
{
    (void)attributes;
    (void)name;

    HANDLE handle = NULL;
    const NTSTATUS status =
        NtCreateEvent(&handle, 0x1F0003, NULL,
                      manualReset ? NotificationEvent : SynchronizationEvent,
                      (uint32_t)initialState);
    if (status < 0) {
        game_CrtFatalExit_thunk(status);
        return NULL;
    }
    Crt_SetLastError(0);
    return handle;
}

/** CreateSemaphoreA @ 0x82566D28 | size: 0x98 - names are not supported. */
void* xam_6D28_g(void* attributes, int32_t initialCount, int32_t maximumCount, const char* name)
{
    (void)attributes;
    (void)name;

    HANDLE handle = NULL;
    const NTSTATUS status =
        NtCreateSemaphore(&handle, 0x1F0003, NULL, initialCount, maximumCount);
    if (status < 0) {
        game_CrtFatalExit_thunk(status);
        return NULL;
    }
    Crt_SetLastError(0);
    return handle;
}

/* ── Console settings ────────────────────────────────────────────────────── */

/** 1 = English. The host's own language is not consulted. @ 0x82585CFC */
uint32_t XGetLanguage(void)
{
    return 1;
}

/** Not implemented: there is no console configuration. @ 0x82585DAC */
int32_t ExGetXConfigSetting(uint32_t category, uint32_t setting, void* value,
                            uint32_t valueSize, uint32_t* requiredSize)
{
    (void)category;
    (void)setting;
    (void)value;
    (void)valueSize;
    (void)requiredSize;
    return (int32_t)STATUS_NOT_IMPLEMENTED;
}

/** There is no XEX header, so no privilege bit is set. @ 0x82585DBC */
int xe_XexCheckEcutablePrivilege_5DBC(uint32_t privilege)
{
    (void)privilege;
    return 0;
}

/* ── System screens ──────────────────────────────────────────────────────── */

/** Prints UTF-16 text; characters outside ASCII become '?'. */
static void PrintWide(const uint16_t* text)
{
    for (; text != NULL && *text != 0; ++text) {
        fputc(*text < 0x80 ? *text : '?', stderr);
    }
    fputc('\n', stderr);
}

/**
 * XamShowMessageBoxUIEx @ 0x82585CEC
 *
 * Prints the message and answers with the first button at once. An overlapped
 * call would need its completion reported, which is not implemented, so it fails.
 */
uint32_t xam_XamShowMessageBoxUIEx_5CEC(uint32_t user, const uint16_t* title,
                                        const uint16_t* text, uint32_t buttonCount,
                                        const uint16_t* const* buttons, uint32_t focusedButton,
                                        uint32_t flags, uint32_t* pressedButton, void* overlapped)
{
    (void)user;
    (void)buttonCount;
    (void)buttons;
    (void)focusedButton;
    (void)flags;

    PrintWide(title);
    PrintWide(text);
    if (overlapped != NULL) {
        return 1627;    /* ERROR_FUNCTION_FAILED */
    }
    if (pressedButton != NULL) {
        *pressedButton = 0;
    }
    return ERROR_SUCCESS;
}

/* ── Content and other titles ────────────────────────────────────────────── */

/** XamEnumerate. Not implemented: no enumerator can be created. @ 0x825861FC */
uint32_t XamEnumerate(void* enumerator, uint32_t flags, void* buffer, uint32_t bufferSize,
                      uint32_t* itemCount, void* overlapped)
{
    (void)enumerator;
    (void)flags;
    (void)buffer;
    (void)bufferSize;
    (void)overlapped;
    if (itemCount != NULL) {
        *itemCount = 0;
    }
    return 6;           /* ERROR_INVALID_HANDLE */
}

/** XamLoaderLaunchTitle. The host cannot start another title: this one ends. @ 0x8258620C */
void XamLoaderLaunchTitle(const char* path, uint32_t flags)
{
    fprintf(stderr, "[XAM] XamLoaderLaunchTitle(%s, 0x%X)\n", path != NULL ? path : "dashboard",
            flags);
    XamLoaderTerminateTitle();
}
