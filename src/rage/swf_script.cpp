/**
 * swf_script.cpp — objects and arrays of the Flash scripts, and the classes of the player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/swf_internal.hpp"

#include <cmath>
#include <cstring>

#include "rage/crt_random.h"
#include "rage/grc_setup_types.h"

namespace rage {

// ─── swfSCRIPTOBJECT ─────────────────────────────────────────────────────────

/** swfSCRIPTOBJECT::~swfSCRIPTOBJECT @ 0x823F8AE0 | size: 0x68 */
swfSCRIPTOBJECT::~swfSCRIPTOBJECT() {}

/** swfSCRIPTOBJECT::Mark @ 0x823FED10 | size: 0x8 */
void swfSCRIPTOBJECT::Mark() {
    m_members.Mark();
}

/** swfSCRIPTOBJECT::GetMemberCount @ 0x823F8B48 | size: 0x28 */
int swfSCRIPTOBJECT::GetMemberCount() {
    return m_members.GetCount();
}

/** swfSCRIPTOBJECT::GetMemberByIndex @ 0x823FC1A0 | size: 0x8 */
bool swfSCRIPTOBJECT::GetMemberByIndex(int index, char* name, swfVALUE* value) {
    return m_members.GetByIndex(index, name, value);
}

/** swfSCRIPTOBJECT::GetMember @ 0x823FBFC0 | size: 0x1E0 */
bool swfSCRIPTOBJECT::GetMember(const swfVALUE& name, swfVALUE& value) {
    const char* const text = name.ToString(g_swfStringBuffer, kSwfStringBufferSize);
    if (strcmp(text, "this") == 0) {
        value = swfVALUE(this);
        return true;
    }
    if (strcmp(text, "prototype") == 0) {
        if (m_pPrototype == nullptr) {
            m_pPrototype = new swfSCRIPTOBJECT;
        }
        value = swfVALUE(m_pPrototype);
        return true;
    }

    // The variables of the player and of the movie are visible in every object.
    const swfVALUE* member = m_members.Find(text);
    if (member == nullptr) {
        member = g_pSwfBuiltins->Find(text);
    }
    if (member == nullptr) {
        member = g_pSwfGlobal->m_members.Find(text);
    }
    if (member == nullptr) {
        return false;
    }
    value = *member;
    return true;
}

/** swfSCRIPTOBJECT::SetMember @ 0x823FC8A8 | size: 0x60 */
bool swfSCRIPTOBJECT::SetMember(const swfVALUE& name, const swfVALUE& value) {
    m_members.Insert(name.ToString(g_swfStringBuffer, kSwfStringBufferSize), value);
    return true;
}

/** swfSCRIPTOBJECT::DeleteMember @ 0x823FC848 | size: 0x60 */
void swfSCRIPTOBJECT::DeleteMember(const char* name, swfVALUE& oldValue) {
    GetMember(swfVALUE(name), oldValue);
    m_members.Delete(name);
}

/** swfSCRIPTOBJECT::CallMethod @ 0x823FEA28 | size: 0x120 */
void swfSCRIPTOBJECT::CallMethod(const char* name, int argumentCount, swfVALUE* arguments, swfVALUE& result) {
    swfVALUE method;
    if (!GetMember(swfVALUE(name), method)) {
        rage_DebugLog("Unsupported script method: %s", name);
        result = swfVALUE(0);
        return;
    }

    result = swfVALUE(static_cast<swfBASE*>(nullptr));
    if (method.m_type == SWF_VALUE_NATIVE) {
        method.m_native(this, argumentCount, arguments, &result);
    } else if (method.m_type == SWF_VALUE_OBJECT) {
        const int depth = g_swfStackDepth;
        method.m_object->Call(argumentCount, arguments, this, nullptr);
        if (g_swfStackDepth > depth) {
            result = swfPopValue();
        }
    }
}

// ─── swfSCRIPTARRAY ──────────────────────────────────────────────────────────

/** swfSCRIPTARRAY::~swfSCRIPTARRAY @ 0x823FF218 | size: 0x90 */
swfSCRIPTARRAY::~swfSCRIPTARRAY() {
    if (m_capacity != 0) {
        delete[] m_pElements;
    }
}

/** swfSCRIPTARRAY::GetMember @ 0x823FEB48 | size: 0xF0 */
bool swfSCRIPTARRAY::GetMember(const swfVALUE& name, swfVALUE& value) {
    if (name.IsString()) {
        if (strcmp(name.ToString(g_swfStringBuffer, kSwfStringBufferSize), "length") == 0) {
            value = swfVALUE(static_cast<int32_t>(m_count));
            return true;
        }
    } else {
        const int index = name.ToInt();
        if (index >= 0 && index < m_count) {
            value = m_pElements[index];
            return true;
        }
    }
    return swfSCRIPTOBJECT::GetMember(name, value);
}

/** swfSCRIPTARRAY::SetMember @ 0x823FEC38 | size: 0x70 */
bool swfSCRIPTARRAY::SetMember(const swfVALUE& name, const swfVALUE& value) {
    const int index = name.ToInt();
    if (index >= m_count) {
        return false;
    }
    m_pElements[index] = value;
    return true;
}

/** swfSCRIPTARRAY::Construct @ 0x823FDB08 | size: 0xF8 */
void swfSCRIPTARRAY::Construct(swfBASE* self, int argumentCount, swfVALUE* arguments, swfVALUE*) {
    swfSCRIPTARRAY* const array = static_cast<swfSCRIPTARRAY*>(self);
    delete[] array->m_pElements;
    array->m_capacity = static_cast<uint16_t>(argumentCount);
    array->m_pElements = argumentCount != 0 ? new swfVALUE[argumentCount] : nullptr;
    array->m_count = static_cast<uint16_t>(argumentCount);
    for (int i = 0; i < argumentCount; ++i) {
        array->SetMember(swfVALUE(i), arguments[i]);
    }
}

// ─── Math ────────────────────────────────────────────────────────────────────

/** MathSin @ 0x823FD888 | size: 0x48 */
static void MathSin(swfBASE*, int, swfVALUE* arguments, swfVALUE* result) {
    result->m_type = SWF_VALUE_FLOAT;
    result->m_float = sinf(arguments[0].ToFloat());
}

/** MathCos @ 0x823FD8D0 | size: 0x48 */
static void MathCos(swfBASE*, int, swfVALUE* arguments, swfVALUE* result) {
    result->m_type = SWF_VALUE_FLOAT;
    result->m_float = cosf(arguments[0].ToFloat());
}

/** MathTan @ 0x823FD918 | size: 0x48 */
static void MathTan(swfBASE*, int, swfVALUE* arguments, swfVALUE* result) {
    result->m_type = SWF_VALUE_FLOAT;
    result->m_float = tanf(arguments[0].ToFloat());
}

/** MathAtan @ 0x823FD960 | size: 0x48 */
static void MathAtan(swfBASE*, int, swfVALUE* arguments, swfVALUE* result) {
    result->m_type = SWF_VALUE_FLOAT;
    result->m_float = atanf(arguments[0].ToFloat());
}

/** MathAcos @ 0x823FD9A8 | size: 0x48 */
static void MathAcos(swfBASE*, int, swfVALUE* arguments, swfVALUE* result) {
    result->m_type = SWF_VALUE_FLOAT;
    result->m_float = acosf(arguments[0].ToFloat());
}

/** MathAsin @ 0x823FD9F0 | size: 0x48 */
static void MathAsin(swfBASE*, int, swfVALUE* arguments, swfVALUE* result) {
    result->m_type = SWF_VALUE_FLOAT;
    result->m_float = asinf(arguments[0].ToFloat());
}

/** MathSqrt @ 0x823FDA38 | size: 0x48 */
static void MathSqrt(swfBASE*, int, swfVALUE* arguments, swfVALUE* result) {
    result->m_type = SWF_VALUE_FLOAT;
    result->m_float = sqrtf(arguments[0].ToFloat());
}

/** MathRandom @ 0x823FDA80 | size: 0x58  0 up to and including 1 */
static void MathRandom(swfBASE*, int, swfVALUE*, swfVALUE* result) {
    result->m_type = SWF_VALUE_FLOAT;
    result->m_float = static_cast<float>(xe_rand()) * (1.0f / 32767.0f);
}

// ─── Key ─────────────────────────────────────────────────────────────────────

/** ReturnZero @ 0x823FDAD8 | size: 0x18  `getAscii` and `getCode` */
static void ReturnZero(swfBASE*, int, swfVALUE*, swfVALUE* result) {
    result->m_type = SWF_VALUE_INT;
    result->m_int = 0;
}

/** ReturnFalse @ 0x823FDAF0 | size: 0x18  `isDown` and `isToggled` */
static void ReturnFalse(swfBASE*, int, swfVALUE*, swfVALUE* result) {
    result->m_type = SWF_VALUE_BOOL;
    result->m_bool = false;
}

/** `addListener` and `removeListener` [0x8240E6D0] */
static void DoNothing(swfBASE*, int, swfVALUE*, swfVALUE*) {}

// ─── Sound ───────────────────────────────────────────────────────────────────

static void PlaySoundDefault(const char* name, bool loop);
static void StopSoundDefault(const char* name);

/** SoundAttach @ 0x823FDC00 | size: 0x48 */
static void SoundAttach(swfBASE* self, int, swfVALUE* arguments, swfVALUE*) {
    self->SetMember(swfVALUE("soundName"), arguments[0]);
}

/** SoundStart @ 0x823FDC48 | size: 0xB0 */
static void SoundStart(swfBASE* self, int argumentCount, swfVALUE* arguments, swfVALUE*) {
    char buffer[256];
    swfVALUE soundName;
    self->GetMember(swfVALUE("soundName"), soundName);
    const bool loop = argumentCount == 2 ? arguments[1].ToBool() : false;
    g_pSwfPlaySound(soundName.ToString(buffer, sizeof(buffer)), loop);
}

/** SoundStop @ 0x823FDCF8 | size: 0x78 */
static void SoundStop(swfBASE* self, int, swfVALUE*, swfVALUE*) {
    char buffer[256];
    swfVALUE soundName;
    self->GetMember(swfVALUE("soundName"), soundName);
    g_pSwfStopSound(soundName.ToString(buffer, sizeof(buffer)));
}

/** SoundConstruct @ 0x823FDD70 | size: 0xD0 */
static void SoundConstruct(swfBASE* self, int, swfVALUE*, swfVALUE*) {
    self->SetMember(swfVALUE("attachSound"), swfVALUE(&SoundAttach));
    self->SetMember(swfVALUE("start"), swfVALUE(&SoundStart));
    self->SetMember(swfVALUE("stop"), swfVALUE(&SoundStop));
}

/** PlaySoundDefault @ 0x823F8CC0 | size: 0x38 */
static void PlaySoundDefault(const char* name, bool loop) {
    rage_DebugLog("PlaySound(%s,%s)", name, loop ? "looped" : "oneshot");
}

/** StopSoundDefault @ 0x823F8CF8 | size: 0x10 */
static void StopSoundDefault(const char* name) {
    rage_DebugLog("StopSound(%s)", name);
}

// ─── Color ───────────────────────────────────────────────────────────────────

/** ColorSetRgb @ 0x823FDE40 | size: 0xE0 */
static void ColorSetRgb(swfBASE* self, int, swfVALUE* arguments, swfVALUE*) {
    swfVALUE target;
    self->GetMember(swfVALUE("_target"), target);
    swfINSTANCE* const instance = dynamic_cast<swfINSTANCE*>(target.ToObject());
    const int color = arguments[0].ToInt();
    instance->m_drawState.m_color[0] = static_cast<uint8_t>(color >> 16);
    instance->m_drawState.m_color[1] = static_cast<uint8_t>(color >> 8);
    instance->m_drawState.m_color[2] = static_cast<uint8_t>(color);
}

/** ColorConstruct @ 0x823FDF20 | size: 0x88 */
static void ColorConstruct(swfBASE* self, int, swfVALUE* arguments, swfVALUE*) {
    self->SetMember(swfVALUE("setRGB"), swfVALUE(&ColorSetRgb));
    self->SetMember(swfVALUE("_target"), arguments[0]);
}

// ─── Registration ────────────────────────────────────────────────────────────

/** Shared by all movies and always empty. @ 0x825D1C28 */
static swfSCRIPTOBJECT s_sharedObject;

/** swfRegisterBuiltins @ 0x823FDFA8 | size: 0x558 */
void swfRegisterBuiltins() {
    xe_srand(static_cast<uint32_t>(__mftb()));

    swfSCRIPTOBJECT* const math = new swfSCRIPTOBJECT;
    g_pSwfBuiltins->Insert("Math", swfVALUE(math));
    math->SetMember(swfVALUE("sin"), swfVALUE(&MathSin));
    math->SetMember(swfVALUE("cos"), swfVALUE(&MathCos));
    math->SetMember(swfVALUE("tan"), swfVALUE(&MathTan));
    math->SetMember(swfVALUE("atan"), swfVALUE(&MathAtan));
    math->SetMember(swfVALUE("asin"), swfVALUE(&MathAsin));
    math->SetMember(swfVALUE("acos"), swfVALUE(&MathAcos));
    math->SetMember(swfVALUE("sqrt"), swfVALUE(&MathSqrt));
    math->SetMember(swfVALUE("random"), swfVALUE(&MathRandom));

    swfSCRIPTOBJECT* const key = new swfSCRIPTOBJECT;
    g_pSwfBuiltins->Insert("Key", swfVALUE(key));
    key->SetMember(swfVALUE("addListener"), swfVALUE(&DoNothing));
    key->SetMember(swfVALUE("getAscii"), swfVALUE(&ReturnZero));
    key->SetMember(swfVALUE("getCode"), swfVALUE(&ReturnZero));
    key->SetMember(swfVALUE("isDown"), swfVALUE(&ReturnFalse));
    key->SetMember(swfVALUE("isToggled"), swfVALUE(&ReturnFalse));
    key->SetMember(swfVALUE("removeListener"), swfVALUE(&DoNothing));

    g_pSwfBuiltins->Insert("Stage", swfVALUE(g_pSwfStage));
    g_pSwfBuiltins->Insert("MovieClip", swfVALUE(new swfSCRIPTOBJECT));
    g_pSwfBuiltins->Insert("_global", swfVALUE(g_pSwfGlobal));
    g_pSwfBuiltins->Insert("SharedObject", swfVALUE(&s_sharedObject));
    g_pSwfBuiltins->Insert("Array", swfVALUE(&swfSCRIPTARRAY::Construct));
    g_pSwfBuiltins->Insert("Sound", swfVALUE(&SoundConstruct));
    g_pSwfBuiltins->Insert("Color", swfVALUE(&ColorConstruct));
}

// ─── Names ───────────────────────────────────────────────────────────────────

constexpr int kInternedNameSize = 64;
constexpr int kInternedNameCount = 128;
static char s_internedNames[kInternedNameCount][kInternedNameSize];     // @ 0x82602848

/** swfInternName @ 0x823F9FB0 | size: 0x100 */
const char* swfInternName(const char* name) {
    int freeIndex = -1;
    for (int i = 0; i < kInternedNameCount; ++i) {
        if (freeIndex == -1 && s_internedNames[i][0] == '\0') {
            freeIndex = i;
        }
        if (s_internedNames[i][0] != '\0' && strcmp(s_internedNames[i], name) == 0) {
            return s_internedNames[i];
        }
    }
    if (freeIndex < 0) {
        return nullptr;
    }
    strncpy(s_internedNames[freeIndex], name, kInternedNameSize);
    return s_internedNames[freeIndex];
}

void swfForgetNames() {
    memset(s_internedNames, 0, sizeof(s_internedNames));
}

}  // namespace rage

void (*g_pSwfPlaySound)(const char* name, bool loop) = rage::PlaySoundDefault;  // @ 0x825C2D68
void (*g_pSwfStopSound)(const char* name) = rage::StopSoundDefault;             // @ 0x825C2D6C
