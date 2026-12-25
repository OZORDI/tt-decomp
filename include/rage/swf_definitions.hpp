/**
 * swf_definitions.hpp — contents of a Flash file: characters and display list commands
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The files are resources: images of these objects. The constructors that
 * take a datResourceMap turn such an image into live objects.
 *
 * Lengths are twips (1/20 pixel) unless noted otherwise. The class names come
 * from the type information in the binary, the member names are ours.
 */
#pragma once

#include <cstdint>

#include "rage/resource_map.hpp"
#include "rage/swf.hpp"

namespace rage {

struct swfRECT {
    int32_t m_left, m_top, m_right, m_bottom;
};

/** Reference counted bytecode. */
struct swfACTIONS {
    const uint8_t* GetCode() const { return m_code; }

    /** Runs the code from the start to its end marker. */
    void Run(swfBASE* scope);

    void Release();                             // inlined

    /** Calls a member of `scope`, or else a function of the movie. @ 0x82403090 */
    void CallFunction(const char* name, int argumentCount, swfVALUE* arguments, swfVALUE& result,
                      swfBASE* scope);

    uint16_t m_referenceCount;                  // +0x00
    uint8_t m_code[2];                          // +0x02
};

/** Actions of a sprite for some events. */
struct swfEVENTHANDLER {
    ~swfEVENTHANDLER() { m_pActions->Release(); }

    uint32_t m_events;                          // +0x00  swfINSTANCE::kEvent...
    swfACTIONS* m_pActions;                     // +0x04
    uint32_t m_reservedAfterActions;            // +0x08  purpose unknown
};

// ─── Commands ────────────────────────────────────────────────────────────────

/** Tag of a frame. [vtable @ 0x820755FC] */
class swfCMD {
public:
    enum Type : uint8_t {
        kPlaceObject2 = 0,
        kPlaceObject2ClipEvent = 1,
        kRemoveObject2 = 2,
        kDoAction = 3,
        kDoInitAction = 4,
    };

    virtual ~swfCMD() {}                                            // [0] @ 0x82407E90
    virtual void Execute(swfINSTANCE* instance) = 0;                // [1]
    /** For frames that are passed on the way to another one. */
    virtual void ExecuteSkipped(swfINSTANCE*) {}                    // [2]
    /** For the current frame of an instance that is stopped. */
    virtual void ExecuteStopped(swfINSTANCE*) {}                    // [3]
    virtual const char* GetInstanceName() { return nullptr; }       // [4]
    virtual int GetDepth() { return 0; }                            // [5]

    static void Fixup(const datResourceMap& map, swfCMD* image);    // inlined, see swf_file.cpp

    uint8_t m_type;                             // +0x04
    uint8_t m_flags;                            // +0x05
    uint16_t m_removeDepth;                     // +0x06  swfCMD_RemoveObject2 only
    uint32_t m_reservedAfterRemoveDepth;        // +0x08  purpose unknown
    swfCMD* m_pNext;                            // +0x0C

protected:
    swfCMD() {}                                 // leaves the fields of the image alone
};

/** [vtable @ 0x8207561C] */
class swfCMD_DoAction : public swfCMD {
public:
    explicit swfCMD_DoAction(const datResourceMap& map);            // inlined
    ~swfCMD_DoAction() override;                                    // [0] @ 0x82407ED8
    void Execute(swfINSTANCE* instance) override;                   // [1] @ 0x82408538

    swfACTIONS* m_pActions;                     // +0x10
};

/** Runs once for every instance. [vtable @ 0x8207563C] */
class swfCMD_DoInitAction : public swfCMD {
public:
    explicit swfCMD_DoInitAction(const datResourceMap& map);        // inlined
    ~swfCMD_DoInitAction() override;                                // [0] @ 0x82407F60
    void Execute(swfINSTANCE* instance) override;                   // [1] @ 0x82408550
    void ExecuteSkipped(swfINSTANCE* instance) override;            // [2] @ 0x821EFC00
    void ExecuteStopped(swfINSTANCE* instance) override { Execute(instance); }  // [3]

    swfACTIONS* m_pActions;                     // +0x10
};

/** Adds an object to the display list, or changes the one at the depth. [vtable @ 0x8207565C] */
class swfCMD_PlaceObject2 : public swfCMD {
public:
    static constexpr uint8_t kHasScale = 1;
    static constexpr uint8_t kHasShear = 2;
    static constexpr uint16_t kNoObject = 0xFFFF;

    explicit swfCMD_PlaceObject2(const datResourceMap& map);        // @ 0x824086E0
    ~swfCMD_PlaceObject2() override;                                // [0] @ 0x82407FF0
    void Execute(swfINSTANCE* instance) override;                   // [1] @ 0x824081B0
    void ExecuteSkipped(swfINSTANCE* instance) override { Execute(instance); }  // [2]
    void ExecuteStopped(swfINSTANCE* instance) override { Execute(instance); }  // [3]
    int GetDepth() override;                                        // [5] @ 0x82407FE8

    uint16_t m_depth;                           // +0x10
    uint16_t m_clipDepth;                       // +0x12
    uint16_t m_objectId;                        // +0x14  index in the file, kNoObject: only change
    int16_t* m_pMatrix;                         // +0x18  scale and shear in 1/256 if present, then the position
    swfCXFORM* m_pColor;                        // +0x1C
};

/** PlaceObject2 of a sprite with a name or event handlers. [vtable @ 0x8207567C] */
class swfCMD_PlaceObject2ClipEvent : public swfCMD_PlaceObject2 {
public:
    explicit swfCMD_PlaceObject2ClipEvent(const datResourceMap& map);   // @ 0x82408758
    ~swfCMD_PlaceObject2ClipEvent() override;                       // [0] @ 0x82408160 (body 0x82408068)
    void Execute(swfINSTANCE* instance) override;                   // [1] @ 0x824083D8
    void ExecuteStopped(swfINSTANCE* instance) override;            // [3] @ 0x824084B0
    const char* GetInstanceName() override { return m_name; }       // [4]

    uint32_t m_eventFlags;                      // +0x20
    int32_t m_handlerCount;                     // +0x24
    swfEVENTHANDLER* m_pHandlers;               // +0x28
    char* m_name;                               // +0x2C
};

/** [vtable @ 0x8207569C] */
class swfCMD_RemoveObject2 : public swfCMD {
public:
    explicit swfCMD_RemoveObject2(const datResourceMap&) {}
    void Execute(swfINSTANCE* instance) override;                   // [1] @ 0x824085A8
    void ExecuteSkipped(swfINSTANCE* instance) override { Execute(instance); }  // [2]
};

// ─── Characters ──────────────────────────────────────────────────────────────

/** Looks of a button. */
enum swfBUTTONSTATE : int {
    SWF_BUTTON_UP = 1,
    SWF_BUTTON_OVER = 2,        // has the focus
    SWF_BUTTON_DOWN = 3,
};

/** Character that instances refer to. [vtable @ 0x820753A0] */
class swfOBJECT {
public:
    enum Type : uint8_t {
        kFile = 0,
        kShape = 1,
        kSprite = 2,
        kButton = 3,
        kBitmap = 4,
        kFont = 5,
        kText = 6,
        kEditText = 7,
    };

    virtual ~swfOBJECT() {}                                         // [0] @ 0x82403518
    virtual void Draw(const swfDRAWSTATE&, swfBUTTONSTATE) {}       // [1]
    /** Runs the current frame of a sprite, or the keys of a button. */
    virtual void Execute(swfINSTANCE*) {}                           // [2]
    virtual void ChangeButtonState(swfINSTANCE*, swfBUTTONSTATE /*from*/, swfBUTTONSTATE /*to*/) {} // [3]
    virtual bool GetMember(const char*, swfVALUE&) { return false; }        // [4]
    virtual bool SetMember(const char*, const swfVALUE&) { return false; }  // [5]
    virtual bool CanFocus() { return false; }                       // [6]
    virtual void OnReservedAfterCanFocus() {}                       // [7] no caller found, purpose unknown
    virtual void OnReservedBeforeGetBounds() {}                     // [8] no caller found, purpose unknown
    virtual const swfRECT* GetBounds() { return nullptr; }          // [9]

    /** Turns the image of any character except a file into an object. @ 0x824037F8 */
    static void Fixup(const datResourceMap& map, swfOBJECT* image);

    bool IsTimeline() const { return m_type == kSprite || m_type == kFile; }

    uint8_t m_type;                             // +0x04
    uint8_t m_paddingAfterType[3];              // +0x05  keeps the members of the subclasses out of the gap

protected:
    swfOBJECT() {}                              // leaves the fields of the image alone
};

struct swfFRAME {
    explicit swfFRAME(const datResourceMap& map);                   // @ 0x82405E90
    ~swfFRAME();                                                    // @ 0x82405E38

    uint32_t m_reservedAtStart;                 // +0x00  purpose unknown
    swfCMD* m_pCommands;                        // +0x04
};

/** Movie clip: a list of frames. [vtable @ 0x820753D0] */
class swfSPRITE : public swfOBJECT {
public:
    explicit swfSPRITE(const datResourceMap& map);                  // @ 0x82403758
    ~swfSPRITE() override;                                          // [0] @ 0x82403560 (body 0x824035B0)
    void Execute(swfINSTANCE* instance) override;                   // [2] @ 0x82403628

    uint16_t m_frameCount;                      // +0x08
    swfFRAME* m_pFrames;                        // +0x0C
    swfINSTANCE* m_pInstance;                   // +0x10  the one that ran a frame last, not read
};

/** Texture reference that the renderer converts when a file is loaded. [vtable @ 0x82075578] */
class swfBITMAP : public swfOBJECT {
public:
    explicit swfBITMAP(const datResourceMap& map);                  // inlined
    ~swfBITMAP() override;                                          // [0] @ 0x82407BE8

    grcTexture* m_pTexture;                     // +0x08
};

/** Bitmap version of a font for one size. */
struct swfFONTSHEET {
    /** Place of a character in the texture (1/256) and relative to the pen (1/1024 em). */
    struct Cell {
        float m_u, m_v;                         // +0x00
        float m_uSize, m_vSize;                 // +0x08
        float m_left, m_top;                    // +0x10
        float m_right, m_bottom;                // +0x18
    };

    explicit swfFONTSHEET(const datResourceMap& map);               // @ 0x82405C28
    ~swfFONTSHEET();                                                // @ 0x82404020

    /** Draws a character as a textured rectangle. @ 0x82403970 */
    void DrawGlyph(float x, float y, float scale, int glyph) const;

    grcTexture** m_ppTextures;                  // +0x00
    Cell* m_pCells;                             // +0x04
    int16_t m_size;                             // +0x08
    uint8_t* m_pTextureIndices;                 // +0x0C  per glyph; null: all use texture 0
    int32_t m_textureCount;                     // +0x10
};

/** [vtable @ 0x82075488] */
class swfFONT : public swfOBJECT {
public:
    static constexpr float kDefaultAdvance = 800.0f;

    struct Glyph {
        ~Glyph() { ::operator delete(m_pOutline); }

        /** Command of the pen, followed by its arguments. */
        union Word {
            int32_t m_command;
            float m_coordinate;
        };

        /** Draws the character as lines. @ 0x82403D90 */
        void Draw(float x, float y, float scale) const;

        Word* m_pOutline;                       // +0x00  ends with command 0
        uint32_t m_reservedAfterOutline;        // +0x04  purpose unknown
    };

    explicit swfFONT(const datResourceMap& map);                    // @ 0x82405D28
    ~swfFONT() override;                                            // [0] @ 0x82404208 (body 0x82404100)

    /** Index of the character, 0 when the font does not have it. */
    int FindGlyph(uint16_t character) const;                        // inlined
    float GetAdvance(int glyph) const;                              // inlined
    const swfFONTSHEET* FindSheet(int size) const;                  // inlined

    /**
     * Measures as much of the text as fits into a line. Lines break after spaces.
     * `endsParagraph` is false when the line is broken because of its width.
     * @ 0x824049A0
     */
    static float MeasureLine(const char* text, const swfFONT& font, float maxWidth,
                             bool* endsParagraph, int* length);

    int16_t m_glyphCount;                       // +0x08
    Glyph* m_pGlyphs;                           // +0x0C
    uint16_t* m_pCharacters;                    // +0x10  UTF-16
    float* m_pAdvances;                         // +0x14  may be null
    uint8_t m_asciiGlyphs[128];                 // +0x18  glyphs of the characters below 128
    int16_t m_sheetCount;                       // +0x98
    int16_t m_ascent;                           // +0x9A
    int16_t m_descent;                          // +0x9C
    swfFONTSHEET* m_pSheets[8];                 // +0xA0
    char m_name[1];                             // +0xC0  as long as the name is, the object goes on
};

/** Text that never changes. [vtable @ 0x820754B8] */
class swfTEXT : public swfOBJECT {
public:
    explicit swfTEXT(const datResourceMap& map);                    // inlined
    ~swfTEXT() override;                                            // [0] @ 0x82404258
    void Draw(const swfDRAWSTATE& state, swfBUTTONSTATE) override;  // [1] @ 0x82404340

    swfMATRIX m_matrix;                         // +0x08
    int16_t* m_pRecords;                        // +0x20
};

/** Text field. Shows a variable of the movie if there is one with the name. [vtable @ 0x820754E8] */
class swfEDITTEXT : public swfOBJECT {
public:
    enum Alignment : int {
        kLeft = 0,
        kRight = 1,
        kCenter = 2,
        kJustify = 3,
    };

    explicit swfEDITTEXT(const datResourceMap& map);                // inlined
    ~swfEDITTEXT() override;                                        // [0] @ 0x824042C8
    void Draw(const swfDRAWSTATE& state, swfBUTTONSTATE) override;  // [1] @ 0x82404BD8
    bool GetMember(const char* name, swfVALUE& value) override;     // [4] @ 0x82405A38
    bool SetMember(const char* name, const swfVALUE& value) override;       // [5] @ 0x82405B10

    void DrawText(const char* text, const swfFONT* font, int size, uint32_t color, int alignment,
                  const swfDRAWSTATE& state);                       // @ 0x82404CF8
    void DrawHtml(const swfDRAWSTATE& state);                       // @ 0x82405260

    char* m_text;                               // +0x08
    char* m_variableName;                       // +0x0C
    uint16_t m_textLength;                      // +0x10  0: m_text is a constant
    int16_t m_leading;                          // +0x12
    uint32_t m_reservedAfterLeading;            // +0x14  purpose unknown
    uint16_t m_fontId;                          // +0x18
    uint16_t m_fontSize;                        // +0x1A
    float m_width;                              // +0x1C  1/1024 of the font size
    float m_height;                             // +0x20
    uint32_t m_reservedAfterHeight[2];          // +0x24  purpose unknown
    bool m_bHtml;                               // +0x2C
    uint8_t m_alignment;                        // +0x2D
};

struct swfGRADIENT {
    ~swfGRADIENT() {
        ::operator delete(m_pRatios);
        ::operator delete(m_pColors);
    }

    /** Colour at a point of the shape. @ 0x824060B8 */
    uint32_t GetColor(float x, float y) const;

    swfMATRIX m_matrix;                         // +0x00
    uint8_t m_count;                            // +0x18
    bool m_bRadial;                             // +0x19
    uint8_t* m_pRatios;                         // +0x1C
    uint32_t* m_pColors;                        // +0x20
};

struct swfFILLSTYLE {
    /** White. */
    swfFILLSTYLE()
        : m_type(0), m_color(0xFFFFFFFF), m_textureMatrix{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f},
          m_pBitmap(nullptr), m_pGradient(nullptr) {}
    explicit swfFILLSTYLE(const datResourceMap& map);               // @ 0x82407298

    uint8_t m_type;                             // +0x00
    uint32_t m_color;                           // +0x04
    swfMATRIX m_textureMatrix;                  // +0x08
    swfBITMAP* m_pBitmap;                       // +0x20  null: only the color
    swfGRADIENT* m_pGradient;                   // +0x24
};

struct swfLINESTYLE {
    uint16_t m_width;                           // +0x00
    uint32_t m_color;                           // +0x04

    /** Selects the colour, and no texture. @ 0x82406290 */
    void Bind(const swfDRAWSTATE& state) const;
};

/** Vector graphic, cut into triangles by the tools. [vtable @ 0x82075518] */
class swfSHAPE : public swfOBJECT {
public:
    /** Command, count or coordinate. */
    union Word {
        uint32_t m_command;
        int32_t m_integer;
        float m_coordinate;
    };

    explicit swfSHAPE(const datResourceMap& map);                   // @ 0x82407378
    ~swfSHAPE() override;                                           // [0] @ 0x824065D0 (body 0x82406488)
    void Draw(const swfDRAWSTATE& state, swfBUTTONSTATE) override;  // [1] @ 0x82406C58
    const swfRECT* GetBounds() override;                            // [9] @ 0x82406008

    swfFILLSTYLE* m_pFills;                     // +0x08
    swfLINESTYLE* m_pLines;                     // +0x0C
    Word* m_pCommands;                          // +0x10  ends with command 0
    uint16_t m_fillCount;                       // +0x14
    swfRECT m_bounds;                           // +0x18

private:
    /** Draws a triangle list and returns its size in words. @ 0x82406920 */
    int DrawTriangles(const Word* list, const swfDRAWSTATE& state, const swfFILLSTYLE& fill);
};

/** [vtable @ 0x82075548] */
class swfBUTTON : public swfOBJECT {
public:
    /** Part of the looks of a button. */
    struct Record {
        uint8_t m_states;                       // +0x00  1 up, 2 over, 4 down
        swfMATRIX m_matrix;                     // +0x04
        swfCXFORM m_color;                      // +0x1C
        swfOBJECT* m_pObject;                   // +0x24
    };

    struct Action {
        static constexpr uint16_t kIdleToOver = 1;
        static constexpr uint16_t kOverToIdle = 2;
        static constexpr uint16_t kOverToDown = 4;
        static constexpr uint16_t kDownToOver = 8;

        ~Action() { m_pActions->Release(); }
        int GetKey() const { return m_conditions >> 9; }

        uint16_t m_conditions;                  // +0x00
        swfACTIONS* m_pActions;                 // +0x04
    };

    explicit swfBUTTON(const datResourceMap& map);                  // @ 0x82407AA0
    ~swfBUTTON() override;                                          // [0] @ 0x824075A8 (body 0x824074D0)
    void Draw(const swfDRAWSTATE& state, swfBUTTONSTATE) override;  // [1] @ 0x824077D0
    void Execute(swfINSTANCE* instance) override;                   // [2] @ 0x824076C8
    void ChangeButtonState(swfINSTANCE* instance, swfBUTTONSTATE from, swfBUTTONSTATE to) override; // [3] @ 0x824075F8
    bool CanFocus() override;                                       // [6] @ 0x82407480
    const swfRECT* GetBounds() override;                            // [9] @ 0x824079B8

    uint8_t m_reservedBeforeRecordCount;        // +0x08  purpose unknown
    uint8_t m_recordCount;                      // +0x09
    uint8_t m_actionCount;                      // +0x0A
    Record* m_pRecords;                         // +0x0C
    Action* m_pActions;                         // +0x10
    swfRECT m_bounds;                           // +0x14
};

/** Names of the exported characters. */
struct swfEXPORTMAP {
    struct Entry {
        const char* m_name;                     // +0x00
        uint16_t m_objectId;                    // +0x04
        Entry* m_pNext;                         // +0x08
    };

    explicit swfEXPORTMAP(const datResourceMap& map);               // @ 0x823FA0B0
    ~swfEXPORTMAP();                                                // inlined, 0x8234C0E0

    /** Index of the character with a name; 0 when there is none. */
    uint16_t Find(const char* name) const;

    Entry** m_ppBuckets;                        // +0x00
    uint16_t m_bucketCount;                     // +0x04
    uint16_t m_entryCount;                      // +0x06
};

/** Whole movie, which is also the sprite of the root instance. [vtable @ 0x82074D6C] */
class swfFILE : public swfSPRITE {
public:
    explicit swfFILE(const datResourceMap& map);                    // @ 0x823F9EA0
    ~swfFILE() override;                                            // [0] @ 0x823F8BE0

    /** Width of the first paragraph on one line; 0 when the font is missing. */
    virtual float MeasureText(const char* fontName, float size, const char* text);  // [10] @ 0x823F9DC8

    /** Draws the movie into the current viewport. @ 0x823F9CA8 */
    void Draw(swfINSTANCE* root, swfINSTANCE* focus);

    swfOBJECT** m_ppObjects;                    // +0x14  entry 0 is not used for a character
    float m_reservedBeforeWidth[2];             // +0x18  purpose unknown
    float m_width;                              // +0x20  pixels
    float m_reservedAfterWidth;                 // +0x24  purpose unknown
    float m_height;                             // +0x28  pixels
    uint16_t m_frameRateFixed;                  // +0x2C  frames per second, 8.8 fixed point
    uint16_t m_objectCount;                     // +0x2E
    uint32_t m_reservedAfterObjectCount;        // +0x30  purpose unknown
    swfEXPORTMAP m_exports;                     // +0x34
};

}  // namespace rage
