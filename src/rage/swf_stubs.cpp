/**
 * swf_stubs.cpp — placeholders for functions of the SWF player and the page groups
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "swf_internal.hpp"

// ============================================================================
// Stubs pending full implementation — pg_/PageGroup/swf*/hudFlashBase/Dialog
// (moved from src/stubs.cpp and src/stubs_final.cpp). These bodies remain
// as no-ops until their callees (pg_5B10_fw, pg_5BC8_fw, pg_80D0, sysThread_WaitTimeout,
// UpdatePageGroup, pg_6C80_g, pongCameraMgr_5CE8_2hr, etc.) are themselves lifted.
// ============================================================================

// Forward decls for typed params used below.
struct TransitionParams;
struct TransitionFlags;

// ── pg_* / PageGroup / Dialog / TextEntry / CreditsRoll ─────────────────────
void* PageGroupNames_ResolveByHandle(void* namesMgr) { (void)namesMgr; return nullptr; }
void* PageGroupNames_ResolveByHandle(void* namesMgr, int handle) { (void)namesMgr; (void)handle; return nullptr; }
void PostPageGroupMessage_Internal(int messageId, int param1, int param2, int param3) { (void)messageId; (void)param1; (void)param2; (void)param3; }
void GeneratePageGroupCommands(void) {}

extern "C" void UpdatePageGroup(void* eventHandle) {
    // Binary symbol sysIpcSetEvent @ 0x82566C40 (was pg_6C40_g) is an NtSetEvent wrapper.  The
    // historical compatibility name is misleading, but callers depend on it.
    (void)NtSetEvent(eventHandle, nullptr);
}
extern "C" void pgBase_AcquireRef(void* a, int b) { (void)a; (void)b; }

void PageGroup_DispatchEventCompat(void* group, void* event, int eventType,
                                   unsigned int* outResult, int flags) {
    (void)group; (void)event; (void)eventType; (void)outResult; (void)flags;
}
void pgPageGroup_DispatchEvent(void* group, void* event, int eventType,
                               unsigned int* outResult, int flags) {
    PageGroup_DispatchEventCompat(group, event, eventType, outResult, flags);
}

void* PageGroup_GetTextEntry(void* a, const char* b) { (void)a; (void)b; return nullptr; }
void* PageGroup_LookupText(uint32_t a, const char* b) { (void)a; (void)b; return nullptr; }
void PageGroup_Register(void* a) { (void)a; }
void* PageGroup_SetState(void* a) { (void)a; return nullptr; }

extern "C" {
void DestroyPageGroup(void* group) { (void)group; }
int GetPageGroupState(void* group) { (void)group; return 0; }
void ProcessPageGroupInput(void* group) { (void)group; }
void NotifyUIEvent(int event) { (void)event; }
void* GetStateContextName(void* a) { (void)a; return nullptr; }
void FadePageGroup(void* a, float b, uint32_t c, uint32_t d, uint32_t e) {
    (void)a; (void)b; (void)c; (void)d; (void)e;
}
void FadePageGroupOut(void* a, float b, int c, int d, int e) {
    (void)a; (void)b; (void)c; (void)d; (void)e;
}
} // extern "C"

// C++-linkage FadePageGroup overload (different signature).
void FadePageGroup(void* a, int b, int c, float d, float e) {
    (void)a; (void)b; (void)c; (void)d; (void)e;
}

// C++-linkage PostPageGroupMessage overloads.
void PostPageGroupMessage(int a, int b, int c, int d, int e) {
    (void)a; (void)b; (void)c; (void)d; (void)e;
}
void PostPageGroupMessage(uint32_t a, uint8_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f) {
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f;
}
void PostPageGroupMessage(void* a, int b, int c, int d, int e) {
    (void)a; (void)b; (void)c; (void)d; (void)e;
}

extern "C" void PostPageGroupMessage_C(int a, int b, int c, int d) __asm__("_PostPageGroupMessage");
extern "C" void PostPageGroupMessage_C(int a, int b, int c, int d) {
    (void)a; (void)b; (void)c; (void)d;
}

void DismissPageGroup(void* a) { (void)a; }
void InitializePageGroup(void* a) { (void)a; }
void SetPageGroupVisible(void* a) { (void)a; }

uint8_t Dialog_IsComplete(void* a) { (void)a; return 0; }
void* DialogPageGroup_Construct(void* a) { (void)a; return nullptr; }
void* LegalsPageGroup_Construct(void* a) { (void)a; return nullptr; }

int32_t TextEntry_GetValue(void* a) { (void)a; return 0; }

void CreditsRoll_Deactivate(void* a, int b, int c) { (void)a; (void)b; (void)c; }
void* CreditsRoll_NotifyEntry(void* a, uint32_t b) { (void)a; (void)b; return nullptr; }

// ── hudFlashBase_* ──────────────────────────────────────────────────────────
void hudFlashBase_RenderElement(void* hudObj, int modeIndex, float param1, float param2,
                                int flag1, int flag2, int flag3) {
    (void)hudObj; (void)modeIndex; (void)param1; (void)param2; (void)flag1; (void)flag2; (void)flag3;
}
void hudFlashBase_0F08_g(void* hudObj, int modeIndex, float param1, float param2,
                         int flag1, int flag2, int flag3) {
    hudFlashBase_RenderElement(hudObj, modeIndex, param1, param2, flag1, flag2, flag3);
}
void hudFlashBase_DrawFlashOverlay(void* a, void* b, void* c, float d, int e) {
    (void)a; (void)b; (void)c; (void)d; (void)e;
}

namespace rage {
void hudFlashBase_ExecuteFromContext(void* a, void* b, void* c) { (void)a; (void)b; (void)c; }
} // namespace rage

// ── swf* free functions ─────────────────────────────────────────────────────
extern "C" {
void swfContext_Cleanup(void* context) { (void)context; }
void swfFile_DestroyResources(void* file) { (void)file; }
void swfInstance_Cleanup(void* instance) { (void)instance; }
float swfComputeFramePosition(void* a, void* b, float* c, float* d) {
    (void)a; (void)b; if (c) *c = 0.0f; if (d) *d = 0.0f; return 0.0f;
}
extern "C" const char* swfInternString(const char* a, void* b, int c) {
    (void)b; (void)c; return a;
}
void swfPopResult(void* a) { (void)a; }
void swfSymtab_Delete(void* a, const char* b) { (void)a; (void)b; }
void swfSymtab_Enumerate(void* a) { (void)a; }
void swfSymtab_Insert(void* a, const char* b, void* c) { (void)a; (void)b; (void)c; }
void* swfSymtab_Lookup(void* a, const char* b) { (void)a; (void)b; return nullptr; }
} // extern "C"
