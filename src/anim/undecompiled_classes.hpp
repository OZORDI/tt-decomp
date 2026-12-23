/**
 * undecompiled_classes.hpp - animation classes known only by their vtables
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class names and vtables come from RTTI. Nothing here has a body yet. Return types and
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

namespace pcrSwingAbortDataInner {

/** pcrSwingAbortData::xmlNodeStructApproxHitZone (vtable @ 0x8202EAC8) */
struct xmlNodeStructApproxHitZone {
    virtual void GetNames();  // [5] @ 0x820EB618 (was vfn_5)
    virtual void GetNumNames();  // [6] @ 0x8210CCA8 (was vfn_6)
};

} // namespace pcrSwingAbortDataInner

namespace pcrSwingSetInner {

/** pcrSwingSet::xmlNodeStructSpecialty (vtable @ 0x8202E978) */
struct xmlNodeStructSpecialty {
    virtual void GetNames();  // [5] @ 0x820EB200 (was vfn_5)
};

} // namespace pcrSwingSetInner

/** pcrSwingSpaceMgr (vtable @ 0x82028CCC) */
struct pcrSwingSpaceMgr {
    virtual ~pcrSwingSpaceMgr();  // [0] @ 0x820DE500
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

/** pongPlayerShaderParams (vtable @ 0x8203A8F8) */
struct pongPlayerShaderParams {
    // Not virtual; the names come from debug strings.
    void UpdateParams();
};

