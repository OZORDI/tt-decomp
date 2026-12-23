/**
 * rmc_type_file_parser.hpp — Reads *.type files: named sections with entities, each with a function that loads it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 *   section {
 *       entity what the function of the entity reads
 *       ...
 *   }
 */
#pragma once

#include <cstdint>

#include "rage/data/dat_callback.hpp"
#include "rage/fiAsciiTokenizer.hpp"

/** [vtable @ 0x82050078] */
class rmcTypeFileParser {
public:
    static constexpr int kMaxSections = 16;
    static constexpr int kMaxEntities = 20;
    static constexpr int kNameSize = 128;

    /** What the functions get. */
    struct Arguments {
        const char*             m_pEntity;       // +0x00
        rage::fiAsciiTokenizer* m_pTokenizer;    // +0x04  behind the name of the entity
    };

    rmcTypeFileParser();                       // @ 0x8225DD70
    virtual ~rmcTypeFileParser() {}            // [0] @ 0x823083F8

    /** The entity "all" stands for those without a function of their own. unused is always null. @ 0x8225DDE8 */
    void RegisterLoader(const char* pSection, const char* pEntity, datCallback loader, void* unused = nullptr);
    /** Forgets the functions of all sections, then the sections. Inlined in the original. */
    void Reset();
    /** Reads up to the end of the file, or, if isInBraces, up to the closing brace. Returns true. @ 0x8225DF50 */
    bool Parse(rage::fiAsciiTokenizer& tokenizer, bool isInBraces);

    bool m_bIsVerbose;    // +0x04  reports what has no function

private:
    struct Entity {
        char        m_name[kNameSize];    // +0x00
        datCallback m_loader;             // +0x80
    };
    struct Section {
        char    m_name[kNameSize];           // +0x000
        bool    m_unk80;                     // +0x080  false
        bool    m_bIsInFile;                 // +0x081  nothing reads it
        Entity  m_entities[kMaxEntities];    // +0x084
        int32_t m_entityCount;               // +0xBC4
    };

    Section* FindSection(const char* pName);

    Section m_sections[kMaxSections];    // +0x00008
    int32_t m_sectionCount;              // +0x0BC88
};
