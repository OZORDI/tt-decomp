/**
 * par_element.cpp — attributes and elements of the parser's trees
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "rage/par_tree.hpp"

extern "C" char* rage_strDuplicate(const char* text);   // @ 0x820C29E0
extern "C" void rage_free(void* memory);                // @ 0x820C00C0

namespace rage {

/** rage::parAttribute::~parAttribute @ 0x8223A258 | size: 0x90 */
parAttribute::~parAttribute() {
    if ((m_flags & OWNS_NAME) != 0) {
        rage_free(const_cast<char*>(m_name));
    }
    FreeString();
}

void parAttribute::FreeString() {
    if (m_type == TYPE_STRING && (m_flags & OWNS_STRING) != 0) {
        rage_free(const_cast<char*>(m_string));
    }
}

/** rage::parAttribute::SetName @ 0x8223A2E8 | size: 0x88 */
void parAttribute::SetName(const char* name, bool copy) {
    if ((m_flags & OWNS_NAME) != 0) {
        rage_free(const_cast<char*>(m_name));
    }
    if (copy) {
        m_name = rage_strDuplicate(name);
        m_flags |= OWNS_NAME;
    } else {
        m_name = name;
        m_flags &= ~OWNS_NAME;
    }
}

/** rage::parAttribute::SetString @ 0x8223A370 | size: 0xA0 */
void parAttribute::SetString(const char* text, bool copy) {
    FreeString();
    if (copy) {
        m_string = rage_strDuplicate(text);
        m_flags |= OWNS_STRING;
    } else {
        m_string = text;
        m_flags &= ~OWNS_STRING;
    }
    m_type = TYPE_STRING;
}

/**
 * rage::parAttribute::SetInt @ 0x8223A410 | size: 0x78
 *
 * The flag OWNS_STRING stays set. It has no effect while the attribute is a number.
 */
void parAttribute::SetInt(int value) {
    FreeString();
    m_int = value;
    m_type = TYPE_INT;
}

/** rage::parAttribute::SetFloat @ 0x8223A488 | size: 0x78 */
void parAttribute::SetFloat(float value) {
    FreeString();
    m_float = value;
    m_type = TYPE_FLOAT;
}

/** rage::parAttribute::SetBool @ 0x8223A500 | size: 0x78 */
void parAttribute::SetBool(bool value) {
    FreeString();
    m_bool = value;
    m_type = TYPE_BOOL;
}

/** rage::parAttribute::GetBool @ 0x8223A578 | size: 0x58 */
bool parAttribute::GetBool() const {
    switch (m_type) {
        case TYPE_BOOL:
            return m_bool;
        case TYPE_STRING:
            return m_string[0] != 'f' && m_string[0] != 'F' && m_string[0] != '0';
        default:
            return false;
    }
}

/** rage::parAttribute::GetFloat @ 0x8223A5D0 | size: 0x64 */
float parAttribute::GetFloat() const {
    switch (m_type) {
        case TYPE_FLOAT:
            return m_float;
        case TYPE_STRING:
            return static_cast<float>(atof(m_string));
        default:
            return 0.0f;
    }
}

/** rage::parAttribute::ToString @ 0x8223A638 | size: 0xD8 — the buffer has at least 64 bytes. */
const char* parAttribute::ToString(char* buffer) const {
    switch (m_type) {
        case TYPE_STRING:
            return m_string;
        case TYPE_INT:
            sprintf(buffer, "%d", m_int);
            break;
        case TYPE_FLOAT:
            sprintf(buffer, "%f", m_float);
            break;
        case TYPE_BOOL:
            sprintf(buffer, "%s", m_bool ? "true" : "false");
            break;
    }
    return buffer;
}

/** rage::parElement::~parElement @ 0x82239100 | size: 0xD8 */
parElement::~parElement() {
    if ((m_flags & OWNS_NAME) != 0) {
        rage_free(const_cast<char*>(m_name));
    }
    for (int i = 0; i < m_attributes.GetCount(); ++i) {
        delete m_attributes[i];
    }
}

/** rage::parElement::operator= @ 0x822391D8 | size: 0x238 */
void parElement::operator=(const parElement& other) {
    if (this == &other) {
        return;
    }
    Reset();
    m_flags = other.m_flags;
    m_version = other.m_version;
    m_name = (m_flags & OWNS_NAME) != 0 ? rage_strDuplicate(other.m_name) : other.m_name;

    const int count = other.GetAttributeCount();
    if (count > 0) {
        m_attributes.Resize(static_cast<uint16_t>(count));
        for (int i = 0; i < count; ++i) {
            const parAttribute& source = *other.m_attributes[i];
            parAttribute* const attribute = m_attributes[i] = new parAttribute;
            attribute->SetName(source.m_name, (source.m_flags & parAttribute::OWNS_NAME) != 0);
            switch (source.m_type) {
                case parAttribute::TYPE_STRING:
                    attribute->SetString(source.m_string, (source.m_flags & parAttribute::OWNS_STRING) != 0);
                    break;
                case parAttribute::TYPE_INT:
                    attribute->SetInt(source.m_int);
                    break;
                case parAttribute::TYPE_FLOAT:
                    attribute->SetFloat(source.m_float);
                    break;
                case parAttribute::TYPE_BOOL:
                    attribute->SetBool(source.m_bool);
                    break;
            }
            attribute->m_flags = source.m_flags;
        }
    }
}

/** rage::parElement::SetName @ 0x82239410 | size: 0x88 */
void parElement::SetName(const char* name, bool copy) {
    if ((m_flags & OWNS_NAME) != 0) {
        rage_free(const_cast<char*>(m_name));
    }
    if (copy) {
        m_name = rage_strDuplicate(name);
        m_flags |= OWNS_NAME;
    } else {
        m_name = name;
        m_flags &= ~OWNS_NAME;
    }
}

/** The start of every AddAttribute, inlined by the original. */
parAttribute* parElement::NewAttribute(const char* name, bool copyName) {
    parAttribute*& slot = m_attributes.Append(16);
    slot = new parAttribute;
    slot->SetName(name, copyName);
    return slot;
}

/** rage::parElement::AddAttribute @ 0x82239498 | size: 0xB0 */
void parElement::AddAttribute(const char* name, const char* text, bool copyName, bool copyText) {
    NewAttribute(name, copyName)->SetString(text, copyText);
    m_flags &= ~IS_SORTED;
}

/** rage::parElement::AddAttribute @ 0x82239548 | size: 0xA8 */
void parElement::AddAttribute(const char* name, bool value, bool copyName) {
    NewAttribute(name, copyName)->SetBool(value);
    m_flags &= ~IS_SORTED;
}

/** rage::parElement::AddAttribute @ 0x822395F0 | size: 0xA8 */
void parElement::AddAttribute(const char* name, int value, bool copyName) {
    NewAttribute(name, copyName)->SetInt(value);
    m_flags &= ~IS_SORTED;
}

/** rage::parElement::AddAttribute @ 0x82239698 | size: 0xB0 */
void parElement::AddAttribute(const char* name, float value, bool copyName) {
    NewAttribute(name, copyName)->SetFloat(value);
    m_flags &= ~IS_SORTED;
}

/** rage::parElement::SortAttributes @ 0x82239748 | size: 0x60 — std::sort is at 0x82239A70 to 0x8223A258. */
void parElement::SortAttributes() {
    const int count = m_attributes.GetCount();
    if (count > 0) {
        parAttribute** const attributes = &m_attributes[0];
        std::sort(attributes, attributes + count, [](const parAttribute* a, const parAttribute* b) {
            return strcmp(a->GetName(), b->GetName()) < 0;
        });
        m_flags |= IS_SORTED;
    }
}

/** rage::parElement::FindAttribute @ 0x822397A8 | size: 0x1E0 */
parAttribute* parElement::FindAttribute(const char* name) const {
    const int count = m_attributes.GetCount();
    if ((m_flags & IS_SORTED) != 0) {
        parAttribute* const* const begin = &m_attributes[0];
        parAttribute* const* const found =
            std::lower_bound(begin, begin + count, name, [](const parAttribute* attribute, const char* text) {
                return strcmp(attribute->GetName(), text) < 0;
            });
        return found != begin + count && strcmp((*found)->GetName(), name) == 0 ? *found : nullptr;
    }

    for (int i = 0; i < count; ++i) {
        parAttribute* const attribute = m_attributes[i];
        if (attribute != nullptr && strcmp(name, attribute->GetName()) == 0) {
            return attribute;
        }
    }
    return nullptr;
}

/** rage::parElement::Reset @ 0x82239988 | size: 0xE8 — the version stays. */
void parElement::Reset() {
    if ((m_flags & OWNS_NAME) != 0) {
        rage_free(const_cast<char*>(m_name));
    }
    for (int i = 0; i < m_attributes.GetCount(); ++i) {
        delete m_attributes[i];
    }
    m_name = nullptr;
    m_flags = 0;
    m_attributes.Reset();
}

} // namespace rage
