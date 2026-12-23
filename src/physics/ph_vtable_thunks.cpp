/**
 * ph_vtable_thunks.cpp — small virtual-table entries named ph_vtXXXX_NN after the low
 * half of the vtable address and the slot. Mostly this-pointer adjustors,
 * plain field getters/setters and a few destructors.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_field_access.hpp"
#include "ph_physics_internal.hpp"
#include "ph_xaudio_voice.hpp"

// In ph_xaudio_objects.cpp
extern void ke_C750(void* object);  // @ 0x8246C750
extern void ke_D440(void* object);  // @ 0x8246D440
extern void ke_A428(void* object);  // @ 0x8246A428

namespace rage {

int ph_vt5A78_63_GetFloat108(void* thisPtr, float* out);
int ph_vt5A80_63_GetFloat112(void* thisPtr, float* out);

// =============================================================================
// phDemoWorld vtable thunks (vt3DB0) — this-adjustor + tail-call patterns
// Vtable @ 0x82003DB0 (phDemoWorld)
// =============================================================================

// ph_vt3DB0_7_9140 @ 0x82449140 | size: 0x8
// Adjusts this by -4, tail-calls ph_A330 (slot 7 thunk)
void* ph_vt3DB0_7_Thunk(void* thisPtr, uint32_t flags) {
    return ph_A330(SubObject(thisPtr, -4), flags);
}

// ph_vt3DB0_8_9148 @ 0x82449148 | size: 0x8
// Adjusts this by -4, tail-calls ph_vt3DB0_12_8DB8 (slot 8 thunk)
int32_t ph_vt3DB0_8_Thunk(void* thisPtr) {
    return ph_vt3DB0_12_8DB8(SubObject(thisPtr, -4));
}

// ph_vt3DB0_9_9150 @ 0x82449150 | size: 0x8
// Adjusts this by -4, tail-calls ph_vt3DB0_13_8E10 (slot 9 thunk)
int32_t ph_vt3DB0_9_Thunk(void* thisPtr) {
    return ph_vt3DB0_13_8E10(SubObject(thisPtr, -4));
}

// ph_vt3DB0_53_B380 @ 0x8244B380 | size: 0x8
// Returns field at offset +132 (getter)
uint32_t ph_vt3DB0_53_GetField132(void* thisPtr) {
    return *(uint32_t*)((char*)thisPtr + 132);
}

// ph_vt3DB0_30_AA30 @ 0x8244AA30 | size: 0x28
// Calls slot 1 of `target` with this subobject as the argument. The subobject is
// at +12 of the complete object; null is passed when the complete object is null.
void ph_vt3DB0_30_Dispatch(void* thisPtr, void* target) {
    void* completeObject = (char*)thisPtr - 12;
    void* argument = completeObject != nullptr ? thisPtr : nullptr;
    void** vtable = *(void***)target;
    typedef void (*VFn)(void*, void*);
    ((VFn)vtable[1])(target, argument);
}

// ph_vt3DB0_46_B5C0 @ 0x8244B5C0 | size: 0x30
// Calls vtable slot 1 on self, then reads byte at +0 from result
uint8_t ph_vt3DB0_46_GetBoundType(void* thisPtr) {
    typedef void* (*VFn1)(void*);
    void** vtable = *(void***)thisPtr;
    void* bound = ((VFn1)vtable[1])(thisPtr);
    return *(uint8_t*)bound;
}

// ph_vt3DB0_47_B5F0 @ 0x8244B5F0 | size: 0x34
// Calls vtable slot 1, extracts bits 5-7 from byte at +5
uint8_t ph_vt3DB0_47_GetBoundFlags3(void* thisPtr) {
    typedef void* (*VFn1)(void*);
    void** vtable = *(void***)thisPtr;
    void* bound = ((VFn1)vtable[1])(thisPtr);
    return (*(uint8_t*)((char*)bound + 5) >> 3) & 0x7;
}

// ph_vt3DB0_48_B628 @ 0x8244B628 | size: 0x30
// Calls vtable slot 1, returns uint16 at +6
uint16_t ph_vt3DB0_48_GetBoundMaterial(void* thisPtr) {
    typedef void* (*VFn1)(void*);
    void** vtable = *(void***)thisPtr;
    void* bound = ((VFn1)vtable[1])(thisPtr);
    return *(uint16_t*)((char*)bound + 6);
}

// ph_vt3DB0_49_B658 @ 0x8244B658 | size: 0x30
// Calls vtable slot 1, returns byte at +8
uint8_t ph_vt3DB0_49_GetBoundIndex(void* thisPtr) {
    typedef void* (*VFn1)(void*);
    void** vtable = *(void***)thisPtr;
    void* bound = ((VFn1)vtable[1])(thisPtr);
    return *(uint8_t*)((char*)bound + 8);
}

// ph_vt3DB0_45_B7A0 @ 0x8244B7A0 | size: 0x3C
// Calls vtable slot 11 with the arguments it was given and adds the offset to the result
void* ph_vt3DB0_45_GetOffsetPtr(void* thisPtr, uint32_t offset) {
    typedef uint8_t* (*VFn11)(void*);
    return VirtualSlot<VFn11>(thisPtr, 11)(thisPtr) + offset;
}

// =============================================================================
// phInst vtable thunks (vt57D8) — phInst embedded at +12
// Vtable @ 0x820057D8 (phInst)
// =============================================================================

// ph_vt57D8_0_FF70 @ 0x8245FF70 | size: 0x8
// Adjusts this by -12 (back to container), tail-calls constructor at 0x82460718
void* ph_vt57D8_0_Thunk(void* thisPtr, uint32_t flags) {
    return ph_vt57D8_20_0718(SubObject(thisPtr, -12), flags);
}

// ph_vt57D8_7_FF78 @ 0x8245FF78 | size: 0x10
// Reads byte at +152, stores to output ptr, returns 0
int ph_vt57D8_7_GetByte152(void* thisPtr, uint8_t* out) {
    *out = *((uint8_t*)thisPtr + 152);
    return 0;
}

// ph_vt57D8_13_00C0 @ 0x824600C0 | size: 0x10
// Gets float at +92, stores to output ptr, returns 0
int ph_vt57D8_13_GetFloat92(void* thisPtr, float* out) {
    *out = *(float*)((char*)thisPtr + 92);
    return 0;
}

// ph_vt57D8_14_00D0 @ 0x824600D0 | size: 0x10
// Sets float at +92 from f1 parameter, returns 0
int ph_vt57D8_14_SetFloat92(void* thisPtr, float value) {
    *(float*)((char*)thisPtr + 92) = value;
    return 0;
}

// ph_vt57D8_15_00E0 @ 0x824600E0 | size: 0x10
// Gets float at +96, stores to output ptr, returns 0
int ph_vt57D8_15_GetFloat96(void* thisPtr, float* out) {
    *out = *(float*)((char*)thisPtr + 96);
    return 0;
}

// ph_vt57D8_16_00F0 @ 0x824600F0 | size: 0x10
// Sets float at +96 from f1 parameter, returns 0
int ph_vt57D8_16_SetFloat96(void* thisPtr, float value) {
    *(float*)((char*)thisPtr + 96) = value;
    return 0;
}

// ph_vt57D8_45_1338 @ 0x82461338 | size: 0x14
// Dispatches through vtable slot 7 with arg from r4+8
void ph_vt57D8_45_DispatchSlot7(void* thisPtr, void* param) {
    uint32_t arg = *(uint32_t*)((char*)param + 8);
    void** vtable = *(void***)thisPtr;
    typedef void (*VFn)(void*, uint32_t);
    ((VFn)vtable[7])(thisPtr, arg);
}

// ph_vt57D8_30_13B8 @ 0x824613B8 | size: 0x8
// Adjusts this by -4, tail-calls aud_1498
void ph_vt57D8_30_Thunk(void* thisPtr) {
    aud_1498((char*)thisPtr - 4);
}

// ph_vt57D8_37_13C0 @ 0x824613C0 | size: 0x14
// Increments uint32 at (this+4)+4 (reference counter at +8)
uint32_t ph_vt57D8_37_IncrementRefCount(void* thisPtr) {
    uint32_t* counter = (uint32_t*)((char*)thisPtr + 8);
    uint32_t newVal = *counter + 1;
    *counter = newVal;
    return newVal;
}

// ph_vt57D8_39_1420 @ 0x82461420 | size: 0x1C
// Initializes a 5-byte status struct: type=2, id=0, flag=0
int ph_vt57D8_39_InitStatus(void* /*thisPtr*/, void* status) {
    *(uint8_t*)((char*)status + 0) = 2;
    *(uint16_t*)((char*)status + 2) = 0;
    *(uint8_t*)((char*)status + 4) = 0;
    return 0;
}

// ph_vt57D8_27_8958 @ 0x82468958 | size: 0x24
// Initializes a status struct with type=4, a global uint16 value, and flag=0
int ph_vt57D8_27_InitStatusWithGlobal(void* /*thisPtr*/, void* status) {
    *(uint8_t*)((char*)status + 0) = 4;
    *(uint16_t*)((char*)status + 2) = g_phDefaultStatusId;
    *(uint8_t*)((char*)status + 4) = 0;
    return 0;
}

// ph_vt57D8_36_8A20 @ 0x82468A20 | size: 0xC
// Stores (this - 4) to output pointer (adjustor for getting container ptr)
void ph_vt57D8_36_GetContainerPtr(void* thisPtr, void** out) {
    *out = (char*)thisPtr - 4;
}

// ph_vt57D8_46_8A30 @ 0x82468A30 | size: 0x8
// Stores this pointer to output (identity getter)
void ph_vt57D8_46_GetSelfPtr(void* thisPtr, void** out) {
    *out = thisPtr;
}

// ph_vt57D8_35_8CD0 @ 0x82468CD0 | size: 0x8
// Adjusts this by -4, tail-calls CPeakMeterEffect_vfn_5
int32_t ph_vt57D8_35_Thunk(void* thisPtr, uint32_t* value) {
    return CPeakMeterEffect_vfn_5(SubObject(thisPtr, -4), value);
}

// =============================================================================
// phInst2 vtable thunks (vt58FC) — phInst variant at +4
// Vtable @ 0x820058FC (phInst2)
// =============================================================================

// ph_vt58FC_0_4E38 @ 0x82464E38 | size: 0x8
// Adjusts this by -4, tail-calls phInst_5910_p39
void ph_vt58FC_0_Thunk(void* thisPtr) {
    phInst_5910_p39((char*)thisPtr - 4);
}

// ph_vt58FC_14_4E60 @ 0x82464E60 | size: 0x10
// Gets byte at +26, stores to output ptr, returns 0
int ph_vt58FC_14_GetByte26(void* thisPtr, uint8_t* out) {
    *out = *((uint8_t*)thisPtr + 26);
    return 0;
}

// ph_vt58FC_15_4E70 @ 0x82464E70 | size: 0x10
// Sets byte at +26, returns 0
int ph_vt58FC_15_SetByte26(void* thisPtr, uint8_t value) {
    *((uint8_t*)thisPtr + 26) = value;
    return 0;
}

// =============================================================================
// phInstGfx vtable thunks (vt5A40/vt5A60) — graphics physics instances
// Vtable @ 0x82005A40 / 0x82005A60
// =============================================================================

// ph_vt5A40_0_6108 @ 0x82466108 | size: 0x10
// Destructor body: leaves the base class vtable
void ph_vt5A40_0_SetVtable(void* thisPtr) {
    FieldAt<uint32_t>(thisPtr, 0) = 0x82003DB0;
}

// ph_vt5A60_40_68C0 @ 0x824668C0 | size: 0x8
// Adjusts this by -4, tail-calls aud_6A20_wrap_6A20
void ph_vt5A60_40_Thunk(void* thisPtr) {
    aud_6A20_wrap_6A20((char*)thisPtr - 4);
}

// ph_vt5A60_20_68C8 @ 0x824668C8 | size: 0x8
// Adjusts this by -16, tail-calls aud_6A20_wrap_6A20
void ph_vt5A60_20_Thunk(void* thisPtr) {
    aud_6A20_wrap_6A20((char*)thisPtr - 16);
}

// ph_vt5A60_22_68D0 @ 0x824668D0 | size: 0x8
// Adjusts this by -16, tail-calls XAudioXmaVoice_SubmitPacket
int32_t ph_vt5A60_22_Thunk(void* thisPtr, const uint32_t* packet, uint32_t flags) {
    return XAudioXmaVoice_SubmitPacket(SubObject(thisPtr, -16), packet, flags);
}

// ph_vt5A60_23_7230 @ 0x82467230 | size: 0x8
// Adjusts this by -16, tail-calls XAudioXmaVoice_Flush
int32_t ph_vt5A60_23_Thunk(void* thisPtr) {
    return XAudioXmaVoice_Flush(SubObject(thisPtr, -16));
}

// ph_vt5A60_32_7238 @ 0x82467238 | size: 0x8
// Adjusts this by -16, tail-calls XAudioXmaVoice_SetFormat
int32_t ph_vt5A60_32_Thunk(void* thisPtr, const uint32_t* format, uint8_t value) {
    return XAudioXmaVoice_SetFormat(SubObject(thisPtr, -16), format, value);
}

// ph_vt5A60_34_7240 @ 0x82467240 | size: 0x8
// Adjusts this by -16, tail-calls XAudioXmaVoice_SetVolume
int32_t ph_vt5A60_34_Thunk(void* thisPtr, float volume) {
    return XAudioXmaVoice_SetVolume(SubObject(thisPtr, -16), volume);
}

// ph_vt5A60_36_7248 @ 0x82467248 | size: 0x8
// Adjusts this by -16, tail-calls XAudioXmaVoice_SetPitch
int32_t ph_vt5A60_36_Thunk(void* thisPtr, float pitch) {
    return XAudioXmaVoice_SetPitch(SubObject(thisPtr, -16), pitch);
}

// ph_vt5A60_28_7C18 @ 0x82467C18 | size: 0x8
// Adjusts this by -16, tail-calls XAudioXmaVoice_Start
int32_t ph_vt5A60_28_Thunk(void* thisPtr) {
    return XAudioXmaVoice_Start(SubObject(thisPtr, -16));
}

// ph_vt5A60_29_7C20 @ 0x82467C20 | size: 0x8
// Adjusts this by -16, tail-calls XAudioXmaVoice_Stop
int32_t ph_vt5A60_29_Thunk(void* thisPtr, uint32_t flags) {
    return XAudioXmaVoice_Stop(SubObject(thisPtr, -16), flags);
}

// ph_vt5A60_59_89A0 @ 0x824689A0 | size: 0x10
// Gets byte at +168, stores to output ptr, returns 0
int ph_vt5A60_59_GetByte168(void* thisPtr, uint8_t* out) {
    *out = *((uint8_t*)thisPtr + 168);
    return 0;
}

// ph_vt5A60_53_8A38 @ 0x82468A38 | size: 0x8
// Adjusts this by +4, tail-calls XAudioVoice_GetParameter
int32_t ph_vt5A60_53_Thunk(void* thisPtr, uint8_t group, uint8_t parameter, void* data) {
    return XAudioVoice_GetParameter(SubObject(thisPtr, 4), group, parameter, data);
}

// ph_vt5A60_54_8A40 @ 0x82468A40 | size: 0x8
// Adjusts this by +4, tail-calls XAudioVoice_SetParameter
int32_t ph_vt5A60_54_Thunk(void* thisPtr, uint8_t group, uint8_t parameter, void* data) {
    return XAudioVoice_SetParameter(SubObject(thisPtr, 4), group, parameter, data);
}

// ph_vt5A60_47_8CD8 @ 0x82468CD8 | size: 0x8
// Adjusts this by -4, tail-calls ph_vt57D8_27_InitStatusWithGlobal
int32_t ph_vt5A60_47_Thunk(void* thisPtr, void* status) {
    return ph_vt57D8_27_InitStatusWithGlobal(SubObject(thisPtr, -4), status);
}

// ph_vt5A60_48_8CE0 @ 0x82468CE0 | size: 0x8
// Adjusts this by -4, tail-calls ph_vt5A60_53_Thunk
int32_t ph_vt5A60_48_Thunk(void* thisPtr, uint8_t group, uint8_t parameter, void* data) {
    return ph_vt5A60_53_Thunk(SubObject(thisPtr, -4), group, parameter, data);
}

// ph_vt5A60_49_8CE8 @ 0x82468CE8 | size: 0x8
// Adjusts this by -4, tail-calls ph_vt5A60_54_Thunk
int32_t ph_vt5A60_49_Thunk(void* thisPtr, uint8_t group, uint8_t parameter, void* data) {
    return ph_vt5A60_54_Thunk(SubObject(thisPtr, -4), group, parameter, data);
}

// ph_vt5A60_24_8D00 @ 0x82468D00 | size: 0x8
// Adjusts this by -16, tail-calls XAudioXmaVoice_GetLoopCount
int32_t ph_vt5A60_24_Thunk(void* thisPtr, uint32_t* loopCount) {
    return XAudioXmaVoice_GetLoopCount(SubObject(thisPtr, -16), loopCount);
}

// ph_vt5A60_25_8D08 @ 0x82468D08 | size: 0x8
// Adjusts this by -16, tail-calls XAudioXmaVoice_SetLoopCount
int32_t ph_vt5A60_25_Thunk(void* thisPtr, uint32_t loopCount) {
    return XAudioXmaVoice_SetLoopCount(SubObject(thisPtr, -16), loopCount);
}

// ph_vt5A60_26_8D10 @ 0x82468D10 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A70_63_6980
int32_t ph_vt5A60_26_Thunk(void* thisPtr, uint32_t* value) {
    return ph_vt5A70_63_6980(SubObject(thisPtr, -16), value);
}

// ph_vt5A60_27_8D18 @ 0x82468D18 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A60_59_GetByte168
int32_t ph_vt5A60_27_Thunk(void* thisPtr, uint8_t* out) {
    return ph_vt5A60_59_GetByte168(SubObject(thisPtr, -16), out);
}

// ph_vt5A60_31_8D20 @ 0x82468D20 | size: 0x8
// Adjusts this by -16, tail-calls XAudioXmaVoice_GetFormat
int32_t ph_vt5A60_31_Thunk(void* thisPtr, uint32_t* format, uint8_t* value) {
    return XAudioXmaVoice_GetFormat(SubObject(thisPtr, -16), format, value);
}

// ph_vt5A60_33_8D30 @ 0x82468D30 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A78_63_GetFloat108
int32_t ph_vt5A60_33_Thunk(void* thisPtr, float* out) {
    return ph_vt5A78_63_GetFloat108(SubObject(thisPtr, -16), out);
}

// ph_vt5A60_35_8D40 @ 0x82468D40 | size: 0x8
// Adjusts this by -16, tail-calls ph_vt5A80_63_GetFloat112
int32_t ph_vt5A60_35_Thunk(void* thisPtr, float* out) {
    return ph_vt5A80_63_GetFloat112(SubObject(thisPtr, -16), out);
}

// ph_vt5A60_30_9098 @ 0x82469098 | size: 0x8
// Adjusts this by -16, tail-calls XAudioXmaVoice_Discontinuity
int32_t ph_vt5A60_30_Thunk(void* thisPtr) {
    return XAudioXmaVoice_Discontinuity(SubObject(thisPtr, -16));
}

// =============================================================================
// phInstGfxExt vtable thunks (vt5A78/5A74/5A80) — field getters
// =============================================================================

// ph_vt5A78_63_89B0 @ 0x824689B0 | size: 0x10
// Gets float at +108, stores to output ptr, returns 0
int ph_vt5A78_63_GetFloat108(void* thisPtr, float* out) {
    *out = *(float*)((char*)thisPtr + 108);
    return 0;
}

// ph_vt5A80_63_89C0 @ 0x824689C0 | size: 0x10
// Gets float at +112, stores to output ptr, returns 0
int ph_vt5A80_63_GetFloat112(void* thisPtr, float* out) {
    *out = *(float*)((char*)thisPtr + 112);
    return 0;
}

// ph_vt5A74_63_8A10 @ 0x82468A10 | size: 0x10
// Gets uint32 at +164, stores to output ptr, returns 0
int ph_vt5A74_63_GetField164(void* thisPtr, uint32_t* out) {
    *out = *(uint32_t*)((char*)thisPtr + 164);
    return 0;
}

// =============================================================================
// phInstComposite vtable thunks (vt5B98) — composite physics instances
// Vtable @ 0x82005B98
// =============================================================================

// ph_vt5B98_20_8948 @ 0x82468948 | size: 0x8
// Adjusts this by -4, tail-calls atSingleton_8A48_p42
void ph_vt5B98_20_Thunk(void* thisPtr) {
    atSingleton_8A48_p42((char*)thisPtr - 4);
}

// ph_vt5B98_0_8950 @ 0x82468950 | size: 0x8
// Adjusts this by -16, tail-calls atSingleton_8A48_p42
void ph_vt5B98_0_Thunk(void* thisPtr) {
    atSingleton_8A48_p42((char*)thisPtr - 16);
}

// ph_vt5B98_37_8990 @ 0x82468990 | size: 0x8
// Adjusts this by +16, tail-calls XAudioVoice_SubmitPacket
int32_t ph_vt5B98_37_Thunk(void* thisPtr, const uint32_t* packet, uint32_t flags) {
    return XAudioVoice_SubmitPacket(SubObject(thisPtr, 16), packet, flags);
}

// ph_vt5B98_38_8998 @ 0x82468998 | size: 0x8
// Adjusts this by +16, tail-calls XAudioVoice_Flush
int32_t ph_vt5B98_38_Thunk(void* thisPtr) {
    return XAudioVoice_Flush(SubObject(thisPtr, 16));
}

// ph_vt5B98_12_8D28 @ 0x82468D28 | size: 0x8
// Adjusts this by -16, tail-calls XAudioPcmVoice_SetFormat
int32_t ph_vt5B98_12_Thunk(void* thisPtr, const uint32_t* format, uint8_t value) {
    return XAudioPcmVoice_SetFormat(SubObject(thisPtr, -16), format, value);
}

// ph_vt5B98_14_8D38 @ 0x82468D38 | size: 0x8
// Adjusts this by -16, tail-calls XAudioPcmVoice_SetVolume
int32_t ph_vt5B98_14_Thunk(void* thisPtr, float volume) {
    return XAudioPcmVoice_SetVolume(SubObject(thisPtr, -16), volume);
}

// ph_vt5B98_16_8D48 @ 0x82468D48 | size: 0x8
// Adjusts this by -16, tail-calls XAudioPcmVoice_SetPitch
int32_t ph_vt5B98_16_Thunk(void* thisPtr, float pitch) {
    return XAudioPcmVoice_SetPitch(SubObject(thisPtr, -16), pitch);
}

// ph_vt5B98_8_9088 @ 0x82469088 | size: 0x8
// Adjusts this by -16, tail-calls XAudioPcmVoice_Start
int32_t ph_vt5B98_8_Thunk(void* thisPtr) {
    return XAudioPcmVoice_Start(SubObject(thisPtr, -16));
}

// ph_vt5B98_9_9090 @ 0x82469090 | size: 0x8
// Adjusts this by -16, tail-calls XAudioPcmVoice_Stop
int32_t ph_vt5B98_9_Thunk(void* thisPtr, uint32_t flags) {
    return XAudioPcmVoice_Stop(SubObject(thisPtr, -16), flags);
}

// ph_vt5B98_43_89D0 @ 0x824689D0 | size: 0x1C
// Computes (uint16 at +104) * (uint32 at +116), stores to output, returns 0
int ph_vt5B98_43_GetTotalSize(void* thisPtr, uint32_t* out) {
    uint16_t stride = *(uint16_t*)((char*)thisPtr + 104);
    uint32_t count = *(uint32_t*)((char*)thisPtr + 116);
    *out = (uint32_t)stride * count;
    return 0;
}

// ph_vt5B98_44_89F0 @ 0x824689F0 | size: 0x20
// Reads value from *out, divides by stride at +104, stores quotient to +116
int ph_vt5B98_44_SetCountFromSize(void* thisPtr, uint32_t* inout) {
    uint32_t totalSize = *inout;
    uint16_t stride = *(uint16_t*)((char*)thisPtr + 104);
    *(uint32_t*)((char*)thisPtr + 116) = totalSize / stride;
    return 0;
}

// =============================================================================
// phInstSkel vtable thunks (vt5CD8/vt5D38/vt6E40) — skeleton physics
// Vtable @ 0x82005CD8 / 0x82005D38 / 0x82006E40
// =============================================================================

// ph_vt5CD8_11_C8A8 @ 0x8246C8A8 | size: 0x10
// Gets uint32 at +48, stores to output ptr, returns 0
int ph_vt5CD8_11_GetField48(void* thisPtr, uint32_t* out) {
    *out = *(uint32_t*)((char*)thisPtr + 48);
    return 0;
}

// ph_vt5CD8_13_C8B8 @ 0x8246C8B8 | size: 0x10
// Gets byte at +12, stores to output ptr, returns 0
int ph_vt5CD8_13_GetByte12(void* thisPtr, uint8_t* out) {
    *out = *((uint8_t*)thisPtr + 12);
    return 0;
}

// ph_vt5CD8_16_C8C8 @ 0x8246C8C8 | size: 0x1C
// Copies 8 bytes from offset +52 to output ptr, returns 0
int ph_vt5CD8_16_GetField52_64(void* thisPtr, void* out) {
    *(uint32_t*)out = *(uint32_t*)((char*)thisPtr + 52);
    *(uint32_t*)((char*)out + 4) = *(uint32_t*)((char*)thisPtr + 56);
    return 0;
}

// ph_vt5CD8_14_C8E8 @ 0x8246C8E8 | size: 0xC
// Returns 0x80004005 (E_FAIL)
uint32_t ph_vt5CD8_14_ReturnNotImpl() {
    return 0x80004005;
}

// ph_vt5CD8_0_CE30 @ 0x8246CE30 | size: 0x30
// Calls ke_C750 cleanup, returns this (destructor pattern)
void* ph_vt5CD8_0_Destructor(void* thisPtr) {
    ke_C750(thisPtr);
    return thisPtr;
}

// ph_vt5D38_12_D560 @ 0x8246D560 | size: 0x10
// Gets byte at +61, stores to output ptr, returns 0
int ph_vt5D38_12_GetByte61(void* thisPtr, uint8_t* out) {
    *out = *((uint8_t*)thisPtr + 61);
    return 0;
}

// ph_vt5D38_0_D6F0 @ 0x8246D6F0 | size: 0x30
// Calls ke_D440 cleanup, returns this (destructor pattern)
void* ph_vt5D38_0_Destructor(void* thisPtr) {
    ke_D440(thisPtr);
    return thisPtr;
}

// ph_vt6E40_0_E368 @ 0x8247E368 | size: 0x30
// Calls ph_E1E8 cleanup, returns this (destructor pattern)
void* ph_vt6E40_0_Destructor(void* thisPtr) {
    ph_E1E8(thisPtr);
    return thisPtr;
}

// ph_vt5C84_5_AAD0 @ 0x8246AAD0 | size: 0x30
// Calls ke_A428, returns this (destructor pattern)
void* ph_vt5C84_5_Destructor(void* thisPtr) {
    ke_A428(thisPtr);
    return thisPtr;
}

// ph_vt5A40_5_BC58 @ 0x8246BC58 | size: 0x18
// Returns (this + 8) or nullptr if this is null
void ph_vt5A40_5_GetEmbeddedPtr(void* thisPtr, void** out) {
    *out = thisPtr ? (char*)thisPtr + 8 : nullptr;
}

} // namespace rage
