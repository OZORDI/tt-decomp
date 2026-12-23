/**
 * frag_type_child.cpp — children and groups of a breakable object: loading from
 * a *.type file, placing in a resource, and destruction
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "frag_type_child.hpp"

#include "ph_heap.hpp"
#include "ph_resource.hpp"
#include "ph_tokenizer.hpp"
#include "rage/par_manager.hpp"

#include <initializer_list>

extern void  rage_free(void* ptr);       // @ 0x820C00C0
extern void* rage_Alloc(uint32_t size);  // @ 0x820DEC88
extern "C" void nop_8240E6D0(const char* format, ...);
void* fragDrawable_Constructor(void* object);  // @ 0x82124220
void* AnimSkeletonData_FindBone(void* skeletonData, const char* boneName, unsigned int unused2,  // @ 0x8214B8D8
                                unsigned int unused3);
extern "C" void grmShaderPtrArray_DestroyEntries(void* dataPtr, int flags);  // @ 0x821240F8

// Loaders of the drawable. The last two call its virtual functions 11 and 14.
void fragDrawable_LoadBound(void* drawable, const rage::fragLoaderArguments* arguments);  // @ 0x82124A90
void pongCreatureInst_CC48_p42(void* drawable);                                           // @ 0x8211CC48
void pongCreatureInst_CC78_p33(void* drawable);                                           // @ 0x8211CC78

// The first two start with a phAnyArrayLayout.
extern "C" uint32_t g_collisionEventParameters[5];  // @ 0x82617DC4
extern "C" uint32_t g_breakEventParameters[5];      // @ 0x82617DB0
extern "C" uint32_t g_unk8271A370;                  // @ 0x8271A370

namespace rage {

void* fragDrawable_ResourceConstruct(void* drawable, const grcResourceMap* map, void* shaders);  // @ 0x82125490
void  phEventSet_ResourceConstruct(void* set, const grcResourceMap* map);                        // @ 0x82220978
void  phEventPlayer_Stop(phEventPlayerLayout* player, float time);                               // @ 0x82221110

static constexpr uint32_t kVtableDatBase = 0x820276C4;
static constexpr uint32_t kVtableEventSet = 0x8204DA44;
static constexpr uint32_t kVtableFragTypeChild = 0x82033040;

static const phAnyArrayLayout* CollisionParameters() {
    return reinterpret_cast<const phAnyArrayLayout*>(g_collisionEventParameters);
}

static const phAnyArrayLayout* BreakParameters() {
    return reinterpret_cast<const phAnyArrayLayout*>(g_breakEventParameters);
}

static constexpr float kDensity = 300.0f;  // @ 0x8202D114

// =============================================================================
// Events
// =============================================================================

/** Makes `any` hold a copy of what `from` holds. @ 0x82123FA8 | size: 0x78 */
void phAny_Assign(uint32_t* any, const uint32_t* from) {
    const uint32_t copy = *from != 0 ? phGuestVCall<2, uint32_t>(phGuestPtr<void>(*from)) : 0;
    const uint32_t old = *any;
    *any = copy;
    if (old != 0) {
        phGuestVCall<0>(phGuestPtr<void>(old), 1);
    }
}

/**
 * Copies the parameters and remembers where they are from. @ 0x82221C30 | size: 0x128
 * An array of another size is replaced; the original does not free the old one.
 */
void phEventPlayer_CopyParameters(phEventPlayerLayout* player, const phAnyArrayLayout* source) {
    phAnyArrayLayout& parameters = player->m_parameters;
    const uint32_t count = source->m_count;
    if (parameters.m_count == count) {
        if (parameters.m_capacity == 0) {
            parameters.m_capacity = 0;
            parameters.m_pItems = 0;
        }
        parameters.m_count = 0;
    } else {
        uint32_t* block = count != 0 ? static_cast<uint32_t*>(rage_Alloc(count * 4 + 4)) : nullptr;
        uint32_t* items = nullptr;
        if (block != nullptr) {
            block[0] = count;
            items = block + 1;
            memset(items, 0, count * 4);
        }
        parameters.m_pItems = phGuestAddress(items);
        parameters.m_capacity = static_cast<uint16_t>(count);
    }

    for (int i = 0; i < source->m_count; i++) {
        uint32_t* item = phGuestPtr<uint32_t>(parameters.m_pItems) + parameters.m_count;
        parameters.m_count++;
        phAny_Assign(item, phGuestPtr<const uint32_t>(source->m_pItems) + i);
    }
    player->m_pParameterSource = phGuestAddress(source);
}

/** Selects a set and goes to its start. @ 0x82220E08 | size: 0x64 */
void phEventPlayer_SetEventSet(phEventPlayerLayout* player, phEventSetLayout* set) {
    if (player->m_isPlaying != 0) {
        phEventPlayer_Stop(player, player->m_time);
    }
    player->m_pSet = phGuestAddress(set);
    player->m_time = 0.0f;
    player->m_state = phEventPlayerLayout::kForward;
    player->m_nextEvent = 0;
    player->m_unkC9 = 0;
}

/** Constructor, but for the parameters. */
static void InitEventPlayer(phEventPlayerLayout* player) {
    player->m_parameters.m_pItems = 0;
    player->m_parameters.m_count = 0;
    player->m_parameters.m_capacity = 0;
    player->m_pTimeline = 0;
    player->m_pSet = 0;
    player->m_activeCount = 0;
    player->m_time = 0.0f;
    player->m_state = phEventPlayerLayout::kStill;
    player->m_isPlaying = 0;
    player->m_unkC9 = 0;
    player->m_unkCA = 0;
    player->m_unkCB = 0;
}

static void DestroyEventPlayer(phEventPlayerLayout* player) {
    if (player->m_parameters.m_capacity != 0 && player->m_parameters.m_pItems != 0) {
        grmShaderPtrArray_DestroyEntries(phGuestPtr<void>(player->m_parameters.m_pItems), 3);
    }
}

/** Constructor of the player for collisions in a resource. @ 0x82124080 | size: 0x74 */
void phEventPlayer_ResourceConstruct(phEventPlayerLayout* player, const grcResourceMap* /*map*/) {
    InitEventPlayer(player);
    phEventPlayer_CopyParameters(player, CollisionParameters());
}

/** Places a pointer to an event set and the set, or makes it null. @ 0x8211C9E8 | size: 0x130 */
void phEventSetPtr_ResourceConstruct(uint32_t* pointer) {
    if (!phResource_IsLoading(pointer)) {
        *pointer = 0;
        return;
    }
    phResource_Fixup(pointer, grcResourceMap::GetCurrent());
    const grcResourceMap* map = grcResourceMap::GetCurrent();
    if (*pointer != 0) {
        phEventSet_ResourceConstruct(phGuestPtr<void>(*pointer), map);
    }
}

static phEventSetLayout* CreateEventSet() {
    phEventSetLayout* set = static_cast<phEventSetLayout*>(rage_Alloc(sizeof(phEventSetLayout)));
    if (set != nullptr) {
        // The original leaves m_unk14 as it is.
        set->m_pVtable = kVtableEventSet;
        set->m_pEvents = 0;
        set->m_count = 0;
        set->m_capacity = 0;
        set->m_unk0C = 0;
        set->m_unk10 = 0;
    }
    return set;
}

// =============================================================================
// Children: construction
// =============================================================================

/** @ 0x82122D58 | size: 0x11C */
fragTypeChildLayout* fragTypeChild_Constructor(
    fragTypeChildLayout* child, void* drawable, void* /*unused*/, float minDamageForce, float damageHealth,
    float latchBreak, float pristineMass, float damagedMass, uint8_t groupIndex, bool /*unused2*/,
    uint16_t boneIndex) {
    child->m_pVtable = kVtableFragTypeChild;
    child->m_minDamageForce = minDamageForce;
    child->m_damageHealth = damageHealth;
    child->m_latchBreak = latchBreak;
    child->m_pristineMass = pristineMass;
    child->m_damagedMass = damagedMass;
    child->m_groupIndex = groupIndex;
    child->m_flags = 0;
    child->m_boneIndex = boneIndex;
    child->m_pDrawable = phGuestAddress(drawable);
    child->m_pDamagedDrawable = 0;
    child->m_pContinuousEvents = 0;
    child->m_pCollisionEvents = 0;
    child->m_pBreakEvents = 0;
    InitEventPlayer(&child->m_collisionPlayer);
    InitEventPlayer(&child->m_breakPlayer);
    if (g_unk8271A370 != 0) {
        phEventPlayer_CopyParameters(&child->m_collisionPlayer, CollisionParameters());
        phEventPlayer_CopyParameters(&child->m_breakPlayer, BreakParameters());
    }
    child->m_unk248[0] = 0;
    child->m_unk248[1] = 0;
    return child;
}

/** Places the pointer to a drawable and constructs it. Its bound is placed, but not constructed. */
static void PlaceDrawable(uint32_t* pointer, const grcResourceMap* map, void* shaders, bool keepsSkeletonData) {
    phResource_Fixup(pointer, map);
    fragDrawableLayout* drawable = phGuestPtr<fragDrawableLayout>(*pointer);
    uint32_t bound = drawable->m_pBound;
    const uint32_t skeletonData = drawable->m_pSkeletonData;
    drawable->m_pBound = 0;
    if (keepsSkeletonData) {
        drawable->m_pSkeletonData = 0;
    }
    if (*pointer != 0) {
        fragDrawable_ResourceConstruct(drawable, map, shaders);
    }
    if (bound != 0) {
        phResource_Fixup(&bound, map);
        drawable->m_pBound = bound;
        if (keepsSkeletonData) {
            drawable->m_pSkeletonData = skeletonData;
        }
    }
}

/**
 * @ 0x82122EC8 | size: 0x2D4
 * Constructor for a child in a resource. If the damaged drawable is another one, both keep the pointer to their
 * skeleton data as it is in the file; without a bound the original loses that pointer.
 */
void* fragTypeChild_ResourceConstruct(fragTypeChildLayout* child, const grcResourceMap* map, void* shaders) {
    child->m_pVtable = kVtableFragTypeChild;
    phEventSetPtr_ResourceConstruct(&child->m_pContinuousEvents);
    phEventSetPtr_ResourceConstruct(&child->m_pCollisionEvents);
    phEventSetPtr_ResourceConstruct(&child->m_pBreakEvents);
    phEventPlayer_ResourceConstruct(&child->m_collisionPlayer, map);
    InitEventPlayer(&child->m_breakPlayer);
    phEventPlayer_CopyParameters(&child->m_breakPlayer, BreakParameters());
    phEventPlayer_SetEventSet(&child->m_collisionPlayer, phGuestPtr<phEventSetLayout>(child->m_pCollisionEvents));
    phEventPlayer_SetEventSet(&child->m_breakPlayer, phGuestPtr<phEventSetLayout>(child->m_pBreakEvents));

    if (child->m_pDamagedDrawable == child->m_pDrawable) {
        if (child->m_pDrawable != 0) {
            PlaceDrawable(&child->m_pDrawable, map, shaders, false);
        }
        child->m_pDamagedDrawable = child->m_pDrawable;
        return child;
    }
    if (child->m_pDrawable != 0) {
        PlaceDrawable(&child->m_pDrawable, map, shaders, true);
    }
    if (child->m_pDamagedDrawable != 0) {
        PlaceDrawable(&child->m_pDamagedDrawable, map, shaders, true);
    }
    return child;
}

/** The shaders belong to the object, so the drawable must not delete them. */
static void DeleteDrawable(const uint32_t* pointer) {
    if (*pointer != 0) {
        phGuestPtr<fragDrawableLayout>(*pointer)->m_pShaders = 0;
        phGuestVCall<0>(phGuestPtr<void>(*pointer), 1);
    }
}

/** @ 0x821231A0 | size: 0x14C */
void fragTypeChild_Destructor(fragTypeChildLayout* child) {
    child->m_pVtable = kVtableFragTypeChild;
    DeleteDrawable(&child->m_pDamagedDrawable);
    DeleteDrawable(&child->m_pDrawable);
    for (const uint32_t set : {child->m_pContinuousEvents, child->m_pCollisionEvents, child->m_pBreakEvents}) {
        if (set != 0) {
            phGuestVCall<0>(phGuestPtr<void>(set), 1);
        }
    }
    DestroyEventPlayer(&child->m_breakPlayer);
    DestroyEventPlayer(&child->m_collisionPlayer);
    child->m_pVtable = kVtableDatBase;
}

/** @ 0x82122E78 | size: 0x4C */
void* fragTypeChild_Delete(fragTypeChildLayout* child, uint32_t flags) {
    fragTypeChild_Destructor(child);
    if ((flags & 1) != 0) {
        rage_free(child);
    }
    return child;
}

// =============================================================================
// Children: loading
// =============================================================================

static float ReadFloat(const fragLoaderArguments* arguments) {
    return phTokenizer_GetFloat(phGuestPtr<void>(arguments->m_pTokenizer));
}

/** "DisappearsWhenDead" @ 0x82123478 | size: 0x10 */
void fragTypeChild_LoadDisappearsWhenDead(fragTypeChildLayout* child, const fragLoaderArguments* /*arguments*/) {
    child->m_flags |= fragTypeChildLayout::kDisappearsWhenDead;
}

/** "MinDamageForce" @ 0x82123488 | size: 0x3C */
void fragTypeChild_LoadMinDamageForce(fragTypeChildLayout* child, const fragLoaderArguments* arguments) {
    child->m_minDamageForce = ReadFloat(arguments);
}

/** "DamageHealth" @ 0x821234C8 | size: 0x3C */
void fragTypeChild_LoadDamageHealth(fragTypeChildLayout* child, const fragLoaderArguments* arguments) {
    child->m_damageHealth = ReadFloat(arguments);
}

/** "LatchBreak" @ 0x82123508 | size: 0x3C */
void fragTypeChild_LoadLatchBreak(fragTypeChildLayout* child, const fragLoaderArguments* arguments) {
    child->m_latchBreak = ReadFloat(arguments);
}

/** "PristineMass" @ 0x82123548 | size: 0x3C */
void fragTypeChild_LoadPristineMass(fragTypeChildLayout* child, const fragLoaderArguments* arguments) {
    child->m_pristineMass = ReadFloat(arguments);
}

/** "DamagedMass" @ 0x82123588 | size: 0x3C */
void fragTypeChild_LoadDamagedMass(fragTypeChildLayout* child, const fragLoaderArguments* arguments) {
    child->m_damagedMass = ReadFloat(arguments);
}

/** "ParentBoneIndex" @ 0x821235C8 | size: 0x3C */
void fragTypeChild_LoadParentBoneIndex(fragTypeChildLayout* child, const fragLoaderArguments* arguments) {
    child->m_boneIndex =
        static_cast<uint16_t>(phTokenizer_GetInt(phGuestPtr<void>(arguments->m_pTokenizer)));
}

/** Reads "{ object }" with the parser. */
static void LoadEventSet(uint32_t* pointer, const fragLoaderArguments* arguments) {
    fiAsciiTokenizer_CheckToken(phGuestPtr<void>(arguments->m_pTokenizer), "{", true);
    const phTokenizerStorage* tokenizer = phGuestPtr<phTokenizerStorage>(arguments->m_pTokenizer);
    void* set = phGuestPtr<void>(*pointer);
    g_parManager->LoadObject(phGuestPtr<fiStreamBuf>(tokenizer->m_pStream), &set);
    *pointer = phGuestAddress(set);
    fiAsciiTokenizer_CheckToken(phGuestPtr<void>(arguments->m_pTokenizer), "}", true);
}

/** "continuousEvents" @ 0x82123608 | size: 0x74 */
void fragTypeChild_LoadContinuousEvents(fragTypeChildLayout* child, const fragLoaderArguments* arguments) {
    LoadEventSet(&child->m_pContinuousEvents, arguments);
}

/** "collisionEvents" @ 0x82123680 | size: 0x70 */
void fragTypeChild_LoadCollisionEvents(fragTypeChildLayout* child, const fragLoaderArguments* arguments) {
    LoadEventSet(&child->m_pCollisionEvents, arguments);
    phEventPlayer_SetEventSet(&child->m_collisionPlayer, phGuestPtr<phEventSetLayout>(child->m_pCollisionEvents));
}

/** "breakEvents" @ 0x821236F0 | size: 0x70 */
void fragTypeChild_LoadBreakEvents(fragTypeChildLayout* child, const fragLoaderArguments* arguments) {
    LoadEventSet(&child->m_pBreakEvents, arguments);
    phEventPlayer_SetEventSet(&child->m_breakPlayer, phGuestPtr<phEventSetLayout>(child->m_pBreakEvents));
}

/** The mass of a part of density 300, or 0 without a bound. @ 0x82123E78 | size: 0x9C */
float fragTypeChild_GetBoundMass(const void* /*unused*/, const fragDrawableLayout* drawable) {
    float volume = 0.0f;
    if (drawable->m_pBound != 0) {
        volume = phGuestVCall<8, float>(phGuestPtr<void>(drawable->m_pBound));
        if (volume < 0.0f) {
            nop_8240E6D0("Bound part has volume %f!", volume);
            volume = -volume;
        }
    }
    const float mass = volume * kDensity;
    return phSelect(-mass, 0.0f, mass);
}

/** Registers a function for all entities of a section, as "section value" has them. */
template <class Object>
static void Register(rmcTypeFileParser& parser, const char* section, Object* object,
                     void (*load)(Object*, const fragLoaderArguments*)) {
    netCallback loader;
    loader.m_object = object;
    loader.m_function = reinterpret_cast<void*>(load);
    loader.m_kind = netCallback::kWithEvent;
    parser.RegisterLoader(section, "all", loader);
}

/** The functions that load sections of a drawable. */
static void RegisterDrawable(rmcTypeFileParser& parser, uint32_t drawable) {
    typedef void (*LoadFunction)(void*, const fragLoaderArguments*);
    void* object = phGuestPtr<void>(drawable);
    Register(parser, "bound", object, &fragDrawable_LoadBound);
    Register(parser, "lodgroup", object, reinterpret_cast<LoadFunction>(&pongCreatureInst_CC48_p42));
    Register(parser, "edge", object, reinterpret_cast<LoadFunction>(&pongCreatureInst_CC78_p33));
}

/** Reads a child, up to its closing brace. @ 0x82123760 | size: 0x568 */
fragTypeChildLayout* fragTypeChild_Load(void* tokenizer, void* shaders, uint8_t groupIndex, uint16_t boneIndex) {
    fragTypeChildLayout* child = phGuestPtr<fragTypeChildLayout>(phHeap_Allocate(sizeof(fragTypeChildLayout)));
    if (child != nullptr) {
        child = fragTypeChild_Constructor(child, nullptr, nullptr, 100.0f, 1000.0f, 0.8f, -1.0f, -1.0f,
                                          fragTypeGroupLayout::kNone, false, 0);
    }
    child->m_boneIndex = boneIndex;
    child->m_groupIndex = groupIndex;

    void* drawable = phGuestPtr<void>(phHeap_Allocate(sizeof(fragDrawableLayout)));
    if (drawable != nullptr) {
        drawable = fragDrawable_Constructor(drawable);
    }
    child->m_pDrawable = phGuestAddress(drawable);
    static_cast<fragDrawableLayout*>(drawable)->m_pShaders = phGuestAddress(shaders);

    rmcTypeFileParser parser;
    Register(parser, "DisappearsWhenDead", child, &fragTypeChild_LoadDisappearsWhenDead);
    Register(parser, "MinDamageForce", child, &fragTypeChild_LoadMinDamageForce);
    Register(parser, "DamageHealth", child, &fragTypeChild_LoadDamageHealth);
    Register(parser, "LatchBreak", child, &fragTypeChild_LoadLatchBreak);
    Register(parser, "PristineMass", child, &fragTypeChild_LoadPristineMass);
    Register(parser, "DamagedMass", child, &fragTypeChild_LoadDamagedMass);
    Register(parser, "ParentBoneIndex", child, &fragTypeChild_LoadParentBoneIndex);
    Register(parser, "continuousEvents", child, &fragTypeChild_LoadContinuousEvents);
    Register(parser, "collisionEvents", child, &fragTypeChild_LoadCollisionEvents);
    Register(parser, "breakEvents", child, &fragTypeChild_LoadBreakEvents);
    RegisterDrawable(parser, child->m_pDrawable);
    parser.Parse(*static_cast<fiAsciiTokenizer*>(tokenizer), true);

    if (child->m_pristineMass < 0.0f) {
        const float mass = fragTypeChild_GetBoundMass(child, phGuestPtr<fragDrawableLayout>(child->m_pDrawable));
        child->m_damagedMass = mass != 0.0f ? mass : 1.0f;
        child->m_pristineMass = child->m_damagedMass;
    }

    if (child->m_pContinuousEvents == 0) {
        child->m_pContinuousEvents = phGuestAddress(CreateEventSet());
    }
    if (child->m_pCollisionEvents == 0) {
        child->m_pCollisionEvents = phGuestAddress(CreateEventSet());
        phEventPlayer_SetEventSet(&child->m_collisionPlayer, phGuestPtr<phEventSetLayout>(child->m_pCollisionEvents));
    }
    if (child->m_pBreakEvents == 0) {
        child->m_pBreakEvents = phGuestAddress(CreateEventSet());
        phEventPlayer_SetEventSet(&child->m_breakPlayer, phGuestPtr<phEventSetLayout>(child->m_pBreakEvents));
    }
    return child;
}

/**
 * Reads what a child looks like when it is damaged, up to the closing brace. @ 0x82123CC8 | size: 0x1B0
 * A second damaged drawable is skipped. The mass is computed only if m_pristineMass is below 0, which
 * fragTypeChild_Load never leaves so, unless the file says it of a bound of its own.
 */
void fragTypeChild_LoadDamaged(fragTypeChildLayout* child, void* tokenizer, void* shaders) {
    char brace[0x80];
    brace[0] = '\0';
    phTokenizer_GetToken(tokenizer, brace, sizeof(brace));

    rmcTypeFileParser parser;
    if (child->m_pDamagedDrawable == 0) {
        void* drawable = rage_Alloc(sizeof(fragDrawableLayout));
        if (drawable != nullptr) {
            drawable = fragDrawable_Constructor(drawable);
        }
        child->m_pDamagedDrawable = phGuestAddress(drawable);
        static_cast<fragDrawableLayout*>(drawable)->m_pShaders = phGuestAddress(shaders);
        RegisterDrawable(parser, child->m_pDamagedDrawable);
    }
    parser.Parse(*static_cast<fiAsciiTokenizer*>(tokenizer), true);

    if (child->m_pristineMass < 0.0f) {
        const float mass =
            fragTypeChild_GetBoundMass(child, phGuestPtr<fragDrawableLayout>(child->m_pDamagedDrawable));
        child->m_damagedMass = mass != 0.0f ? mass : 1.0f;
    }
}

// =============================================================================
// Groups
// =============================================================================

/** If the next token is `name`, reads it and the number behind it. */
static bool ReadSetting(void* tokenizer, const char* name, float* value) {
    if (!fiAsciiTokenizer_CheckTokenNoCase(tokenizer, name, 0)) {
        return false;
    }
    fiAsciiTokenizer_CheckTokenNoCase(tokenizer, name, 1);
    *value = phTokenizer_GetFloat(tokenizer);
    return true;
}

/** Finds the bone with the name of a group; "a_b" also stands for "a:b". 0 if there is none. */
static uint16_t FindBoneIndex(void* skeletonData, char* name) {
    if (skeletonData == nullptr) {
        return 0;
    }
    const void* bone = AnimSkeletonData_FindBone(skeletonData, name, 0, 0);
    if (bone == nullptr) {
        if (char* underscore = strchr(name, '_')) {
            *underscore = ':';
        }
        bone = AnimSkeletonData_FindBone(skeletonData, name, 0, 0);
    }
    return bone != nullptr ? static_cast<const uint16_t*>(bone)[10] : 0;  // +0x14
}

/** Makes a child for each further bound of the drawable of `child`. Returns their number. */
static uint8_t SplitBounds(const fragTypeChildLayout* child, uint8_t* childCount, uint32_t* children) {
    fragDrawableLayout* drawable = phGuestPtr<fragDrawableLayout>(child->m_pDrawable);
    if (drawable == nullptr) {
        return 0;
    }
    const int count = drawable->m_extraBoundCount;
    uint8_t made = 0;
    // A count over 255 never ends: the original has this counter in a byte.
    for (uint8_t i = 0; i < count; i++) {
        fragDrawableLayout* part = static_cast<fragDrawableLayout*>(rage_Alloc(sizeof(fragDrawableLayout)));
        if (part != nullptr) {
            part = static_cast<fragDrawableLayout*>(fragDrawable_Constructor(part));
        }
        uint32_t* bounds = phGuestPtr<uint32_t>(drawable->m_pExtraBounds);
        part->m_pBound = bounds[i];
        bounds[i] = 0;
        part->m_boundMatrix = phGuestPtr<const phMat44>(drawable->m_pExtraBoundMatrices)[i];

        fragTypeChildLayout* copy = static_cast<fragTypeChildLayout*>(rage_Alloc(sizeof(fragTypeChildLayout)));
        if (copy != nullptr) {
            copy = fragTypeChild_Constructor(copy, part, nullptr, child->m_minDamageForce, child->m_damageHealth,
                                             child->m_latchBreak, child->m_pristineMass, child->m_damagedMass,
                                             child->m_groupIndex, false, child->m_boneIndex);
        }
        children[(*childCount)++] = phGuestAddress(copy);
        made++;
    }
    return made;
}

/** @ 0x82121EF8 | size: 0x6AC */
void fragTypeGroup_Load(void* tokenizer, void* skeletonData, void* shaders, uint8_t* groupCount, uint32_t* groups,
                        uint8_t* childCount, uint32_t* children, uint8_t parentGroup) {
    float strength = 100.0f;
    float forceTransmissionScaleUp = 0.25f;
    float forceTransmissionScaleDown = 0.25f;
    float jointStiffness = 0.0f;
    float rotationSpeed = 0.0f;
    float rotationStrength = 0.0f;
    uint8_t firstChild = fragTypeGroupLayout::kNone;
    uint8_t ownChildCount = 0;
    uint8_t ownGroupCount = 0;

    char name[0x80];
    name[0] = '\0';
    phTokenizer_GetToken(tokenizer, name, sizeof(name));

    const uint8_t groupIndex = (*groupCount)++;
    fragTypeGroupLayout* group = phGuestPtr<fragTypeGroupLayout>(phHeap_Allocate(sizeof(fragTypeGroupLayout)));
    if (group != nullptr) {
        group->m_strength = 3.0f;
        group->m_forceTransmissionScaleUp = 0.2f;
        group->m_forceTransmissionScaleDown = 0.2f;
        group->m_jointStiffness = 0.0f;
        group->m_rotationSpeed = 0.0f;
        group->m_rotationStrength = 0.0f;
        group->m_firstGroup = fragTypeGroupLayout::kNone;
        group->m_parentGroup = fragTypeGroupLayout::kNone;
        group->m_firstChild = fragTypeGroupLayout::kNone;
        group->m_childCount = 1;
        group->m_groupCount = 0;
    }
    groups[groupIndex] = phGuestAddress(group);
    strncpy(group->m_name, name, sizeof(group->m_name));
    group->m_name[sizeof(group->m_name) - 1] = '\0';
    const uint8_t firstGroup = *groupCount;

    fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "{", 1);
    while (!fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "}", 0)) {
        // A token that is none of these is not read: the original would never leave this loop.
        if (ReadSetting(tokenizer, "Strength", &strength) ||
            ReadSetting(tokenizer, "ForceTransmissionScaleUp", &forceTransmissionScaleUp) ||
            ReadSetting(tokenizer, "ForceTransmissionScaleDown", &forceTransmissionScaleDown) ||
            ReadSetting(tokenizer, "JointStiffness", &jointStiffness) ||
            ReadSetting(tokenizer, "RotationSpeed", &rotationSpeed) ||
            ReadSetting(tokenizer, "RotationStrength", &rotationStrength)) {
            continue;
        }
        if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "group", 0)) {
            fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "group", 1);
            fragTypeGroup_Load(tokenizer, skeletonData, shaders, groupCount, groups, childCount, children, groupIndex);
            ownGroupCount++;
        } else if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "child", 0)) {
            fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "child", 1);
            if (firstChild == fragTypeGroupLayout::kNone) {
                firstChild = *childCount;
            }
            const uint8_t childIndex = *childCount;
            const uint16_t boneIndex = FindBoneIndex(skeletonData, name);
            fragTypeChildLayout* child = fragTypeChild_Load(tokenizer, shaders, groupIndex, boneIndex);
            children[childIndex] = phGuestAddress(child);
            (*childCount)++;
            ownChildCount += 1 + SplitBounds(child, childCount, children);
        } else if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "damagedChild", 0)) {
            // For the first child of the group, wherever it stands.
            fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "damagedChild", 1);
            fragTypeChild_LoadDamaged(phGuestPtr<fragTypeChildLayout>(children[firstChild]), tokenizer, shaders);
        }
    }
    fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "}", 1);

    group->m_strength = strength;
    group->m_forceTransmissionScaleUp = forceTransmissionScaleUp;
    group->m_forceTransmissionScaleDown = forceTransmissionScaleDown;
    group->m_childCount = ownChildCount;
    group->m_jointStiffness = jointStiffness;
    group->m_groupCount = ownGroupCount;
    group->m_rotationSpeed = rotationSpeed;
    group->m_firstChild = firstChild;
    group->m_rotationStrength = rotationStrength;
    group->m_parentGroup = parentGroup;
    group->m_firstGroup = firstGroup;
}

/** @ 0x82118DB8 | size: 0x44 */
void fragType_LoadChild(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    const fragDrawableLayout* common = phGuestPtr<fragDrawableLayout>(type->m_pCommonDrawable);
    type->m_pUnkChild = phGuestAddress(fragTypeChild_Load(phGuestPtr<void>(arguments->m_pTokenizer),
                                                          phGuestPtr<void>(common->m_pShaders),
                                                          fragTypeGroupLayout::kNone, 0));
}

/** @ 0x82118E00 | size: 0x6C */
void fragType_LoadGroup(fragTypeLayout* type, const fragLoaderArguments* arguments) {
    const fragDrawableLayout* common = phGuestPtr<fragDrawableLayout>(type->m_pCommonDrawable);
    // The original tests the pointer here, but not for the shaders.
    void* skeletonData = common != nullptr ? phGuestPtr<void>(common->m_pSkeletonData) : nullptr;
    fragTypeGroup_Load(phGuestPtr<void>(arguments->m_pTokenizer), skeletonData, phGuestPtr<void>(common->m_pShaders),
                       &type->m_groupCount, phGuestPtr<uint32_t>(type->m_pGroups), &type->m_childCount,
                       phGuestPtr<uint32_t>(type->m_pChildren), fragTypeGroupLayout::kNone);
    type->m_rootGroupCount++;
}

} // namespace rage
