/**
 * swf.hpp — Flash movie player: script values, script objects and movie instances
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A swfCONTEXT plays one swfFILE. The file holds the definitions of the
 * characters (swf_definitions.hpp); every character that is placed on the
 * stage gets a swfINSTANCE, and the actions of the frames run in a small
 * ActionScript interpreter (swf_interpreter.cpp).
 *
 * The class names come from the type information in the binary, SYMTAB from a
 * message. The member names are ours.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "rage/at_pool.hpp"
#include "rage/net_callback.hpp"

namespace rage {
class grcTexture;
}
using rage::grcTexture;

namespace rage {

class swfBASE;
class swfFILE;
class swfINSTANCE;
class swfOBJECT;
class swfSCRIPTOBJECT;
struct swfACTIONS;
struct swfEVENTHANDLER;
struct swfVALUE;

// ─── Script values ───────────────────────────────────────────────────────────

/** Text of 12 characters per piece, padded with whatever followed the string. */
struct swfSTRING {
    static constexpr int kPieceLength = 12;

    /** Copies a C string into pieces from the pool of the current context. @ 0x823FABC0 */
    static swfSTRING* Create(const char* text);

    /** Gives this piece and all that follow back to the pool. @ 0x823F8A38 */
    void Free();

    /** Copies the text and returns `buffer`. There is no check of its size. */
    char* CopyTo(char* buffer) const;

    /** Marks the pieces as in use, up to the first one that is marked already. */
    void Mark();

    static void* operator new(size_t size) noexcept;

    char m_text[kPieceLength] = {};     // +0x00
    swfSTRING* m_pNext = nullptr;       // +0x0C  the lowest bit is the mark
};

enum swfVALUETYPE : uint32_t {
    SWF_VALUE_STRING_PIECES = 0,    // swfSTRING, made by the scripts
    SWF_VALUE_STRING = 1,           // C string, not owned
    SWF_VALUE_BOOL = 2,
    SWF_VALUE_INT = 3,
    SWF_VALUE_FLOAT = 4,
    SWF_VALUE_OBJECT = 5,
    SWF_VALUE_NATIVE = 6,
    SWF_VALUE_UNDEFINED = 7,
};

/** Function of the player that scripts can call. */
using swfNATIVE = void (*)(swfBASE* self, int argumentCount, swfVALUE* arguments, swfVALUE* result);

struct swfVALUE {
    union {
        int32_t m_int;
        float m_float;
        bool m_bool;
        const char* m_string;
        swfSTRING* m_pieces;
        swfBASE* m_object;
        swfNATIVE m_native;
    };                              // +0x00
    swfVALUETYPE m_type;            // +0x04

    swfVALUE() : m_int(0), m_type(SWF_VALUE_UNDEFINED) {}
    explicit swfVALUE(int32_t value) : m_int(value), m_type(SWF_VALUE_INT) {}
    explicit swfVALUE(float value) : m_float(value), m_type(SWF_VALUE_FLOAT) {}
    /** The original leaves the bytes behind the bool as they were. */
    explicit swfVALUE(bool value) : m_string(nullptr), m_type(SWF_VALUE_BOOL) { m_bool = value; }
    explicit swfVALUE(const char* value) : m_string(value), m_type(SWF_VALUE_STRING) {}
    explicit swfVALUE(swfSTRING* value) : m_pieces(value), m_type(SWF_VALUE_STRING_PIECES) {}
    explicit swfVALUE(swfBASE* value) : m_object(value), m_type(SWF_VALUE_OBJECT) {}
    explicit swfVALUE(swfNATIVE value) : m_native(value), m_type(SWF_VALUE_NATIVE) {}

    bool IsString() const { return m_type <= SWF_VALUE_STRING; }

    bool ToBool() const;                // @ 0x823FA420  false for strings
    bool IsInteger() const;             // @ 0x823FA4C8  bool, int, or text without a fraction
    int ToInt() const;                  // @ 0x823FA5C8
    float ToFloat() const;              // @ 0x823FA688

    /** The text itself, or the value written to `buffer`; null for objects. @ 0x823FA768 */
    const char* ToString(char* buffer, int bufferSize) const;

    /** Converts `other` to the type of this value first. @ 0x823FA928 */
    bool Equals(const swfVALUE& other) const;

    swfBASE* ToObject() const;          // @ 0x823FABA0  null for all other types
};

// ─── Script objects ──────────────────────────────────────────────────────────

/** Named values. The names are not copied. */
class swfSYMTAB {
public:
    ~swfSYMTAB();                                               // inlined

    /** Sets a value. A few common names go to the front of the list. @ 0x823FB258 */
    void Insert(const char* name, const swfVALUE& value);
    swfVALUE* Find(const char* name) const;                     // @ 0x823FB3B8  null when absent
    void Delete(const char* name);                              // @ 0x823FB420
    bool GetByIndex(int index, char* name, swfVALUE* value) const;  // @ 0x823FB4F0
    void Mark();                                                // @ 0x823FECA8
    int GetCount() const;                                       // inlined

private:
    struct Symbol {
        Symbol(const char* name, const swfVALUE& value);

        static void* operator new(size_t size) noexcept;
        static void operator delete(void* memory);

        const char* m_name;         // +0x00
        swfVALUE m_value;           // +0x04
        Symbol* m_pNext;            // +0x0C
        uint32_t m_hash;            // +0x10  of the name in capital letters
    };

    Symbol* m_pFirst = nullptr;     // +0x00
    Symbol* m_pLast = nullptr;      // +0x04

    friend class swfCONTEXT;
};

/** Everything that a script can hold a reference to. [vtable @ 0x82074CCC] */
class swfBASE {
public:
    virtual ~swfBASE() {}                                       // [0] @ 0x823F8A98
    /** With `execute` the frames run in full, without it only their display list changes. */
    virtual void GotoFrame(uint16_t frame, bool execute) = 0;                               // [1]
    virtual void NextFrame(bool execute) = 0;                                               // [2]
    virtual void PrevFrame() = 0;                                                           // [3]
    virtual void Play() = 0;                                                                // [4]
    virtual void Stop() = 0;                                                                // [5]
    /** Marks the strings that this object holds as in use. */
    virtual void Mark() = 0;                                                                // [6]
    virtual swfINSTANCE* PlaceChild(uint16_t depth, uint16_t clipDepth, swfOBJECT* object) = 0; // [7]
    virtual int GetMemberCount() = 0;                                                       // [8]
    virtual bool GetMemberByIndex(int index, char* name, swfVALUE* value) = 0;              // [9]
    virtual bool GetMember(const swfVALUE& name, swfVALUE& value) = 0;                      // [10]
    virtual bool SetMember(const swfVALUE& name, const swfVALUE& value) = 0;                // [11]
    virtual void DeleteMember(const char* name, swfVALUE& oldValue) = 0;                    // [12]
    virtual void CallMethod(const char* name, int argumentCount, swfVALUE* arguments,
                            swfVALUE& result) = 0;                                          // [13]
    /** Runs the object as a function. `actions` holds the call, or is null. */
    virtual void Call(int /*argumentCount*/, swfVALUE* /*arguments*/, swfBASE* /*self*/,
                      swfACTIONS* /*actions*/) {}                                           // [14]
};

/** Plain object with members. [vtable @ 0x82074D14] */
class swfSCRIPTOBJECT : public swfBASE {
public:
    swfSCRIPTOBJECT() = default;
    ~swfSCRIPTOBJECT() override;                                // [0] @ 0x823F8B70 (body 0x823F8AE0)

    static void* operator new(size_t size) noexcept;
    static void operator delete(void* memory);

    void GotoFrame(uint16_t, bool) override {}
    void NextFrame(bool) override {}
    void PrevFrame() override {}
    void Play() override {}
    void Stop() override {}
    void Mark() override;                                       // [6]  @ 0x823FED10
    swfINSTANCE* PlaceChild(uint16_t, uint16_t, swfOBJECT*) override { return nullptr; }
    int GetMemberCount() override;                              // [8]  @ 0x823F8B48
    bool GetMemberByIndex(int index, char* name, swfVALUE* value) override;     // [9]  @ 0x823FC1A0
    bool GetMember(const swfVALUE& name, swfVALUE& value) override;             // [10] @ 0x823FBFC0
    bool SetMember(const swfVALUE& name, const swfVALUE& value) override;       // [11] @ 0x823FC8A8
    void DeleteMember(const char* name, swfVALUE& oldValue) override;           // [12] @ 0x823FC848
    void CallMethod(const char* name, int argumentCount, swfVALUE* arguments,
                    swfVALUE& result) override;                                 // [13] @ 0x823FEA28

    swfSYMTAB m_members;                        // +0x04
    swfSCRIPTOBJECT* m_pPrototype = nullptr;    // +0x0C
};

/** Array made by `new Array()`. [vtable @ 0x8207535C] */
class swfSCRIPTARRAY : public swfSCRIPTOBJECT {
public:
    swfSCRIPTARRAY() = default;
    ~swfSCRIPTARRAY() override;                                 // [0] @ 0x823FF218

    static void* operator new(size_t size) noexcept;
    static void operator delete(void* memory);

    bool GetMemberByIndex(int, char*, swfVALUE*) override { return false; }     // [9]
    bool GetMember(const swfVALUE& name, swfVALUE& value) override;             // [10] @ 0x823FEB48
    bool SetMember(const swfVALUE& name, const swfVALUE& value) override;       // [11] @ 0x823FEC38

    /** The function `Array` of the scripts. @ 0x823FDB08 */
    static void Construct(swfBASE* self, int argumentCount, swfVALUE* arguments, swfVALUE* result);

private:
    swfVALUE* m_pElements = nullptr;    // +0x10
    uint16_t m_count = 0;               // +0x14
    uint16_t m_capacity = 0;            // +0x16
};

// ─── Instances ───────────────────────────────────────────────────────────────

/** x' = a * x + c * y + x0,  y' = b * x + d * y + y0 */
struct swfMATRIX {
    float m_a, m_b;
    float m_c, m_d;
    float m_x, m_y;

    void SetRotation(float degrees);                                    // @ 0x823FA2A0
    void SetProduct(const swfMATRIX& first, const swfMATRIX& second);   // @ 0x823FA1E0
};

/** Colour change: factor in 1/64 and summand in units of four, for red, green, blue and alpha. */
struct swfCXFORM {
    int8_t m_multiply[4];
    int8_t m_add[4];

    void SetIdentity();

    /** The transform of a child inside its parent, with the parent's colour on top. @ 0x823FAE98 */
    void SetProduct(const swfCXFORM& local, const swfCXFORM& parent, uint32_t rgb, uint8_t alpha);

    /** The changed colour, with its alpha multiplied by `alpha` / 255. Colours are ARGB. */
    uint32_t Apply(uint32_t color, uint8_t alpha) const;
};

/** How an instance is drawn. */
struct swfDRAWSTATE {
    swfDRAWSTATE();                         // @ 0x823FA320
    ~swfDRAWSTATE();                        // inlined

    /** Splits the matrix of a PlaceObject tag into rotation, scale and the rest. @ 0x82407C60 */
    void SetPlacement(const swfMATRIX& matrix);
    void UpdateMatrix();                    // @ 0x823FB018

    bool IsHidden() const { return m_worldColor.m_multiply[3] == 0; }

    uint32_t GetRgb() const {
        return static_cast<uint32_t>(m_color[0] << 16 | m_color[1] << 8 | m_color[2]);
    }

    swfMATRIX m_localMatrix;                // +0x00  from the parts below
    swfMATRIX m_worldMatrix;                // +0x18
    swfCXFORM m_localColor;                 // +0x30
    swfCXFORM m_worldColor;                 // +0x38
    swfSTRING* m_pText = nullptr;           // +0x40  replaces the text of a text field
    uint8_t m_color[4];                     // +0x44  text colour and alpha
    float m_placedRotation = 0.0f;          // +0x48  degrees
    float m_rotation = 0.0f;                // +0x4C  replaces m_placedRotation unless 0
    float m_placedX = 0.0f;                 // +0x50
    float m_placedY = 0.0f;                 // +0x54
    float m_placedScaleX = 100.0f;          // +0x58
    float m_placedScaleY = 100.0f;          // +0x5C
    float m_scaleX = 100.0f;                // +0x60  these two replace the placed scale
    float m_scaleY = 100.0f;                // +0x64  unless both are 100
    float m_x = 0.0f;                       // +0x68  added to the placed position
    float m_y = 0.0f;                       // +0x6C
    swfMATRIX m_shear;                      // +0x70
    grcTexture* m_pTexture = nullptr;       // +0x88  set by `__texturename`
    bool m_bTextureSet = false;             // +0x8C  shapes keep the current texture
    bool m_bMatrixChanged = false;          // +0x8D  not initialised in the original
    int32_t m_drawCallback = -1;            // +0x90  set by `__drawcallback`, handed to the game
    bool m_bSeamFix = false;                // +0x94
};

/** A character on the stage. [vtable @ 0x820750A4] */
class swfINSTANCE : public swfBASE {
public:
    static constexpr uint32_t kEventLoad = 1;
    static constexpr uint32_t kEventEnterFrame = 2;

    swfINSTANCE();                                              // @ 0x823FB570
    ~swfINSTANCE() override;                                    // [0] @ 0x823FB600 (body 0x823FB670)

    static void* operator new(size_t size) noexcept;
    static void operator delete(void* memory);

    void GotoFrame(uint16_t frame, bool execute) override;  // [1]  @ 0x823FB7A8
    void NextFrame(bool execute) override;                  // [2]  @ 0x823FB8A0
    void PrevFrame() override;                                  // [3]  @ 0x823FB920
    void Play() override;                                       // [4]  @ 0x823FB760
    void Stop() override;                                       // [5]  @ 0x823FB150
    void Mark() override;                                       // [6]  @ 0x823FED18
    swfINSTANCE* PlaceChild(uint16_t depth, uint16_t clipDepth, swfOBJECT* object) override;    // [7] @ 0x823FC908
    int GetMemberCount() override;                              // [8]  @ 0x823FB160
    bool GetMemberByIndex(int index, char* name, swfVALUE* value) override;     // [9]  @ 0x823FBF98
    bool GetMember(const swfVALUE& name, swfVALUE& value) override;             // [10] @ 0x823FB970
    bool SetMember(const swfVALUE& name, const swfVALUE& value) override;       // [11] @ 0x823FC1A8
    void DeleteMember(const char* name, swfVALUE& oldValue) override;           // [12] @ 0x823FC798
    void CallMethod(const char* name, int argumentCount, swfVALUE* arguments,
                    swfVALUE& result) override;                                 // [13] @ 0x823FE500

    void Update();                                              // @ 0x823FD078
    void Draw(const swfDRAWSTATE& parent);                      // @ 0x823FD450

    void SetObject(swfOBJECT* object);                          // inlined
    swfINSTANCE* FindChild(uint16_t depth) const;               // inlined
    /** The link that points to the child at `depth`, or to the place for it. */
    swfINSTANCE** FindChildLink(uint16_t depth);                // inlined
    /** Depth plus the depths of all parents. */
    uint16_t GetTotalDepth() const;                             // inlined

    void SetEventHandlers(uint32_t eventFlags, swfEVENTHANDLER* handlers, int count);       // @ 0x823FD320
    /** Runs the handlers for any of the events. */
    void FireEvent(uint32_t events, const char* name);          // @ 0x823FD3E8  the name is not used

    void DeleteEvents();                                        // inlined

    float GetWidth(float* left);                                // @ 0x823FEF98
    float GetHeight(float* top);                                // @ 0x823FF0D8

    swfINSTANCE* AttachMovie(const char* exportName, const char* instanceName, int depth,
                             swfBASE* members);                 // @ 0x823FEDE8

    /** Calls a global function, or else a method of `MovieClip`. @ 0x823FE8D0 */
    void CallGlobalMethod(const char* name, int argumentCount, swfVALUE* arguments, swfVALUE& result);

    /** Appends this instance and its children to the list of possible focuses. @ 0x823FCA50 */
    void CollectFocusCandidates();

    /** Moves the focus with the direction keys, or searches one when there is none. @ 0x823FCB68 */
    void UpdateFocus();

    swfOBJECT* m_pObject = nullptr;             // +0x04
    swfDRAWSTATE m_drawState;                   // +0x08
    swfSCRIPTOBJECT* m_pMembers = nullptr;      // +0xA0  created by the first unknown member
    uint16_t m_frame = 0;                       // +0xA4
    uint16_t m_depth = 0;                       // +0xA6
    uint16_t m_clipDepth = 0;                   // +0xA8  0: not a mask
    bool m_bPlaying = true;                     // +0xAA
    bool m_bPlayRequested = false;              // +0xAB
    bool m_bStopRequested = false;              // +0xAC
    bool m_bCanFocus = false;                   // +0xAD  drawn at rest in the last frame
    bool m_bInitialized = false;                // +0xAE  DoInitAction has run
    bool m_bVisible = false;                    // +0xAF
    swfINSTANCE* m_pParent = nullptr;           // +0xB0
    swfINSTANCE* m_pFirstChild = nullptr;       // +0xB4  sorted by depth
    swfINSTANCE* m_pNextSibling = nullptr;      // +0xB8
    const char* m_name = nullptr;               // +0xBC
    uint8_t m_reservedAfterName = 0;            // +0xC0  purpose unknown, only cleared
    uint32_t m_eventFlags = 0;                  // +0xC4  of all handlers, from the PlaceObject tag; not read
    struct EventNode;
    EventNode* m_pEvents = nullptr;             // +0xC8
    swfBASE* m_pOnEnterFrame = nullptr;         // +0xCC
    swfBASE* m_pOnRelease = nullptr;            // +0xD0
};

/** Entry in the list of event handlers of an instance. */
struct swfINSTANCE::EventNode {
    static void* operator new(size_t size) noexcept;
    static void operator delete(void* memory);

    swfEVENTHANDLER* m_pHandler;    // +0x00
    EventNode* m_pNext;             // +0x04
};

// ─── Context ─────────────────────────────────────────────────────────────────

/** A running movie. The game exchanges data with it through global variables. [vtable @ 0x82074D58] */
class swfCONTEXT {
public:
    swfCONTEXT(swfFILE* file, uint16_t instanceCount, uint16_t eventCount, uint16_t symbolCount,
               uint16_t objectCount, int32_t stringBytes);      // @ 0x823F8D08
    virtual ~swfCONTEXT();                                      // [0] @ 0x823F8FF0 (body 0x823F9B80)

    /** Runs the frames that are due. With `onlyOne` the rest of the time is dropped. */
    virtual void Advance(float seconds, bool onlyOne, bool updateInput);    // [1] @ 0x823F90C8
    virtual void Draw();                                                    // [2] @ 0x823F9238

    /** Throws the instances and variables away and starts again. @ 0x823F9868 */
    void Restart();

    swfVALUE* FindVariable(const char* name);                   // @ 0x823F9280  null when absent
    swfVALUE* FindOrAddVariable(const char* name);              // @ 0x823F9318  new ones are the int 0
    bool ReadInt(const char* name, int32_t* value);             // @ 0x823F9808  false when absent
    bool GetArrayElement(const char* name, int index, swfVALUE& value);         // @ 0x823F93D0
    bool SetArrayElement(const char* name, int index, const swfVALUE& value);   // @ 0x823F94B8
    bool SetArrayElement(const char* name, int row, int column, const swfVALUE& value);     // @ 0x823F96D0
    /** The original function is a copy for "LIST_CONTROLLER", 0, 2, the only use. @ 0x823F9600 */
    bool GetArrayElement(const char* name, int row, int column, swfVALUE& value);

    void SetInt(const char* name, int32_t value) {
        if (swfVALUE* const variable = FindOrAddVariable(name)) {
            variable->m_int = value;
            variable->m_type = SWF_VALUE_INT;
        }
    }

    /** The movie keeps the pointer, so the text must outlive the screen. */
    void SetString(const char* name, const char* text) {
        if (swfVALUE* const variable = FindOrAddVariable(name)) {
            variable->m_string = text;
            variable->m_type = SWF_VALUE_STRING;
        }
    }

    /** Makes the pools, and with `withVariables` the scopes, of this context the current ones. @ 0x823F9040 */
    void Bind(bool withVariables);
    void Unbind();                                              // inlined

    netCallback m_drawCallback;         // +0x04  called for instances with a `__drawcallback`
    float m_time;                       // +0x14  time since the last frame
    swfFILE* m_pFile;                   // +0x18
    swfINSTANCE* m_pRoot;               // +0x1C
    swfINSTANCE* m_pFocus;              // +0x20
    atPoolBase m_instancePool;          // +0x24
    atPoolBase m_eventPool;             // +0x38
    atPoolBase m_symbolPool;            // +0x4C
    atPoolBase m_objectPool;            // +0x60
    atPoolBase m_arrayPool;             // +0x74
    atPoolBase m_stringPool;            // +0x88
    swfSYMTAB* m_pBuiltins;             // +0x9C  classes and functions of the player
    swfSCRIPTOBJECT* m_pGlobal;         // +0xA0  `_global`: the variables of the movie
    swfSCRIPTOBJECT* m_pStage;          // +0xA4  `Stage`
    bool m_bAdvancing;                  // +0xA8  stays bound

private:
    void CreateScopes();                // inlined
};

}  // namespace rage

/** Takes the texts that a movie sends with fscommand. */
using swfCOMMANDHANDLER = void (*)(const char* command, rage::swfVALUE* arguments);
extern swfCOMMANDHANDLER g_flashCommandHandler;  // @ 0x826066D4
