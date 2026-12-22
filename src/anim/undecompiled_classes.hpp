/**
 * undecompiled_classes.hpp - animation classes known only by their vtables
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class names and vtables come from RTTI. Nothing here has a body yet,
 * except for pongBlendLookAtDriver::CalculateBlendFactor. Return types and
 * parameters of the methods named vfn_N are not known, slots that are not
 * listed exist too, and most data members are missing.
 */
#pragma once

#include <cstdint>

namespace pcrActivationCategory {

/** pcrActivationCategory::xmlNodeStructCategory (vtable @ 0x8202875C) */
struct xmlNodeStructCategory {
    virtual void Load(int flags);        // [1] @ 0x82227B88 (was ScalarDtor)
    virtual void Save();   // [2] @ 0x82227BA8 (was vfn_2)
    virtual void GetValueFromName();  // [3] @ 0x82227BF8 (was vfn_3)
    virtual void GetNameFromValue();  // [4] @ 0x82227CD0 (was vfn_4)
    virtual void GetNames();  // [5] @ 0x820D4F78 (was vfn_5)
    virtual void GetNumNames();  // [6] @ 0x82348870 (was vfn_6)
};

} // namespace pcrActivationCategory

/** pcrJunkSwingData (vtable @ 0x8202EAF4) */
struct pcrJunkSwingData {
    virtual void IsType();  // [20] @ 0x820EB788 (was vfn_20)
    virtual void RegisterFields();  // [21] @ 0x820EB7E0 (was vfn_21)
    virtual void GetTypeName();  // [22] @ 0x820EB778 (was vfn_22)
};

/** pcrServeBlender (vtable @ 0x82028B0C) */
struct pcrServeBlender {
    virtual ~pcrServeBlender();  // [0] @ 0x820DCC60
};

/** pcrServeData (vtable @ 0x82028B9C) */
struct pcrServeData {
    virtual ~pcrServeData();  // [0] @ 0x820DD900
    virtual void PostLoadProperties(void* serializer);  // [2] @ 0x821E9370 — forwards to xmlNodeStruct serialize (was Serialize)
    virtual bool IsType(uint32_t type) const;       // [20] @ 0x820DDA00 — compares against static type tag (was MatchesType)
    virtual void RegisterFields(void* xmlWriter);      // [21] @ 0x820DDA68 — registers XML attributes for serialization (was RegisterAttributes)
    virtual const char* GetTypeName();  // [22] @ 0x820DD9F0 — returns static type name string
};

namespace pcrServeDataInner {

/** pcrServeData::xmlNodeStructServeType (vtable @ 0x82028C00) */
struct xmlNodeStructServeType {
    virtual void GetNames();  // [5] @ 0x820DD8F0 (was vfn_5)
    virtual void GetNumNames();  // [6] @ 0x8210CC08 (was vfn_6)
};

} // namespace pcrServeDataInner

/** pcrSwingAbortData (vtable @ 0x8202EA64) */
struct pcrSwingAbortData {
    virtual ~pcrSwingAbortData();  // [0] @ 0x820EB4B0
    virtual void IsType();  // [20] @ 0x820EB520 (was vfn_20)
    virtual void RegisterFields();  // [21] @ 0x820EB568 (was vfn_21)
    virtual void GetTypeName();  // [22] @ 0x820EB510 (was vfn_22)
};

namespace pcrSwingAbortDataInner {

/** pcrSwingAbortData::xmlNodeStructApproxHitZone (vtable @ 0x8202EAC8) */
struct xmlNodeStructApproxHitZone {
    virtual void GetNames();  // [5] @ 0x820EB618 (was vfn_5)
    virtual void GetNumNames();  // [6] @ 0x8210CCA8 (was vfn_6)
};

} // namespace pcrSwingAbortDataInner

/** pcrSwingAbortSet (vtable @ 0x8202E484) */
struct pcrSwingAbortSet {
    virtual ~pcrSwingAbortSet();  // [0] @ 0x820E8F70
    virtual void PostLoadChildren();  // [3] @ 0x820E95B0 (was ResolveChildren)
    virtual void IsType();  // [20] @ 0x820E94F8 (was vfn_20)
    virtual void RegisterFields();  // [21] @ 0x820E9540 (was vfn_21)
    virtual void GetTypeName();  // [22] @ 0x820E94E8 (was vfn_22)
};

/** pcrSwingBlend (vtable @ 0x82028A84) */
struct pcrSwingBlend {
    virtual ~pcrSwingBlend();  // [0] @ 0x820DB990
    virtual void IsType();  // [20] @ 0x820DC280 (was vfn_20)
    virtual void RegisterFields();  // [21] @ 0x820DC2C8 (was vfn_21)
    virtual void GetTypeName();  // [22] @ 0x820DC270 (was vfn_22)
};

/** pcrSwingBlender (two vtables) */
struct pcrSwingBlender {
    virtual ~pcrSwingBlender();  // [0] @ 0x820DA170

    // Not virtual; the names come from debug strings.
    void UpdatePhase();
};

/** pcrSwingData (vtable @ 0x8202E9AC) */
struct pcrSwingData {
    virtual ~pcrSwingData();  // [0] @ 0x820EB718
    virtual void IsType();  // [20] @ 0x820EB448 (was vfn_20)
    virtual void RegisterFields();  // [21] @ 0x820EB490 (was vfn_21)
    virtual void GetTypeName();  // [22] @ 0x820EB438 (was vfn_22)
};

/** pcrSwingMissData (vtable @ 0x8202E3FC) */
struct pcrSwingMissData {
    virtual ~pcrSwingMissData();  // [0] @ 0x820E7CB8
    virtual void PostLoadChildren();  // [3] @ 0x820E83F8 (was vfn_3)
    virtual void IsType();  // [20] @ 0x820E8268 (was vfn_20)
    virtual void RegisterFields();  // [21] @ 0x820E82B0 (was vfn_21)
    virtual void GetTypeName();  // [22] @ 0x820E8258 (was vfn_22)
};

/** pcrSwingMissRange (vtable @ 0x8202EF54) */
struct pcrSwingMissRange {
    virtual ~pcrSwingMissRange();  // [0] @ 0x820EC2F8
};

/** pcrSwingMissRangeHeading (vtable @ 0x8202F034) */
struct pcrSwingMissRangeHeading {
    virtual void IsType();  // [20] @ 0x820EC4E0 (was vfn_20)
    virtual void RegisterFields();  // [21] @ 0x820EC528 (was vfn_21)
    virtual void GetTypeName();  // [22] @ 0x820E7CA8 (was vfn_22)
    virtual void vfn_23();  // [23] @ 0x820EC358
    virtual void vfn_24();  // [24] @ 0x820EC3B0
};

/** pcrSwingMissRangeSphere (vtable @ 0x8202EFC4) */
struct pcrSwingMissRangeSphere {
    virtual void IsType();  // [20] @ 0x820EC248 (was vfn_20)
    virtual void RegisterFields();  // [21] @ 0x820EC290 (was vfn_21)
    virtual void GetTypeName();  // [22] @ 0x820E7C98 (was vfn_22)
    virtual void vfn_23();  // [23] @ 0x820EC158
    virtual void vfn_24();  // [24] @ 0x820EC1F8
};

/** pcrSwingMissSet (vtable @ 0x8202E2CC) */
struct pcrSwingMissSet {
    virtual ~pcrSwingMissSet();  // [0] @ 0x820E79A8
    virtual void PostLoadChildren();  // [3] @ 0x820E7A78 (was vfn_3)
    virtual void IsType();  // [20] @ 0x820E7A30 (was vfn_20)
    virtual void GetTypeName();  // [22] @ 0x820E7A20 (was vfn_22)
};

/** pcrSwingSet (vtable @ 0x8202E914) */
struct pcrSwingSet {
    virtual ~pcrSwingSet();  // [0] @ 0x820EA1B8
    virtual void PostLoadChildren();  // [3] @ 0x820EA4D0 (was vfn_3)
    virtual void IsType();  // [20] @ 0x820EA248 (was vfn_20)
    virtual void RegisterFields();  // [21] @ 0x820EA290 (was vfn_21)
    virtual void GetTypeName();  // [22] @ 0x820EA238 (was vfn_22)
};

namespace pcrSwingSetInner {

/** pcrSwingSet::xmlNodeStructSpecialty (vtable @ 0x8202E978) */
struct xmlNodeStructSpecialty {
    virtual void GetNames();  // [5] @ 0x820EB200 (was vfn_5)
};

} // namespace pcrSwingSetInner

/** pcrSwingSolver (vtable @ 0x82028964) */
struct pcrSwingSolver {
    virtual ~pcrSwingSolver();  // [0] @ 0x820D7E68
};

/** pcrSwingSpace (vtable @ 0x8202E514) */
struct pcrSwingSpace {
    virtual ~pcrSwingSpace();  // [0] @ 0x820E9808
    virtual void PostLoadChildren();  // [3] @ 0x820E9D78 (was vfn_3)
    virtual void IsType();  // [20] @ 0x820E9CA0 (was vfn_20)
    virtual void RegisterFields();  // [21] @ 0x820E9CE8 (was vfn_21)
    virtual void GetTypeName();  // [22] @ 0x820E9C90 (was vfn_22)
};

/** pcrSwingSpaceMgr (vtable @ 0x82028CCC) */
struct pcrSwingSpaceMgr {
    virtual ~pcrSwingSpaceMgr();  // [0] @ 0x820DE500
};

/** pongBlendLookAtDriver (vtable @ 0x820285A4) */
struct pongBlendLookAtDriver {
    uint8_t     m_pad04[0x0C];    // +0x04
    float       m_unk10;          // +0x10  scales the result of slot 18
    uint8_t     m_pad14[0xCC];    // +0x14
    float       m_unkE0;          // +0xE0  0.5 gives a blend factor of 0

    virtual ~pongBlendLookAtDriver();  // [0] @ 0x820D0740
    virtual void ScalarDtor(int flags);  // [1] @ 0x820D0C20
    virtual void vfn_4();  // [4] @ 0x820D12B0
    virtual void vfn_5();  // [5] @ 0x820D16F8
    virtual void vfn_6();  // [6] @ 0x820D1738
    virtual void vfn_7();  // [7] @ 0x820D1750
    virtual void vfn_9();  // [9] @ 0x820D1758
    virtual void vfn_12();  // [12] @ 0x820D0C80
    virtual void GetName();  // [13] @ 0x820D0C90
    virtual void vfn_20();  // [20] @ 0x820D0CD0

    // Not virtual; the names come from debug strings.
    void UpdateBody();
    void UpdateFace();
    float CalculateBlendFactor();  // @ 0x820D0CA0 [vtable slot 18]
};

/** pongBlender (two vtables) */
struct pongBlender {
    virtual ~pongBlender();  // [0] @ 0x820CB910
};

/** pongHairData (vtable @ 0x820284F4) */
struct pongHairData {
    virtual ~pongHairData();  // [0] @ 0x820CFC08
    virtual void Save(int flags);        // [1] @ 0x82177688 (was ScalarDtor)
    virtual void Load();   // [2] @ 0x82177760 (was vfn_2)
    virtual void RegisterFields();  // [3] @ 0x820CFC68 (was vfn_3)
    virtual void GetDirectory();  // [6] @ 0x820CFBE8 (was vfn_6)
    virtual void GetFileType();  // [7] @ 0x820CFBF8 (was vfn_7)
};

/** pongLookAtController (vtable @ 0x82027AEC) */
struct pongLookAtController {
};

/** pongLookAtDriver (vtable @ 0x82028014) */
struct pongLookAtDriver {
    virtual ~pongLookAtDriver();  // [0] @ 0x820D5238
    virtual void ScalarDtor(int flags);  // [1] @ 0x820C9E88
    virtual void vfn_5();  // [5] @ 0x820C9A10
    virtual void vfn_8();  // [8] @ 0x820C9A20
    virtual void vfn_9();  // [9] @ 0x820C9A28
    virtual void vfn_10();  // [10] @ 0x820C9A38
    virtual void OnEnter();  // [11] @ 0x820C9A48
    virtual void vfn_12();  // [12] @ 0x820C9A50
    virtual void GetName();  // [13] @ 0x820C9A60
    virtual void vfn_14();  // [14] @ 0x820C9A70
    virtual void vfn_15();  // [15] @ 0x820C9A78
    virtual void vfn_16();  // [16] @ 0x820C9A90
    virtual void vfn_17();  // [17] @ 0x820C9AA0
    virtual void vfn_18();  // [18] @ 0x820C9AB0
    virtual void vfn_19();  // [19] @ 0x820C9AB8
    virtual void vfn_20();  // [20] @ 0x820C9EC0

    // Not virtual; the names come from debug strings.
    void VirtualConstructFromPtr();
};

/** pongPlayerShaderParams (vtable @ 0x8203A8F8) */
struct pongPlayerShaderParams {
    // Not virtual; the names come from debug strings.
    void UpdateParams();
};

/** pongSkelLookAtDriver (vtable @ 0x820287FC) */
struct pongSkelLookAtDriver {
    virtual void ScalarDtor(int flags);  // [1] @ 0x820D54C0
    virtual void vfn_3();  // [3] @ 0x820D5BD0
    virtual void vfn_4();  // [4] @ 0x820D5948
    virtual void vfn_5();  // [5] @ 0x820D5518
    virtual void vfn_6();  // [6] @ 0x820D55B0
    virtual void vfn_7();  // [7] @ 0x820D55C8

    // Not virtual; the names come from debug strings.
    void UpdateBody();
};
