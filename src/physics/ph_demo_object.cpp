/**
 * ph_demo_object.cpp — creation, loading and destruction of phDemoObject.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_archetype_internal.hpp"
#include "ph_bound_layout.hpp"
#include "ph_field_access.hpp"
#include "ph_update_object.hpp"

#include "graphics/grc_texture.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/fiAsciiTokenizerState.hpp"

#include <string.h>

extern "C" {
void sysMemAllocator_InitMainThread();  // makes sure the thread has a heap @ 0x820C0038 (was xe_main_thread_init_0038)
extern "C" void rage_free(void* memory);   // operator delete @ 0x820C00C0
extern uint32_t* g_sda_base;         // thread-local storage block (r13)
}

extern void* evtInstance_2D98_p46(void* drawable);           // pongDrawable constructor @ 0x82222D98
/** TODO: not decompiled. The resource constructor of the drawable. @ 0x82224AD8 */
extern void  pongDrawable_Restore(void* drawable, const rage::ResourceMap& map);
extern void  rage_GetFactory(void* assetManager, const char* folder);  // enters a folder @ 0x822E2E60
extern void* rage_32B8(void* dictionary, int capacity);      // texture dictionary constructor @ 0x820C32B8
extern bool  rage_3540(void* dictionary, const char* name, void* texture);  // adds a texture @ 0x820C3540

struct AnimInstanceRef;
int ReleaseAnimInstance(AnimInstanceRef* object);  // drops a reference @ 0x820C36A8, in clip_player.cpp

extern void* g_locomotionAnimInstance;   // @ 0x8271A378  here: the current texture dictionary
extern void* lbl_826065E4;               // @ 0x826065E4  the physics level
extern int32_t g_loadedTristripCount;    // @ 0x825EB18C
extern int32_t g_loadedVertexCount;      // @ 0x825EAB84

namespace {

const uint32_t kDemoObjectVtable = 0x82056C3C;
const uint32_t kDrawableSize = 0x120;
const int kTokenSize = 0x100;

/** Allocates from the thread's current heap, 16-byte aligned. */
void* AllocateFromHeap(uint32_t size) {
    sysMemAllocator_InitMainThread();
    void* heap = phGuestPtr<void>(phGuestPtr<uint32_t>(g_sda_base[0])[1]);
    return phGuestVCall<1, void*>(heap, size, 0x10u);
}

void DeleteObject(uint32_t object) {
    if (object != 0) {
        phGuestVCall<0>(phGuestPtr<void>(object), 1);
    }
}

/** Writes the rotation of an identity matrix (not its w lanes) and a zero translation. */
void SetIdentity(phMat44& matrix) {
    for (int row = 0; row < 3; row++) {
        float* lanes = &matrix.row[row].x;
        for (int column = 0; column < 3; column++) {
            lanes[column] = row == column ? 1.0f : 0.0f;
        }
    }
    matrix.row[3] = {0.0f, 0.0f, 0.0f, 0.0f};
}

/** The reference count is at +8 of a texture dictionary. */
void AddReference(void* dictionary) {
    if (dictionary != nullptr) {
        FieldAt<int32_t>(dictionary, 8)++;
    }
}

void Release(void* dictionary) {
    if (dictionary != nullptr) {
        ReleaseAnimInstance(static_cast<AnimInstanceRef*>(dictionary));
    }
}

/** Makes a texture dictionary current and returns the previous one, which it releases. */
void* SwapCurrentDictionary(void* dictionary) {
    void* previous = g_locomotionAnimInstance;
    g_locomotionAnimInstance = dictionary;
    AddReference(dictionary);
    Release(previous);
    return previous;
}

/** The ASCII tokenizer in the original layout, on the stack. */
struct TextureListReader {
    alignas(8) uint8_t m_tokenizer[0xA4];

    TextureListReader() {
        FieldAt<uint32_t>(m_tokenizer, 0x00) = 0x8205A594;
        FieldAt<int32_t>(m_tokenizer, 0xA0) = 0;
    }

    void Begin(void* stream) {
        FieldAt<uint32_t>(m_tokenizer, 0x04) = AddressOf("entityTextureList.txt");
        FieldAt<int32_t>(m_tokenizer, 0x08) = 1;
        FieldAt<uint32_t>(m_tokenizer, 0x0C) = AddressOf(stream);
        FieldAt<int32_t>(m_tokenizer, 0x10) = ' ';
        FieldAt<int32_t>(m_tokenizer, 0x14) = 2;
        FieldAt<int32_t>(m_tokenizer, 0x18) = 0;
        FieldAt<uint8_t>(m_tokenizer, 0x1C) = 0;
        FieldAt<uint32_t>(m_tokenizer, 0x9C) = 0;
    }

    int Next(char (&token)[kTokenSize]) {
        return reinterpret_cast<rage::fiAsciiTokenizerState*>(m_tokenizer)->ReadToken(token, kTokenSize);
    }
};

/** Loads the textures named in entityTextureList.txt into a new dictionary. */
void* LoadTextureDictionary() {
    void* stream = fiStreamBuf_OpenAll(&g_assetManager, "entityTextureList", "txt", 0, 1);
    TextureListReader reader;
    char name[kTokenSize];

    int count = 0;
    reader.Begin(stream);
    while (reader.Next(name) != 0) {
        count++;
    }
    fiStreamBuf_Reset(static_cast<fiStreamBuf*>(stream), 0);
    reader.Begin(stream);

    void* dictionary = rage_Alloc(0x1C);
    if (dictionary != nullptr) {
        dictionary = rage_32B8(dictionary, count);
    }
    for (int i = 0; i < count; i++) {
        reader.Next(name);
        void* texture = phGuestVCall<2, void*>(g_pGrcTextureFactory, static_cast<const char*>(name));
        if (!rage_3540(dictionary, name, texture)) {
            nop_8240E6D0("Texture '%s' already in this texdict!", name);
        }
    }
    fiStreamBuf_Close(static_cast<fiStreamBuf*>(stream));
    return dictionary;
}

} // namespace

/** xe_CDC8 @ 0x8227CDC8 | size: 0x184 — phDemoObject constructor */
phDemoObject* phDemoObject_Construct(phDemoObject* object) {
    object->m_pVtable = kDemoObjectVtable;
    object->m_unk04 = 0.0f;
    object->m_lodLevel = 0;
    object->m_unk0C = -1;
    object->m_pInstance = 0;
    memset(object->m_resetMatrix, 0, sizeof(object->m_resetMatrix));
    object->m_pDrawable = 0;
    object->m_pTextureDictionary = 0;
    object->m_pMatrixOverride = 0;
    object->m_pCloth = 0;
    for (float& lane : object->m_scale) {
        lane = 1.0f;
    }
    object->m_unk84 = 1;

    phMat44* frames = static_cast<phMat44*>(AllocateFromHeap(2 * sizeof(phMat44)));
    object->m_pFrameMatrices = AddressOf(frames);
    SetIdentity(frames[0]);
    SetIdentity(frames[1]);
    object->m_isVisible = 1;
    object->m_unk86 = 1;
    return object;
}

/** rage_CFA0 @ 0x8227CFA0 | size: 0x9C — phDemoObject destructor */
void phDemoObject_Destruct(phDemoObject* object) {
    object->m_pVtable = kDemoObjectVtable;
    DeleteObject(object->m_pDrawable);
    DeleteObject(object->m_pTextureDictionary);
    DeleteObject(object->m_pInstance);
    rage_free(phGuestPtr<void>(object->m_pFrameMatrices));
}

/** Slot 2 @ 0x8227CF50 | size: 0x50 */
phDemoObject* phDemoObject::DeletingDestructor(uint32_t flags) {
    phDemoObject_Destruct(this);
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/**
 * util_D150 @ 0x8227D150 | size: 0xCC
 *
 * Gives the object its instance and reset matrix, moves the instance there and,
 * if it is in the level, updates the level through its slot 11.
 */
void phDemoObject_SetInstance(phDemoObject* object, void* instance, const phMat44* matrix) {
    memcpy(object->m_resetMatrix, matrix, sizeof(phMat44));
    object->m_pInstance = AddressOf(instance);
    memcpy(SubObject(instance, 0x10), object->m_resetMatrix, sizeof(phMat44));

    const uint16_t levelIndex = FieldAt<uint16_t>(instance, 8);
    if (levelIndex != 0xFFFF) {
        phGuestVCall<11>(lbl_826065E4, uint32_t(levelIndex));
    }
}

/**
 * rage_D220 @ 0x8227D220 | size: 0x390
 *
 * Loads the drawable "entity" from an asset folder. If the folder has an
 * entityTextureList.txt, its textures are loaded first and their dictionary is
 * current while the drawable loads. A drawable that fails to load is deleted.
 */
void phDemoObject_Load(phDemoObject* object, const char* assetFolder) {
    void* drawable = AllocateFromHeap(kDrawableSize);
    object->m_pDrawable = drawable != nullptr ? AddressOf(evtInstance_2D98_p46(drawable)) : 0;
    nop_8240E6D0("\nloading phDemoObject: %s", assetFolder);

    g_loadedTristripCount = 0;
    g_loadedVertexCount = 0;
    rage_GetFactory(&g_assetManager, assetFolder);

    void* listFile = fiStreamBuf_OpenAll(&g_assetManager, "entityTextureList", "txt", 1, 1);
    const bool hasTextureList = listFile != nullptr;
    void* previousDictionary = nullptr;
    if (hasTextureList) {
        fiStreamBuf_Close(static_cast<fiStreamBuf*>(listFile));
        void* dictionary = LoadTextureDictionary();
        object->m_pTextureDictionary = AddressOf(dictionary);
        previousDictionary = SwapCurrentDictionary(dictionary);
    }

    if (!phGuestVCall<3, bool>(phGuestPtr<void>(object->m_pDrawable), "entity", 0, 1)) {
        DeleteObject(object->m_pDrawable);
        object->m_pDrawable = 0;
    }

    if (hasTextureList) {
        SwapCurrentDictionary(previousDictionary);
    }
    FieldAt<int32_t>(&g_assetManager, 0x600)--;  // leaves the folder

    if (g_loadedTristripCount != 0) {
        const float average = float(g_loadedVertexCount) / float(g_loadedTristripCount);
        nop_8240E6D0("\t%d tristrips, %d verts, %5.2f avg", g_loadedTristripCount, g_loadedVertexCount, average);
    }
    nop_8240E6D0("\tphDemoObject load complete");
}

/**
 * xe_F4C0 @ 0x8227F4C0 | size: 0xC0
 *
 * Creates an object in the first free entry of the demo world's object array
 * (+0xB8, used length +0xB0, high-water mark +0xB4).
 */
phDemoObject* phDemoWorld_AddObject(void* world) {
    const uint32_t* objects = static_cast<const uint32_t*>(PointerAt(world, 0xB8));
    int32_t index = 0;
    while (index < FieldAt<int32_t>(world, 0xB0) && objects[index] != 0) {
        index++;
    }
    if (index >= FieldAt<int32_t>(world, 0xB4)) {
        FieldAt<int32_t>(world, 0xB4) = index + 1;
    }

    phDemoObject* object = static_cast<phDemoObject*>(AllocateFromHeap(sizeof(phDemoObject)));
    if (object != nullptr) {
        phDemoObject_Construct(object);
    }
    static_cast<uint32_t*>(PointerAt(world, 0xB8))[index] = AddressOf(object);
    return object;
}

/** CreateSimplePhysicsInstance @ 0x8227F810 | size: 0x60 — adds an object without a drawable */
extern "C" void* CreateSimplePhysicsInstance(void* world, void* instance) {
    phDemoObject* object = phDemoWorld_AddObject(world);
    phDemoObject_SetInstance(object, instance, &FieldAt<phMat44>(instance, 0x10));
    phGuestVCall<6>(PointerAt(PointerAt(world, 0x14), 4), phGuestPtr<void>(object->m_pInstance));
    object->m_updateMode = PH_UPDATE_ACTIVE;
    object->m_pDrawable = 0;
    return object;
}

/** Restores the instance when it is a plain phInst. @ 0x82243D48 */
static void RestorePlainInstance(const rage::ResourceMap& map, uint32_t& instance) {
    rage::Relocate(instance, map);
    if (instance != 0) {
        uint32_t* const fields = phGuestPtr<uint32_t>(instance);
        fields[0] = 0x8205991C;      // rage::phInst
        snListNode_Init(&fields[1]);  // its archetype
    }
}

/** phDemoObject_Restore @ 0x8227DB78 | size: 0x1A8 */
void phDemoObject_Restore(phDemoObject* object, const rage::ResourceMap& map) {
    object->m_pVtable = 0x82056C3C;
    object->m_unk04 = 0.0f;
    object->m_lodLevel = 0;
    object->m_unk0C = -1;
    if (object->m_unk86 != 0) {
        RestorePlainInstance(map, object->m_pInstance);
    } else {
        rage::Relocate(object->m_pInstance, map);  // its owner restores it
    }
    rage::Relocate(object->m_pTextureDictionary, map);
    if (object->m_pTextureDictionary != 0) {
        new (phGuestPtr<void>(object->m_pTextureDictionary)) grcTextureDictionary(map);
    }
    rage::Relocate(object->m_pDrawable, map);
    if (object->m_pDrawable != 0) {
        pongDrawable_Restore(phGuestPtr<void>(object->m_pDrawable), map);
    }
    rage::Relocate(object->m_pCloth, map);
    rage::Relocate(object->m_pFrameMatrices, map);
}
