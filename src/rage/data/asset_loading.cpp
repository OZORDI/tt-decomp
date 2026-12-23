/**
 * asset_loading.cpp — loading and teardown of drawables and effects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "../memory/memory_internal.hpp"

#include "rage/par_manager.hpp"

#include <cstdio>

extern "C" void nop_8240E6D0(const char* format, ...);                        // @ 0x8240E6D0 — debug print, empty in retail
extern "C" int _stricmp(const char* a, const char* b);                             // @ 0x82433A40

extern bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* text, bool consume);  // @ 0x822E5908 (was ph_5908) — expects a token
extern void ke_0E08(void* target, void* source);                               // @ 0x82220E08

namespace {

/**
 * Reads "{ object }" from a tokenizer: loads the object into the pointer at
 * `result` through the parser, then hands it to the object at `target`.
 */
void LoadBracedObject(uint32_t* result, void* target, void* descriptor) {
    fiAsciiTokenizer_CheckToken(GuestPointer(Field<uint32_t>(descriptor, 4)), "{", true);
    void* tokenizer = GuestPointer(Field<uint32_t>(descriptor, 4));
    void* object = GuestPointer(*result);
    g_parManager->LoadObject(static_cast<fiStreamBuf*>(GuestPointer(Field<uint32_t>(tokenizer, 0x0C))), &object);
    *result = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(object));
    fiAsciiTokenizer_CheckToken(GuestPointer(Field<uint32_t>(descriptor, 4)), "}", true);
    ke_0E08(target, object);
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
