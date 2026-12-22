/**
 * asset_loading.cpp — loading and teardown of drawables, animations and effects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "../memory/memory_internal.hpp"

#include <cstdio>

extern "C" void nop_8240E6D0(const char* format, ...);                        // @ 0x8240E6D0 — debug print, empty in retail
extern "C" int _stricmp(const char* a, const char* b);                             // @ 0x82433A40
extern char* game_0EA0(char* text, int character);                             // @ 0x82430EA0 — strrchr
extern "C" int _snprintf(char* text, size_t size, const char* format, ...);    // @ 0x820C0B40
extern int32_t pg_C4E8_g(int32_t value, int32_t minimum, int32_t maximum);     // clamp

// Asset search paths: a stack of paths at 0x825D0080, depth at +0x600.
extern void AssetPath_Push(void* pathStack, const char* path);                 // @ 0x822E2E60
extern uint8_t AssetPath_Exists(void* pathStack, const char* name, const char* extension);  // @ 0x822E3118

extern void* ph_6FC8(void* cache, const char* name);                           // @ 0x82176FC8
extern void atSingleton_6B60_g(void* cache, const char* name, void* animation);  // @ 0x82176B60
extern void* crAnimation_Construct(const char* name, int flag1, int flag2);    // @ 0x82248F98

extern bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* text, bool consume);  // @ 0x822E5908 (was ph_5908) — expects a token
extern int parMember_DeserializeField(void* parser, void* stream, void* result);  // @ 0x82123F18
extern void ke_0E08(void* target, void* source);                               // @ 0x82220E08

extern void rage_FFE8(int32_t slot, const char* name);                         // @ 0x820EFFE8
extern void* atSingleton_1E58_fw(void* effect, uint32_t typeId);               // @ 0x821B1E58

extern uint8_t g_assetManager[];             // @ 0x825D0080
extern void* g_phCollisionSolver;            // @ 0x8271A374
extern uint32_t g_grmShaderFx_registry[];    // @ 0x825EAF88 — 128 pointers
extern uint32_t* g_threadBlock;              // @ 0x82600000 — thread-local block (r13+0), allocator at +4

namespace {

constexpr int32_t SHADER_SLOT_COUNT = 128;

/** Finds "<path>/<file>.anim" and loads it; null if the file is missing. */
void* LoadAnimationFrom(const char* path, const char* file, const char* name) {
    void* animation = nullptr;
    AssetPath_Push(g_assetManager, path);
    if (AssetPath_Exists(g_assetManager, file, "anim") != 0) {
        animation = crAnimation_Construct(name, 1, 0);
    }
    --Field<int32_t>(g_assetManager, 0x600);
    return animation;
}

/**
 * Reads "{ object }" from a tokenizer: loads the object into the pointer at
 * `result` through the parser, then hands it to the object at `target`.
 */
void LoadBracedObject(uint32_t* result, void* target, void* descriptor) {
    fiAsciiTokenizer_CheckToken(GuestPointer(Field<uint32_t>(descriptor, 4)), "{", true);
    void* tokenizer = GuestPointer(Field<uint32_t>(descriptor, 4));
    parMember_DeserializeField(g_phCollisionSolver, GuestPointer(Field<uint32_t>(tokenizer, 0x0C)), result);
    fiAsciiTokenizer_CheckToken(GuestPointer(Field<uint32_t>(descriptor, 4)), "}", true);
    ke_0E08(target, GuestPointer(*result));
}

}  // namespace

/**
 * fragDrawable_CopyData48 @ 0x821257F0 | size: 0x88
 *
 * Fills a 64-byte record: 48 bytes from `sourceData`, a copy of the string
 * that `nameSource` points to, and three zero words.
 */
void fragDrawable_CopyData48(atSingleton* dest, void* nameSource, void* sourceData) {
    memcpy(dest, sourceData, 48);
    const auto* name = static_cast<const char*>(GuestPointer(Field<uint32_t>(nameSource, 0)));
    Field<uint32_t>(dest, 0x30) =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rage_strDuplicate(name)));
    Field<uint32_t>(dest, 0x34) = 0;
    Field<uint32_t>(dest, 0x38) = 0;
    Field<uint32_t>(dest, 0x3C) = 0;
}

/**
 * crAnimation_LoadByName @ 0x820C8958 | size: 0x168
 *
 * Returns the named animation from the cache at +0x04 of the loader. If it is
 * not cached and `cachedOnly` is zero, loads it from the loader's path
 * (+0x00) or else from "default", and adds it to the cache.
 */
void* crAnimation_LoadByName(atSingleton* loader, const char* animName, uint8_t cachedOnly) {
    void* animation = ph_6FC8(GuestPointer(Field<uint32_t>(loader, 4)), animName);
    if (animation != nullptr || cachedOnly != 0) {
        return animation;
    }

    char fileName[64];
    _snprintf(fileName, sizeof(fileName), "%s", animName);
    if (char* extension = game_0EA0(fileName, '.')) {
        *extension = '\0';
    }

    animation = LoadAnimationFrom(static_cast<const char*>(GuestPointer(Field<uint32_t>(loader, 0))),
                                  fileName, animName);
    if (animation == nullptr) {
        animation = LoadAnimationFrom("default", fileName, animName);
    }
    if (animation == nullptr) {
        nop_8240E6D0("Could not load %s/%s or %s/%s",
                     static_cast<const char*>(GuestPointer(Field<uint32_t>(loader, 0))), animName,
                     "default", animName);
        return nullptr;
    }
    atSingleton_6B60_g(GuestPointer(Field<uint32_t>(loader, 4)), animName, animation);
    return animation;
}

/** phBound_WriteChannelData @ 0x82123680 | size: 0x70 — see LoadBracedObject. */
void phBound_WriteChannelData(uint8_t* dest, uint8_t* descriptor) {
    LoadBracedObject(&Field<uint32_t>(dest, 0xA8), dest + 0xB0, descriptor);
}

/** phBound_WriteChannelDataAlt @ 0x821236F0 | size: 0x70 — see LoadBracedObject. */
void phBound_WriteChannelDataAlt(uint8_t* dest, uint8_t* descriptor) {
    LoadBracedObject(&Field<uint32_t>(dest, 0xAC), dest + 0x17C, descriptor);
}

/**
 * fragDrawable_LoadDamageShape @ 0x82124EF0 | size: 0x80
 *
 * Reads a name from the tokenizer at +0x04 of the descriptor (virtual slot 1)
 * and, unless it is "none", stores a copy at +0x120.
 */
void fragDrawable_LoadDamageShape(uint8_t* drawable, void* shapeDesc) {
    char name[128];
    void* tokenizer = GuestPointer(Field<uint32_t>(shapeDesc, 4));
    using ReadTokenFn = void (*)(void* self, char* text, int32_t capacity);
    GuestVirtual<ReadTokenFn>(tokenizer, 1)(tokenizer, name, sizeof(name));

    if (_stricmp(name, "none") != 0) {
        void* copy = rage_strDuplicate(name);
        rage_free(GuestPointer(Field<uint32_t>(drawable, 0x120)));
        Field<uint32_t>(drawable, 0x120) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(copy));
    }
}

/**
 * pgArray_FindActiveEntry @ 0x82118128 | size: 0xA0
 *
 * Steps through the array at +0x18 (count at +0x1C), starting one step from
 * `startOffset`, and returns the index of the first entry whose byte at +0x10
 * is set, or -1. `clampStart` limits the first index to the array.
 */
int32_t pgArray_FindActiveEntry(uint8_t* array, int32_t startOffset, int32_t stride, uint8_t clampStart) {
    int32_t index = startOffset + stride;
    if (clampStart != 0) {
        index = pg_C4E8_g(index, 0, Field<uint16_t>(array, 0x1C) - 1);
    }
    while (index >= 0 && index < Field<uint16_t>(array, 0x1C)) {
        const auto* entries = static_cast<uint32_t*>(GuestPointer(Field<uint32_t>(array, 0x18)));
        if (Field<uint8_t>(GuestPointer(entries[index]), 0x10) != 0) {
            return index;
        }
        index += stride;
    }
    return -1;
}

/**
 * phInst_SumWeights @ 0x82118438 | size: 0xA8
 *
 * Sums the float at +0x90 of every entry of the pointer array at +0xB4
 * (count in the byte at +0x1AB).
 */
float phInst_SumWeights(uint8_t* obj) {
    const int32_t count = Field<uint8_t>(obj, 0x1AB);
    float sum = 0.0f;
    if (count != 0) {
        const auto* entries = static_cast<uint32_t*>(GuestPointer(Field<uint32_t>(obj, 0xB4)));
        for (int32_t i = 0; i < count; ++i) {
            sum += Field<float>(GuestPointer(entries[i]), 0x90);
        }
    }
    return sum;
}

/**
 * grmShaderFx_FindOrRegisterByName @ 0x820F0468 | size: 0x110
 *
 * Returns the slot of the named shader template, loading it into the first
 * free slot if needed. Returns -1 when there is no free slot or when virtual
 * slot 17 of the thread's allocator reports true. The index is also returned
 * if loading fails.
 */
int32_t grmShaderFx_FindOrRegisterByName(const char* name) {
    for (int32_t slot = 0; slot < SHADER_SLOT_COUNT; ++slot) {
        void* shader = GuestPointer(g_grmShaderFx_registry[slot]);
        if (shader != nullptr &&
            _stricmp(static_cast<const char*>(GuestPointer(Field<uint32_t>(shader, 0))), name) == 0) {
            return slot;
        }
    }

    void* allocator = GuestPointer(g_threadBlock[1]);
    using QueryFn = uint8_t (*)(void* self);
    if (GuestVirtual<QueryFn>(allocator, 17)(allocator) != 0) {
        return -1;
    }

    for (int32_t slot = 0; slot < SHADER_SLOT_COUNT; ++slot) {
        if (g_grmShaderFx_registry[slot] == 0) {
            rage_FFE8(slot, name);
            if (g_grmShaderFx_registry[slot] != 0) {
                nop_8240E6D0("Demand-loaded template '%s' into slot %d", name, slot);
            } else {
                nop_8240E6D0("Unable to demand-load template '%s'", name);
            }
            return slot;
        }
    }
    return -1;
}

/**
 * fxHairGroup_Destroy @ 0x820FFCA8 | size: 0x118
 *
 * Destroys the objects in the pointer array at +0x24 and frees the array.
 */
void fxHairGroup_Destroy(uint8_t* obj) {
    Field<uint32_t>(obj, 0) = 0x82030040;
    for (int32_t i = 0; i < Field<uint16_t>(obj, 0x28); ++i) {
        void* element = GuestPointer(static_cast<uint32_t*>(GuestPointer(Field<uint32_t>(obj, 0x24)))[i]);
        if (element != nullptr) {
            using DestroyFn = void (*)(void* self, int32_t deleteFlag);
            GuestVirtual<DestroyFn>(element, 0)(element, 1);
        }
    }
    rage_free(GuestPointer(Field<uint32_t>(obj, 0x24)));
    Field<uint32_t>(obj, 0x24) = 0;
    Field<uint16_t>(obj, 0x28) = 0;
    Field<uint16_t>(obj, 0x2A) = 0;
    Field<uint32_t>(obj, 0) = 0x820276C4;
}

/**
 * audEffect_AllocAndInit @ 0x821B2630 | size: 0x78
 *
 * Creates a 0x94-byte object from `allocator` (virtual slot 5), attaches it
 * to the context through its own slot 7, stores it in `outPtr` and returns 0.
 * The original calls slot 7 even when the allocation failed.
 */
int32_t audEffect_AllocAndInit(uint8_t* context, void* allocator, uint32_t* outPtr) {
    using AllocateFn = void* (*)(void* self, uint32_t size);
    void* effect = GuestVirtual<AllocateFn>(allocator, 5)(allocator, 0x94);
    if (effect != nullptr) {
        effect = atSingleton_1E58_fw(effect, Field<uint32_t>(context, 4));
    }
    using AttachFn = void (*)(void* self, uint8_t* context, void* allocator);
    GuestVirtual<AttachFn>(effect, 7)(effect, context, allocator);
    *outPtr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(effect));
    return 0;
}
