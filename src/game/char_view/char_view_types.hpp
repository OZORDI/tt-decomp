/**
 * char_view_types.hpp — the parts of the character data the viewer reads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

struct CharacterInfo {
    uint8_t     m_unk00[0x10];
    const char* m_costumeNames[10];             // +0x10  names of its costumes; the first is also its own
    int32_t     m_costumeCount;                 // +0x38
    uint8_t     m_unk3C[0xD4];                  // +0x3C
    void*       m_pFarIdleClip;                 // +0x110  animation of the far view
    uint8_t     m_unk114[4];                    // +0x114
    void*       m_pNearIdleClip;                // +0x118  animation of the near view
};

/** Only the name of its music is read. */
struct CharacterMusicInfo {
    uint8_t     m_unk00[0x14];
    const char* m_pName;                        // +0x14
};

struct GameCharacter {
    uint8_t             m_unk00[0x2C];
    const CharacterInfo* m_pInfo;               // +0x2C
    uint8_t             m_unk30[4];             // +0x30
    const CharacterMusicInfo* m_pMusicInfo;     // +0x34
    uint8_t             m_unk38[0x14];          // +0x38
    int32_t             m_stats[4];             // +0x4C
};

/** The list of characters in the game data. */
struct GameCharacters {
    uint8_t         m_unk00[0x18];
    GameCharacter** m_ppCharacters;             // +0x18
    int32_t         m_characterCount;           // +0x1C
};

extern void* g_pCharDataMgr;                    // @ 0x8271A2E4

inline const GameCharacters* GetGameCharacters() {
    return static_cast<const GameCharacters*>(g_pCharDataMgr);
}
