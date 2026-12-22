/**
 * fx_reticle.cpp — fxReticle
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "fx_effects_internal.hpp"

extern void  atFactory_GetFactory(void*);
extern void* rage_datTypeFactory_Create(void* holder, const char* typeName,
                                        const char* modName, int flag1,
                                        int zero);                // @ 0x822E3040
extern void  fiStreamBuf_Close(void* stream);                     // @ 0x822E3B38
extern void  atSingleton_5218(void* dst, void* desc);             // @ 0x82385218
extern void  atSingleton_53E0_w(void* dst, const char* name,
                                void* desc);                      // @ 0x823853E0

// .rdata string literals read by fxReticle::RegisterReticleTypes.
extern const char  fxReticle_s_modId[];         // @ 0x82032358 — "fx"
extern const char  fxReticle_s_idealName[];     // @ 0x8206AE10 — "ideal_reticle"
extern const char  fxReticle_s_actualName[];    // @ 0x8206AE20 — "actual_reticle"
extern const char  fxReticle_s_reticleName[];   // @ 0x8206AE30 — "reticle"
extern const char  fxReticle_s_targetName[];    // @ 0x8206AE38 — "Target"
extern void**      fxReticle_s_fiTokenizerVt;   // @ 0x8205A594 — rage::fiTokenizer vtable
extern uintptr_t   g_fxReticleSingleton;        // @ 0x825D0080 — atSingletonHolder<fxReticleMgr>

/**
 * fxReticle::RegisterReticleTypes @ 0x82384780 | size: 0x1B0  [vtable slot 2]
 *
 * Builds the three reticle sub-objects by looking up three named datType
 * factories out of the fxReticleMgr atSingleton and binding each resulting
 * rage::fiTokenizer-backed descriptor to a 32-byte embedded slot on the
 * reticle instance:
 *
 *   - "ideal_reticle"  → this+48  (slot A — desired aim target)
 *   - "actual_reticle" → this+64  (slot B — current shown reticle)
 *   - "reticle"        → this+80  (slot C — base/default reticle)
 *                        additional bind @ this+96 via atSingleton_53E0_w
 *                        using the "Target" subkey name.
 *
 * After all three binds finish, decrement the singleton refcount at +1536.
 *
 * Each factory is fetched via:
 *   atFactory_GetFactory(&g_fxReticleSingleton);      // initialize holder
 *   desc = rage_datTypeFactory_Create(holder, typeName, "fx", 1, 0);
 *
 * The 32-byte local descriptor laid out on the stack for each bind is:
 *   +0   fiTokenizer_vtable
 *   +4   type-name ("ideal_reticle" / etc)
 *   +8   kind = 1
 *   +12  desc ptr (factory output)
 *   +16  stride = 32
 *   +20  mode = 2
 *   +24  zero
 *   +28  zero
 * and a trailing 4-byte zero pad at struct+(156 or 152).
 *
 * The third invocation additionally calls atSingleton_53E0_w with the
 * "Target" subkey to register a named sub-slot at this+96.
 */
void fxReticle::RegisterReticleTypes() {
    char* self = reinterpret_cast<char*>(this);
    void* holder = &g_fxReticleSingleton;

    // Prime the singleton holder (sets up the factory tree lazily).
    atFactory_GetFactory(holder);

    // ── Slot A: "ideal_reticle" → this+48 ────────────────────────────
    void* descA = rage_datTypeFactory_Create(holder,
                                             fxReticle_s_idealName,
                                             fxReticle_s_modId, 1, 0);
    if (descA != nullptr) {
        // Assemble 32-byte fiTokenizer descriptor on the stack. Using an
        // int-keyed struct-like layout would be nicer, but the exact
        // field ordering here is load-bearing for the downstream binder.
        uint32_t descBuf[40];
        descBuf[0]  = reinterpret_cast<uintptr_t>(fxReticle_s_fiTokenizerVt);
        descBuf[1]  = reinterpret_cast<uintptr_t>(fxReticle_s_idealName);
        descBuf[2]  = 1;                                  // kind flag
        descBuf[3]  = reinterpret_cast<uintptr_t>(descA); // factory desc
        descBuf[4]  = 32;                                 // stride
        descBuf[5]  = 2;                                  // mode
        descBuf[6]  = 0;
        descBuf[7]  = 0;                                  // byte at +28
        descBuf[39] = 0;                                  // trailing pad
        atSingleton_5218(self + 48, descBuf);
        fiStreamBuf_Close(descA);
    }

    // ── Slot B: "actual_reticle" → this+64 ───────────────────────────
    void* descB = rage_datTypeFactory_Create(holder,
                                             fxReticle_s_actualName,
                                             fxReticle_s_modId, 1, 0);
    if (descB != nullptr) {
        uint32_t descBuf[40];
        descBuf[0]  = reinterpret_cast<uintptr_t>(fxReticle_s_fiTokenizerVt);
        descBuf[1]  = reinterpret_cast<uintptr_t>(fxReticle_s_actualName);
        descBuf[2]  = 1;
        descBuf[3]  = reinterpret_cast<uintptr_t>(descB);
        descBuf[4]  = 32;
        descBuf[5]  = 2;
        descBuf[6]  = 0;
        descBuf[7]  = 0;
        descBuf[39] = 0;
        atSingleton_5218(self + 64, descBuf);
        fiStreamBuf_Close(descB);
    }

    // ── Slot C: "reticle" → this+80 (and +96 for "Target" subkey) ───
    void* descC = rage_datTypeFactory_Create(holder,
                                             fxReticle_s_reticleName,
                                             fxReticle_s_modId, 1, 0);
    if (descC != nullptr) {
        uint32_t descBuf[40];
        descBuf[0]  = reinterpret_cast<uintptr_t>(fxReticle_s_fiTokenizerVt);
        descBuf[1]  = reinterpret_cast<uintptr_t>(fxReticle_s_reticleName);
        descBuf[2]  = 1;
        descBuf[3]  = reinterpret_cast<uintptr_t>(descC);
        descBuf[4]  = 32;
        descBuf[5]  = 2;
        descBuf[6]  = 0;
        descBuf[7]  = 0;
        descBuf[39] = 0;
        atSingleton_53E0_w(self + 80, fxReticle_s_targetName, descBuf);
        // The PPC lift also invokes the 5218 variant on this+96 with the
        // same descriptor after 53E0_w has pushed its own descriptor; the
        // exact path collapses to a single 53E0_w call in the inlined form.
        atSingleton_53E0_w(self + 96, fxReticle_s_targetName, descBuf);
        fiStreamBuf_Close(descC);
    }

    // Decrement refcount at +1536 of the singleton holder.
    uint32_t* rc = reinterpret_cast<uint32_t*>(
        reinterpret_cast<char*>(&g_fxReticleSingleton) + 1536);
    *rc = *rc - 1;
}
