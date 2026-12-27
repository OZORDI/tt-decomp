/**
 * class_tables.cpp — the tables that tools/assets/export_tables.py has made for this build
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "installer/class_tables.hpp"

#include <cstring>
#include <iterator>

namespace installer {

#include "class_tables.inc"

const int kKindCount = static_cast<int>(std::size(kKinds));
const int kRootCount = static_cast<int>(std::size(kRoots));
const int kFieldNameCount = static_cast<int>(std::size(kFieldNames));
const int kClassTableCount = static_cast<int>(std::size(kClasses));

int FindRootClass(const char* path) {
    for (const Root& root : kRoots) {
        if (std::strstr(path, root.m_pPath) != nullptr) {
            return root.m_class;
        }
    }
    return -1;
}

int FindClass(const char* name) {
    for (int i = 0; i < kClassTableCount; ++i) {
        if (std::strcmp(kClasses[i].m_pName, name) == 0) {
            return i;
        }
    }
    return -1;
}

}  // namespace installer
