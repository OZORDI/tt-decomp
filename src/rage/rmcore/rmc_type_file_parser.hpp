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

#include "rage/data/dat_base.hpp"
#include "rage/net_callback.hpp"
#include "rage/fiAsciiTokenizer.hpp"

namespace rage {

/** [vtable @ 0x82050078] */
class rmcTypeFileParser : public rage::datBase {
public:
    static constexpr int kMaxSections = 16;
    static constexpr int kMaxEntities = 20;
    static constexpr int kNameSize = 128;

    /** What the functions get. */
    struct Arguments {
        const char*             m_pEntity;       // +0x00
        rage::fiBaseTokenizer* m_pTokenizer;    // +0x04  behind the name of the entity
    };

    rmcTypeFileParser();                       // @ 0x8225DD70
    ~rmcTypeFileParser() override {}           // [0] @ 0x823083F8

    /** The entity "all" stands for those without a function of their own. unused is always null. @ 0x8225DDE8 */
    void RegisterLoader(const char* pSection, const char* pEntity, netCallback loader, void* unused = nullptr);
    /** Forgets the functions of all sections, then the sections. Inlined in the original. */
    void Reset();
    /** Reads up to the end of the file, or, if isInBraces, up to the closing brace. Returns true. @ 0x8225DF50 */
    bool Parse(rage::fiBaseTokenizer& tokenizer, bool isInBraces);

    bool m_bIsVerbose;    // +0x04  reports what has no function

private:
    struct Entity {    // the original has its constructor at 0x8225E3F0
        char        m_name[kNameSize];    // +0x00
        netCallback m_loader;             // +0x80
    };
    struct Section {
        char    m_name[kNameSize];           // +0x000
        bool    m_isPresenceIgnored;         // +0x080  always false; m_bIsInFile stays false when it is set
        bool    m_bIsInFile;                 // +0x081  nothing reads it
        Entity  m_entities[kMaxEntities];    // +0x084
        int32_t m_entityCount;               // +0xBC4
    };

    Section* FindSection(const char* pName);

    Section m_sections[kMaxSections];    // +0x00008
    int32_t m_sectionCount;              // +0x0BC88
};

}  // namespace rage

using rage::rmcTypeFileParser;

/**
 * Lets a parser call a method of an object. In the original the compiler made a function for each virtual method:
 * rmcDrawable::LoadLodGroup @ 0x8211CC48, LoadSkeleton @ 0x8211CC58, LoadShaders @ 0x8211CC68, LoadEdges @ 0x8211CC78.
 */
template <class T, void (T::*kMethod)(const rmcTypeFileParser::Arguments&)> netCallback rmcMakeLoader(T* pObject) {
    netCallback loader;
    loader.m_object = pObject;
    loader.m_function = reinterpret_cast<void*>(+[](void* pTarget, void* pArguments) {
        (static_cast<T*>(pTarget)->*kMethod)(*static_cast<rmcTypeFileParser::Arguments*>(pArguments));
    });
    loader.m_kind = netCallback::kWithEvent;
    return loader;
}
