/**
 * portraits.hpp — pictures of the characters and the level for the loading screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Neither the class nor its functions have names in the image.
 */
#pragma once

#include <cstdint>

#include "graphics/grc_texture.hpp"

struct pgStreamerRequest;

/** A whole file that is being read into memory. The same as in pgStreamer.hpp of the streaming code. */
struct pgFileLoad {
    int32_t m_file;                         // +0x00
    const pgStreamerRequest* m_request;     // +0x04
    void* m_buffer;                         // +0x08
    uint32_t m_size;                        // +0x0C
    void* m_doneSemaphore;                  // +0x10
};

/** The picture for each shape of the display. */
struct PortraitTextures {
    enum { NORMAL = 0, WIDE = 1, COUNT = 2 };

    ~PortraitTextures() { Release(); }
    void Release();                         // @ 0x82316BF8

    grcTexture* m_pTextures[COUNT];         // +0x00
};

/** Contents of a portrait file. */
struct PortraitResource {
    void Release();                         // @ 0x82316C70

    PortraitTextures* m_pPortraits[1];      // +0x00  the movie gives an index, but only the first is used
};

/** One portrait for each player and one for the level, object at *0x8271A7D8, 0x78 bytes. */
class PortraitManager {
public:
    enum { SLOT_LEVEL = 2, SLOT_COUNT = 3 };

    /** Loads each portrait once, to test the files. @ 0x822FB470 */
    void LoadAll();
    /** Loads what the coming match needs. @ 0x822FB560 */
    void LoadForMatch();
    /** Gets the memory that the files are read to. */
    void CreateBuffers();
    void Free();
    /** Null unless the portrait is loaded. @ 0x822FB858 */
    grcTexture* GetTexture(int slot, int index) const;

private:
    struct Slot {
        PortraitResource* m_pResource = nullptr;    // +0x00
        void* m_pBuffer = nullptr;                  // +0x04  where the file is read to; null = new memory
        pgFileLoad m_load = {};                     // +0x08
        bool m_bLoaded = false;                     // +0x1C
        int32_t m_id = -1;                          // +0x20  character or level
        int32_t m_variation = -1;                   // +0x24  outfit of the character
    };

    void Load(int slot, int id, int variation);     // @ 0x822FB5E0
    void StartLoad(int slot, int id, int variation);    // @ 0x822FB6B0
    void FinishLoad(int slot);                      // @ 0x822FB7B8
    const char* GetName(int slot, int id, int variation) const;     // @ 0x822FB8D8

    Slot m_slots[SLOT_COUNT];                       // +0x00
};

extern PortraitManager* g_pPortraits;               // @ 0x8271A7D8
