/**
 * rmc_type_file_parser.cpp — Reads *.type files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/rmcore/rmc_type_file_parser.hpp"

#include "rage/grmodel/grm_internal.hpp"

#if defined(__powerpc__)
static_assert(sizeof(rmcTypeFileParser) == 0xBC8C, "size of rmcTypeFileParser");
#endif

/** rmcTypeFileParser::rmcTypeFileParser @ 0x8225DD70 | size: 0x74 */
rmcTypeFileParser::rmcTypeFileParser() : m_bIsVerbose(false), m_sectionCount(0) {
    // The original leaves the names as they are.
    for (Section& section : m_sections) {
        section.m_entityCount = 0;
    }
}

void rmcTypeFileParser::Reset() {
    for (int i = 0; i < m_sectionCount; ++i) {
        m_sections[i].m_entityCount = 0;
    }
    m_sectionCount = 0;
}

rmcTypeFileParser::Section* rmcTypeFileParser::FindSection(const char* pName) {
    for (int i = 0; i < m_sectionCount; ++i) {
        if (strcmp(m_sections[i].m_name, pName) == 0) {
            return &m_sections[i];
        }
    }
    return nullptr;
}

/** rmcTypeFileParser::RegisterLoader @ 0x8225DDE8 | size: 0x164 */
void rmcTypeFileParser::RegisterLoader(const char* pSection, const char* pEntity, datCallback loader, void*) {
    char name[kNameSize];
    phNormalizePath(name, pSection, sizeof(name));
    Section* pFound = FindSection(name);
    if (pFound == nullptr) {
        pFound = &m_sections[m_sectionCount++];
        strcpy(pFound->m_name, name);
        pFound->m_unk80 = false;
        pFound->m_bIsInFile = false;
    }
    Entity& entity = pFound->m_entities[pFound->m_entityCount++];
    phNormalizePath(entity.m_name, pEntity, sizeof(entity.m_name));
    entity.m_loader = loader;
}

/** rmcTypeFileParser::Parse @ 0x8225DF50 | size: 0x49C */
bool rmcTypeFileParser::Parse(rage::fiAsciiTokenizer& tokenizer, bool isInBraces) {
    if (m_sectionCount == 0) {
        return true;
    }
    const auto accepts = [&tokenizer](const char* pToken) {
        return fiAsciiTokenizer_CheckToken(&tokenizer, pToken, true);
    };
    const auto isNext = [&tokenizer](const char* pToken) {
        return fiAsciiTokenizer_CheckToken(&tokenizer, pToken, false);
    };
    const char* const pFile = reinterpret_cast<const char*>(static_cast<uintptr_t>(tokenizer.m_objectFlags));

    Arguments arguments = {nullptr, nullptr};
    for (int i = 0; i < m_sectionCount; ++i) {
        m_sections[i].m_bIsInFile = false;
    }

    char token[kNameSize];
    while (!(isInBraces && accepts("}")) && tokenizer.GetToken(token, sizeof(token)) != 0) {
        phNormalizePath(token, token, sizeof(token));
        Section* const pSection = FindSection(token);
        int depth = accepts("{") ? 1 : 0;

        if (pSection != nullptr) {
            pSection->m_bIsInFile = !pSection->m_unk80;
            // Without braces a section has one entity.
            bool hasEntity = false;
            while (!isNext("}") && !(depth == 0 && hasEntity) && tokenizer.GetToken(token, sizeof(token)) != 0) {
                phNormalizePath(token, token, sizeof(token));
                if (strcmp(token, "none") == 0) {
                    break;
                }
                int index = 0;
                for (; index < pSection->m_entityCount; ++index) {
                    const Entity& entity = pSection->m_entities[index];
                    if (strcmp(entity.m_name, token) == 0 || strcmp(entity.m_name, "all") == 0) {
                        arguments.m_pTokenizer = &tokenizer;
                        arguments.m_pEntity = token;
                        entity.m_loader.Invoke(&arguments);
                        break;
                    }
                }
                if (index == pSection->m_entityCount) {
                    if (m_bIsVerbose) {
                        nop_8240E6D0("No entities to handle %s in '%s.type' file", token, pFile);
                    }
                    if (accepts("{")) {
                        while (!accepts("}")) {
                            tokenizer.GetToken(token, sizeof(token));
                        }
                    }
                }
                hasEntity = true;
            }
            if (depth > 0) {
                accepts("}");
            }
            continue;
        }

        if (!accepts("none") && m_bIsVerbose) {
            nop_8240E6D0("No sections registered to handle %s in file %s", token, pFile);
        }
        while (depth != 0) {
            if (accepts("{")) {
                ++depth;
            } else if (accepts("}")) {
                --depth;
            } else if (tokenizer.GetToken(token, sizeof(token)) == 0) {
                break;
            }
        }
    }
    return true;
}
