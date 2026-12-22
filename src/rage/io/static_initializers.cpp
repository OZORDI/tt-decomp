/**
 * static_initializers.cpp — start-up and exit thunks for global objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdint>
#include <cstdlib>
#include <cstring>

// Forward declarations for CRT helpers used below
extern "C" {
void fiAsciiTokenizer_InvokeWithSixArgs(void* a, void* b, void* c, void* d, void* e, void* f);
void fiAsciiTokenizer_InvokeWithTwoArgs(void* a, void* b);
void fiAsciiTokenizer_InvokeWithTwoArgsAlt(void* a, void* b);
void RtlInitAnsiString(void* ansiStr, const char* str);
void _nt_process_ansi_string(void* ansiStr);
void fiAsciiTokenizer_ConstructGlobal(void* obj, const char* name, void* arg);
void fiAsciiTokenizer_ConstructGlobalAlt(void* obj, const char* name, void* arg);
extern "C" void rage_free(void* ptr);
void parStructure_Install(void* obj);
void rage_RegisterParSubsystemHandler(void* obj);
void atSingleton_dtor(void* obj, int mode);
}

// ── Static initializer registration (atexit pattern) ───────────────────────

/**
 * _static_init_reg_0 @ 0x8257EE28 | size: 0x40
 *
 * Static initializer: calls fiAsciiTokenizer_ConstructGlobal to construct a global
 * object, then registers its destructor via atexit().
 */
void _static_init_reg_0() {
    extern void* g_staticObj0;
    extern const char g_staticName0[];
    fiAsciiTokenizer_ConstructGlobal(&g_staticObj0, g_staticName0, nullptr);
    extern void (*g_staticDtor0)();
    atexit(g_staticDtor0);
}

/**
 * _static_init_reg_1 @ 0x8257EE88 | size: 0x40
 *
 * Static initializer: constructs global object and registers destructor.
 */
void _static_init_reg_1() {
    extern void* g_staticObj1;
    extern const char g_staticName1[];
    fiAsciiTokenizer_ConstructGlobal(&g_staticObj1, g_staticName1, nullptr);
    extern void (*g_staticDtor1)();
    atexit(g_staticDtor1);
}

/**
 * _static_init_reg_2 @ 0x8257EEC8 | size: 0x40
 *
 * Static initializer: constructs global object and registers destructor.
 */
void _static_init_reg_2() {
    extern void* g_staticObj2;
    extern const char g_staticName2[];
    fiAsciiTokenizer_ConstructGlobal(&g_staticObj2, g_staticName2, nullptr);
    extern void (*g_staticDtor2)();
    atexit(g_staticDtor2);
}

/**
 * _static_init_reg_3 @ 0x8257EF08 | size: 0x40
 *
 * Static initializer: constructs global object and registers destructor.
 */
void _static_init_reg_3() {
    extern void* g_staticObj3;
    extern const char g_staticName3[];
    fiAsciiTokenizer_ConstructGlobal(&g_staticObj3, g_staticName3, nullptr);
    extern void (*g_staticDtor3)();
    atexit(g_staticDtor3);
}

/**
 * _static_init_reg_4 @ 0x8257EF48 | size: 0x40
 *
 * Static initializer: constructs global object via fiAsciiTokenizer_ConstructGlobalAlt
 * and registers destructor via atexit().
 */
void _static_init_reg_4() {
    extern void* g_staticObj4;
    extern const char g_staticName4[];
    fiAsciiTokenizer_ConstructGlobalAlt(&g_staticObj4, g_staticName4, nullptr);
    extern void (*g_staticDtor4)();
    atexit(g_staticDtor4);
}

/**
 * _static_init_reg_5 @ 0x8257EF88 | size: 0x40
 *
 * Static initializer: constructs global object via fiAsciiTokenizer_ConstructGlobalAlt
 * and registers destructor via atexit().
 */
void _static_init_reg_5() {
    extern void* g_staticObj5;
    extern const char g_staticName5[];
    fiAsciiTokenizer_ConstructGlobalAlt(&g_staticObj5, g_staticName5, nullptr);
    extern void (*g_staticDtor5)();
    atexit(g_staticDtor5);
}

/**
 * _static_init_reg_6 @ 0x8257EFC8 | size: 0x40
 *
 * Static initializer: constructs global object and registers destructor.
 */
void _static_init_reg_6() {
    extern void* g_staticObj6;
    extern const char g_staticName6[];
    fiAsciiTokenizer_ConstructGlobal(&g_staticObj6, g_staticName6, nullptr);
    extern void (*g_staticDtor6)();
    atexit(g_staticDtor6);
}

// ── Static destructor registrations (at-exit cleanup) ──────────────────────

/**
 * _static_dtor_free_0 @ 0x82583F28 | size: 0x40
 *
 * Static destructor: checks if buffer is SSO (internal), if not frees
 * the heap allocation via sysMemAllocator_Free.
 */
void _static_dtor_free_0() {
    extern char g_dtorObj0[];
    char* obj = g_dtorObj0;
    char* ssoBuffer = obj + 16;
    if (*reinterpret_cast<void**>(obj + 20) != ssoBuffer) {
        void* ptr = *reinterpret_cast<void**>(obj);
        if (ptr) {
            rage_free(ptr);
        }
    }
}

/**
 * _static_dtor_free_1 @ 0x82583F68 | size: 0x40
 *
 * Static destructor: SSO check + conditional free.
 */
void _static_dtor_free_1() {
    extern char g_dtorObj1[];
    char* obj = g_dtorObj1;
    char* ssoBuffer = obj + 16;
    if (*reinterpret_cast<void**>(obj + 20) != ssoBuffer) {
        void* ptr = *reinterpret_cast<void**>(obj);
        if (ptr) {
            rage_free(ptr);
        }
    }
}

/**
 * _static_dtor_free_2 @ 0x82583FA8 | size: 0x40
 *
 * Static destructor: checks larger SSO buffer (offset +32/+36) + conditional free.
 */
void _static_dtor_free_2() {
    extern char g_dtorObj2[];
    char* obj = g_dtorObj2;
    char* ssoBuffer = obj + 32;
    if (*reinterpret_cast<void**>(obj + 36) != ssoBuffer) {
        void* ptr = *reinterpret_cast<void**>(obj);
        if (ptr) {
            rage_free(ptr);
        }
    }
}

/**
 * _static_dtor_free_3 @ 0x82583FE8 | size: 0x40
 *
 * Static destructor: SSO check + conditional free.
 */
void _static_dtor_free_3() {
    extern char g_dtorObj3[];
    char* obj = g_dtorObj3;
    char* ssoBuffer = obj + 16;
    if (*reinterpret_cast<void**>(obj + 20) != ssoBuffer) {
        void* ptr = *reinterpret_cast<void**>(obj);
        if (ptr) {
            rage_free(ptr);
        }
    }
}

/**
 * _static_dtor_free_4 @ 0x82584028 | size: 0x40
 *
 * Static destructor: SSO check + conditional free.
 */
void _static_dtor_free_4() {
    extern char g_dtorObj4[];
    char* obj = g_dtorObj4;
    char* ssoBuffer = obj + 16;
    if (*reinterpret_cast<void**>(obj + 20) != ssoBuffer) {
        void* ptr = *reinterpret_cast<void**>(obj);
        if (ptr) {
            rage_free(ptr);
        }
    }
}

/**
 * _static_dtor_free_5 @ 0x82584068 | size: 0x40
 *
 * Static destructor: SSO check + conditional free.
 */
void _static_dtor_free_5() {
    extern char g_dtorObj5[];
    char* obj = g_dtorObj5;
    char* ssoBuffer = obj + 16;
    if (*reinterpret_cast<void**>(obj + 20) != ssoBuffer) {
        void* ptr = *reinterpret_cast<void**>(obj);
        if (ptr) {
            rage_free(ptr);
        }
    }
}

/**
 * _static_dtor_free_6 @ 0x825840A8 | size: 0x40
 *
 * Static destructor: checks larger SSO buffer (offset +32/+36) + conditional free.
 */
void _static_dtor_free_6() {
    extern char g_dtorObj6[];
    char* obj = g_dtorObj6;
    char* ssoBuffer = obj + 32;
    if (*reinterpret_cast<void**>(obj + 36) != ssoBuffer) {
        void* ptr = *reinterpret_cast<void**>(obj);
        if (ptr) {
            rage_free(ptr);
        }
    }
}

/**
 * _static_dtor_free_7 @ 0x825840E8 | size: 0x40
 *
 * Static destructor: checks larger SSO buffer (offset +32/+36) + conditional free.
 */
void _static_dtor_free_7() {
    extern char g_dtorObj7[];
    char* obj = g_dtorObj7;
    char* ssoBuffer = obj + 32;
    if (*reinterpret_cast<void**>(obj + 36) != ssoBuffer) {
        void* ptr = *reinterpret_cast<void**>(obj);
        if (ptr) {
            rage_free(ptr);
        }
    }
}

/**
 * _static_dtor_free_8 @ 0x82584128 | size: 0x40
 *
 * Static destructor: SSO check + conditional free.
 */
void _static_dtor_free_8() {
    extern char g_dtorObj8[];
    char* obj = g_dtorObj8;
    char* ssoBuffer = obj + 16;
    if (*reinterpret_cast<void**>(obj + 20) != ssoBuffer) {
        void* ptr = *reinterpret_cast<void**>(obj);
        if (ptr) {
            rage_free(ptr);
        }
    }
}

// ── Static init callbacks (pointer stores to global table) ─────────────────

/**
 * _static_init_set_handler_0 @ 0x82583F08 | size: 0xC
 *
 * Loads static address and tail-calls parStructure_Install handler registration.
 */
void _static_init_set_handler_0() {
    extern char g_handlerObj0[];
    parStructure_Install(g_handlerObj0);
}

/**
 * _static_init_set_handler_1 @ 0x82583F18 | size: 0xC
 *
 * Loads static address and tail-calls rage_RegisterParSubsystemHandler handler registration.
 */
void _static_init_set_handler_1() {
    extern char g_handlerObj1[];
    rage_RegisterParSubsystemHandler(g_handlerObj1);
}

/**
 * _static_init_store_ptr_0 @ 0x82584168 | size: 0x14
 *
 * Stores a static function pointer into a global dispatch table at offset +112.
 */
void _static_init_store_ptr_0() {
    extern void** g_dispatchTable;
    extern void* g_handlerFunc;
    g_dispatchTable[28] = g_handlerFunc;  // offset 112 / 4
}

/**
 * _static_init_store_ptr_1 @ 0x825841B0 | size: 0x14
 *
 * Stores a static function pointer into a global dispatch table at offset +116.
 */
void _static_init_store_ptr_1() {
    extern void** g_dispatchTable;
    extern void* g_handlerFunc;
    g_dispatchTable[29] = g_handlerFunc;  // offset 116 / 4
}

/**
 * _static_dtor_notify @ 0x82584180 | size: 0x2C
 *
 * Static destructor that checks reference count field (+6 as uint16),
 * and if nonzero, loads the object pointer from +0 and tail-calls
 * atSingleton_dtor_2290 with mode=3.
 */
void _static_dtor_notify() {
    extern char g_dtorNotifyObj[];
    uint16_t refCount = *reinterpret_cast<uint16_t*>(g_dtorNotifyObj + 6);
    if (refCount == 0) {
        return;
    }
    void* obj = *reinterpret_cast<void**>(g_dtorNotifyObj);
    if (!obj) {
        return;
    }
    atSingleton_dtor(obj, 3);
}
