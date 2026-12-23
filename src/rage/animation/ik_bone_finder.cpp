/**
 * ik_bone_finder.cpp - finds the bones of a body part by name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ik_parts.hpp"

#include <cctype>
#include <cstdlib>
#include <cstring>

extern "C" void rage_free(void* memory);                                      // @ 0x820C00C0
extern "C" int  fiAsciiTokenizer_0030_g(char* text, const char* format, ...);  // sprintf @ 0x82430030
extern "C" int  _stricmp(const char* a, const char* b);                       // @ 0x82433A40

namespace rage {

namespace {

const int kMaxNameLength = 128;  // inferred from the size of the stack frame

/** What the name of a query asks for. */
struct NameQuery {
    char m_name[kMaxNameLength];
    bool m_isBoneIndex;  // "#n"
    bool m_isLast;       // "name+"
};

/**
 * FormatName @ 0x82137310 | size: 0x25C
 *
 * Returns false if the pattern has no place for the number, or if it needs a
 * side and there is none.
 */
bool FormatName(char* out, const char* pattern, const char* name, int number, char side) {
    bool escaped = false;
    bool usesNumber = false;
    char c;
    do {
        c = *pattern++;
        if (!escaped) {
            if (c == '%') {
                escaped = true;
            } else {
                *out++ = c;
            }
            continue;
        }
        escaped = false;
        switch (c) {
            case 's':
                out += fiAsciiTokenizer_0030_g(out, "%s", name);
                break;
            case 'd':
                out += fiAsciiTokenizer_0030_g(out, "%d", number);
                usesNumber = true;
                break;
            case 'D':
                out += fiAsciiTokenizer_0030_g(out, "%02d", number);
                usesNumber = true;
                break;
            case 'l':
                if (side == 0) {
                    return false;
                }
                *out++ = side;
                break;
            case 'L':
                if (side == 0) {
                    return false;
                }
                out += fiAsciiTokenizer_0030_g(out, "%s", tolower(side) == 'l' ? "left" : "right");
                break;
            default:
                *out++ = c;
                break;
        }
    } while (c != 0);
    return number == 0 || usesNumber;
}

}  // namespace

/**
 * %s stands for the name, %d and %D for the number with one and two digits,
 * %l for the letter of the side and %L for "left" or "right".
 */
const char* const crIKBodyBoneFinderByName::kPatterns[kPatternCount] = {
    "%s",     "%s%D",   "%s%d",    "%s_%l",     "%s%D_%l",    "%s%d_%l",      "%s%L",
    "%s%d%L", "%s%d%L", "char_%s", "char_%s%d", "char_%l_%s", "char_%l_%s%d",
};

/** crIKBodyBoneFinderByName::crIKBodyBoneFinderByName @ 0x82137200 | size: 0x10C */
crIKBodyBoneFinderByName::crIKBodyBoneFinderByName(const char* const* names, int nameCount,
                                                   const char* const* /*patterns*/, int /*patternCount*/) {
    m_names.m_names = nameCount != 0 ? new const char*[nameCount] : nullptr;
    m_names.m_capacity = static_cast<uint16_t>(nameCount);
    for (int i = 0; i < nameCount; i++) {
        m_names.m_names[m_names.m_count++] = names[i];
    }

    m_patterns.m_names = new const char*[kPatternCount];
    m_patterns.m_capacity = kPatternCount;
    for (const char* pattern : kPatterns) {
        m_patterns.m_names[m_patterns.m_count++] = pattern;
    }
}

/** crIKBodyBoneFinderByName::~crIKBodyBoneFinderByName @ 0x82136618, body @ 0x821365B0 | size: 0x68 */
crIKBodyBoneFinderByName::~crIKBodyBoneFinderByName() {
    if (m_patterns.m_capacity != 0) {
        rage_free(m_patterns.m_names);
    }
    if (m_names.m_capacity != 0) {
        rage_free(m_names.m_names);
    }
}

/** crIKBodyBoneFinderByName::ParseName @ 0x82137640 | size: 0x108 */
void crIKBodyBoneFinderByName::ParseName(const char* text, char* name, bool* isBoneIndex, bool* isLast) const {
    const int length = static_cast<int>(strlen(text));
    *isBoneIndex = length != 0 && text[0] == '#';
    *isLast = length != 0 && !*isBoneIndex && text[length - 1] == '+';

    const int marks = *isLast || *isBoneIndex ? 1 : 0;
    strncpy(name, text + (*isBoneIndex ? 1 : 0), length - marks);
    name[length - marks] = '\0';
}

/** crIKBodyBoneFinderByName::FindByName @ 0x82137570 | size: 0xCC */
AnimBone* crIKBodyBoneFinderByName::FindByName(const AnimSkeletonData* skeleton, const char* name, int number,
                                               char side) const {
    for (int i = 0; i < m_patterns.m_count; i++) {
        char boneName[kMaxNameLength];
        if (!FormatName(boneName, m_patterns.m_names[i], name, number, side)) {
            continue;
        }
        for (int bone = 0; bone < skeleton->m_boneCount; bone++) {
            if (_stricmp(skeleton->m_bones[bone].m_name, boneName) == 0) {
                return &skeleton->m_bones[bone];
            }
        }
    }
    return nullptr;
}

/** crIKBodyBoneFinderByName::GetBoneCount @ 0x82137748 | size: 0xF0 */
int crIKBodyBoneFinderByName::GetBoneCount(const AnimSkeletonData* skeleton, int query, char side) {
    if (query >= m_names.m_count || m_names.m_names[query] == nullptr) {
        return 0;
    }
    NameQuery parsed;
    ParseName(m_names.m_names[query], parsed.m_name, &parsed.m_isBoneIndex, &parsed.m_isLast);
    if (parsed.m_isBoneIndex || parsed.m_isLast) {
        return 1;
    }
    if (FindByName(skeleton, parsed.m_name, 0, side) == nullptr) {
        return 0;
    }
    int number = 0;
    while (FindByName(skeleton, parsed.m_name, number + 1, side) != nullptr) {
        number++;
    }
    return number + 1;
}

/** crIKBodyBoneFinderByName::FindBone @ 0x82137838 | size: 0x108 */
AnimBone* crIKBodyBoneFinderByName::FindBone(const AnimSkeletonData* skeleton, int query, int index, char side) {
    if (query >= m_names.m_count || m_names.m_names[query] == nullptr) {
        return nullptr;
    }
    NameQuery parsed;
    ParseName(m_names.m_names[query], parsed.m_name, &parsed.m_isBoneIndex, &parsed.m_isLast);
    if (parsed.m_isBoneIndex) {
        return &skeleton->m_bones[atoi(parsed.m_name)];
    }
    if (index < 0) {
        return nullptr;
    }
    if (parsed.m_isLast) {
        index = 0;
        while (FindByName(skeleton, parsed.m_name, index + 1, side) != nullptr) {
            index++;
        }
    }
    return FindByName(skeleton, parsed.m_name, index, side);
}

}  // namespace rage
