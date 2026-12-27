/**
 * resource_reader.cpp — finds the objects in a resource file (.xeck) of the console
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. See tools/assets/resource.py; the order of the work is the same, so that both write the same
 * file.
 */
#include "installer/resource_reader.hpp"

#include <algorithm>
#include <cstring>

namespace installer {

namespace {

enum SpecialSort : uint8_t {
    kOrdinary, kVectorClass, kVertexBuffer, kIndexBuffer, kTextureClass, kCell, kVariable, kNumbers, kFont
};

/** What is asked for by name, looked up once. */
struct Names {
    std::vector<uint8_t> m_special;             // SpecialSort of each class
    std::vector<uint32_t> m_consoleSize, m_hostSize;        // of each kind
    int32_t m_text = -1, m_actions = -1, m_word = -1, m_float = -1, m_byte = -1;
    int32_t m_clothArray, m_cell, m_shaderVar, m_texture, m_fontSheet, m_fontCell, m_buffer;
    int32_t m_drawable, m_lodGroup, m_model, m_geometry, m_geometryBuffers;

    Names() {
        m_clothArray = GetClassKind("rage::phClothArray");
        m_cell = GetClassKind("phPolytreeCell");
        m_shaderVar = GetClassKind("grmShaderVar");
        m_texture = GetClassKind("rage::grcTexture");
        m_fontCell = GetClassKind("rage::swfFONTSHEET::Cell");
        m_fontSheet = GetClass("rage::swfFONTSHEET");
        m_buffer = GetClass("D3DBuffer");
        m_drawable = GetClass("rage::rmcDrawable");
        m_lodGroup = GetClass("rmcLodGroup");
        m_model = GetClass("rage::grmModel");
        m_geometry = GetClass("grmGeometry");
        m_geometryBuffers = GetClass("grmGeometryBuffers");
        for (int i = 0; i < kKindCount; ++i) {
            const Kind& kind = kKinds[i];
            int32_t* pPlace = kind.m_sort == kText ? &m_text : kind.m_sort == kActions ? &m_actions : nullptr;
            if (kind.m_sort == kBase) {
                pPlace = kind.m_base == kUnsigned && kind.m_size == 4   ? &m_word
                         : kind.m_base == kUnsigned && kind.m_size == 1 ? &m_byte
                         : kind.m_base == kFloat && kind.m_size == 4    ? &m_float
                                                                        : nullptr;
            }
            if (pPlace != nullptr) {
                *pPlace = i;
            }
        }
        if (m_text < 0 || m_actions < 0 || m_word < 0 || m_byte < 0 || m_float < 0) {
            throw Error("the tables of the classes are not complete");
        }
        m_consoleSize.resize(static_cast<size_t>(kKindCount));
        m_hostSize.resize(static_cast<size_t>(kKindCount));
        for (int i = 0; i < kKindCount; ++i) {
            m_consoleSize[static_cast<size_t>(i)] = Measure(i, false);
            m_hostSize[static_cast<size_t>(i)] = Measure(i, true);
        }
        static constexpr struct {
            const char* m_pName;
            SpecialSort m_sort;
        } kSpecial[] = {{"grcVertexBuffer", kVertexBuffer}, {"grcIndexBuffer", kIndexBuffer}, {"D3DResource", kTextureClass},
                        {"phPolytreeCell", kCell}, {"grmShaderVar", kVariable}, {"FXLConstant", kNumbers}, {"rage::swfFONT", kFont},
                        {"std::string", kNumbers}};
        m_special.assign(static_cast<size_t>(kClassTableCount), kOrdinary);
        for (int i = 0; i < kClassTableCount; ++i) {
            if (std::strncmp(kClasses[i].m_pName, "std::vector<", 12) == 0) {
                m_special[static_cast<size_t>(i)] = kVectorClass;
            }
            for (const auto& special : kSpecial) {
                if (std::strcmp(kClasses[i].m_pName, special.m_pName) == 0) {
                    m_special[static_cast<size_t>(i)] = special.m_sort;
                }
            }
        }
    }

    static int32_t GetClass(const char* name) {
        const int32_t number = FindClass(name);
        if (number < 0) {
            throw Error(std::string("the tables of the classes do not have ") + name);
        }
        return number;
    }
    static int32_t GetClassKind(const char* name) {
        return kClasses[GetClass(name)].m_kind;
    }

    static uint32_t Measure(int32_t number, bool isHost) {
        const Kind& kind = kKinds[number];
        switch (kind.m_sort) {
        case kBase:
            return static_cast<uint32_t>(kind.m_size);
        case kPointer:
            return isHost ? 8 : 4;
        case kArray:
            return Measure(kind.m_element, isHost) * static_cast<uint32_t>(kind.m_count);
        case kClass:
            return isHost ? kClasses[kind.m_element].m_hostSize : kClasses[kind.m_element].m_size;
        case kAddress:
            return 4;
        default:
            return 0;
        }
    }
};

const Names& Get() {
    static const Names names;
    return names;
}

const Field* FindField(int32_t classNumber, int32_t name) {
    const Class& c = kClasses[classNumber];
    for (int32_t i = c.m_firstField; i < c.m_firstField + c.m_fieldCount; ++i) {
        const Field& field = kFields[i];
        if (field.m_name == name && (field.m_bitCount != 0 || kKinds[field.m_kind].m_sort == kBase || kKinds[field.m_kind].m_sort == kPointer)) {
            return &field;
        }
    }
    return nullptr;
}

/** The place of any member, also of one that is no number. */
uint32_t GetOffset(int32_t classNumber, int32_t name) {
    const Class& c = kClasses[classNumber];
    for (int32_t i = c.m_firstField; i < c.m_firstField + c.m_fieldCount; ++i) {
        if (kFields[i].m_name == name) {
            return kFields[i].m_offset;
        }
    }
    throw Error(std::string(c.m_pName) + " has no " + kFieldNames[name]);
}

[[noreturn]] void Fail(User user, const char* text) {
    throw Error(std::string(user.m_pName) + text);
}

}  // namespace

uint32_t GetConsoleSize(int32_t kind) {
    return Get().m_consoleSize[static_cast<size_t>(kind)];
}

uint32_t GetHostSize(int32_t kind) {
    return Get().m_hostSize[static_cast<size_t>(kind)];
}

int32_t FindFieldName(const char* name) {
    for (int i = 0; i < kFieldNameCount; ++i) {
        if (std::strcmp(kFieldNames[i], name) == 0) {
            return i;
        }
    }
    throw Error(std::string("no class has a member ") + name);
}

/** The number of a name, looked up at the first use. */
#define FIELD(name) ([] { static const int32_t number = FindFieldName(name); return number; }())

Resource::Resource(const Buffer& data, int rootClass) : m_data(data) {
    if (data.Size() < kHeaderSize || std::memcmp(data.Data(), "csrr", 4) != 0) {
        throw Error("it is not a resource file");
    }
    m_version = ReadBig32(data.Data() + 4);
    m_base = ReadBig32(data.Data() + 8);
    m_size = ReadBig32(data.Data() + 12);
    if (m_size != data.Size() || uint64_t{m_base} + m_size > 0xFFFFFFFFu) {
        throw Error("its size is not the one in its header");
    }
    m_links = Buffer(data.Size() / 4 * 4 + 4);
    m_isLink.resize(data.Size() / 4 + 1);
    Add(m_base + kHeaderSize, kClasses[rootClass].m_kind, 1, {"file", false});
    while (!m_waiting.empty()) {
        const Waiting next = m_waiting.back();
        m_waiting.pop_back();
        const int32_t sort = kKinds[next.m_region.m_kind].m_sort;
        if (sort == kBase || sort == kText || sort == kActions) {
            continue;
        }
        const uint32_t size = GetConsoleSize(next.m_region.m_kind);
        for (uint32_t i = next.m_done; i < next.m_region.m_count; ++i) {
            Inside(next.m_region.m_address + i * size, next.m_region.m_kind, next.m_region.m_user);
        }
    }
    std::stable_sort(m_regions.begin(), m_regions.end(), [](const Region& a, const Region& b) {
        return a.m_address != b.m_address ? a.m_address < b.m_address : a.m_size > b.m_size;
    });
    m_regionOf.clear();
}

// ── Reading ──────────────────────────────────────────────────────────────────────────────────────

const uint8_t* Resource::At(uint32_t address, size_t size) const {
    if (address < m_base || address - m_base > m_size || size > m_size - (address - m_base)) {
        throw Error("a pointer leads out of the file");
    }
    return m_data.Data() + (address - m_base);
}

uint32_t Resource::Half(uint32_t address) const {
    const uint8_t* const p = At(address, 2);
    return static_cast<uint32_t>(p[0] << 8 | p[1]);
}

int64_t Resource::ReadNumber(uint32_t address, const Kind& kind) const {
    const uint32_t size = kind.m_sort == kPointer ? 4 : static_cast<uint32_t>(kind.m_size);
    const uint8_t* const p = At(address, size);
    uint64_t value = 0;
    for (uint32_t i = 0; i < size; ++i) {
        value = value << 8 | p[i];
    }
    if (kind.m_sort == kBase && kind.m_base == kSigned && size < 8 && (value >> (8 * size - 1) & 1) != 0) {
        value -= uint64_t{1} << 8 * size;
    }
    return static_cast<int64_t>(value);
}

int64_t Resource::GetMember(uint32_t address, int32_t classNumber, int32_t name) const {
    const Field* const pField = FindField(classNumber, name);
    if (pField == nullptr) {
        throw Error(std::string(kClasses[classNumber].m_pName) + " has no number " + kFieldNames[name]);
    }
    if (pField->m_bitCount == 0) {
        return ReadNumber(address + pField->m_offset, kKinds[pField->m_kind]);
    }
    const uint32_t size = static_cast<uint32_t>(kKinds[pField->m_kind].m_size);     // the bits count from the high end
    const Kind word = {kBase, kUnsigned, static_cast<int32_t>(size), kNothing, 0};
    const auto value = static_cast<uint64_t>(ReadNumber(address + pField->m_offset + pField->m_bit / 8 / size * size, word));
    return static_cast<int64_t>(value >> (size * 8 - pField->m_bit % (size * 8) - pField->m_bitCount)
                                & ((uint64_t{1} << pField->m_bitCount) - 1));
}

uint32_t Resource::GetTextSize(uint32_t address) const {
    const uint8_t* const p = At(address, 1);
    const void* const pEnd = std::memchr(p, 0, m_size - (address - m_base));
    if (pEnd == nullptr) {
        throw Error("a text does not end");
    }
    return static_cast<uint32_t>(static_cast<const uint8_t*>(pEnd) - p) + 1;
}

uint32_t Resource::GetActionsSize(uint32_t address) const {
    // A counter, then actions; those from 0x80 on have a length, little-endian (0x823FF7E8).
    uint32_t at = address + 2;
    for (uint8_t action = *At(at, 1); action != 0; action = *At(at, 1)) {
        at += action < 0x80 ? 1u : 3u + ReadLittle16(At(at + 1, 2));
    }
    return at + 1 - address;
}

uint32_t Resource::GetTailEnd(uint32_t address, int32_t classNumber) const {
    const uint32_t first = kClasses[classNumber].m_tail;
    return first + GetTextSize(address + first);
}

uint32_t Resource::GetVertexCount(uint32_t drawable, int64_t lod, int64_t model, int64_t geometry) const {
    const Names& names = Get();
    const uint32_t lods = GetOffset(names.m_drawable, FIELD("m_lodGroup")) + GetOffset(names.m_lodGroup, FIELD("m_pLods"));
    const uint32_t models = Word(Word(drawable + lods + 4 * static_cast<uint32_t>(lod)));
    const auto geometries = static_cast<uint32_t>(
        GetMember(Word(models + 4 * static_cast<uint32_t>(model)), names.m_model, FIELD("m_pGeometries")));
    const uint32_t part = geometries + static_cast<uint32_t>(geometry) * kClasses[names.m_geometry].m_size;
    return static_cast<uint32_t>(GetMember(Word(part), names.m_geometryBuffers, FIELD("m_vertexCount")));
}

uint32_t Resource::GetShapeWords(uint32_t address, uint32_t* pLines) const {
    // The commands of a swfSHAPE. Nothing else tells how many line styles there are.
    uint32_t at = address;
    *pLines = 0;
    for (uint32_t command = Word(at); command != 0; command = Word(at)) {
        const uint32_t number = Word(at + 4);
        const uint32_t words[8] = {0, 2 + 2 * number, 2 + 2 * number, 3, 2, 2, 2 + 4 * number, 2 + 2 * number};
        if (command > 7 || number > m_size) {
            throw Error("a shape has an unknown command");
        }
        if (command == 5) {
            *pLines = std::max(*pLines, number);
        }
        at += 4 * words[command];
    }
    return (at - address) / 4 + 1;
}

uint32_t Resource::GetTextWords(uint32_t address) const {
    uint32_t at = address;
    for (uint32_t command = Half(at); command != 0; command = Half(at)) {
        if (command > 5) {
            throw Error("a text has an unknown command");
        }
        at += 2 * (command == 5 ? 2 + 2 * Half(at + 2) : command < 3 ? 3 : 2);
    }
    return (at - address) / 2 + 1;
}

int64_t Resource::Evaluate(int32_t firstStep, int32_t count, const Context& context) const {
    int64_t stack[8];
    int top = 0;
    const auto pop = [&stack, &top] { return top > 0 ? stack[--top] : throw Error("a rule is damaged"); };
    for (int32_t i = 0; i < count; ++i) {
        const Step& step = kSteps[firstStep + i];
        int64_t value = 0;
        switch (step.m_sort) {
        case kNumber:
            value = step.m_number;
            break;
        case kFieldValue:
            value = context.m_class < 0 ? context.m_count : GetMember(context.m_address, context.m_class, step.m_number);
            break;
        case kJumpIfZero:
            if (pop() == 0) {
                i += step.m_number - 1;
            }
            continue;
        case kJump:
            i += step.m_number - 1;
            continue;
        case kFieldOf:
            value = GetMember(static_cast<uint32_t>(pop()), step.m_class, step.m_number);
            break;
        case kVertices: {
            const int64_t geometry = pop(), model = pop(), lod = pop();
            value = GetVertexCount(static_cast<uint32_t>(pop()), lod, model, geometry);
            break;
        }
        case kShapeWords:
        case kShapeLines: {
            uint32_t lines;
            const uint32_t words = GetShapeWords(static_cast<uint32_t>(pop()), &lines);
            value = step.m_sort == kShapeWords ? words : lines;
            break;
        }
        case kTextWords:
            value = GetTextWords(static_cast<uint32_t>(pop()));
            break;
        default: {
            const int64_t second = pop(), first = pop();
            value = step.m_sort == kAdd          ? first + second
                    : step.m_sort == kSubtract   ? first - second
                    : step.m_sort == kMultiply   ? first * second
                    : step.m_sort == kShiftRight ? first >> second
                    : step.m_sort == kAnd        ? first & second
                                                 : first > second;
            break;
        }
        }
        if (top == 8) {
            throw Error("a rule is too long");
        }
        stack[top++] = value;
    }
    return pop();
}

int32_t Resource::GetActualClass(uint32_t address, int32_t classNumber) const {
    while (kClasses[classNumber].m_selectorStepCount != 0) {
        const Class& c = kClasses[classNumber];
        const int64_t number = Evaluate(c.m_firstSelectorStep, c.m_selectorStepCount, {address, classNumber, 0});
        int32_t next = -1;
        for (int32_t i = c.m_firstDerived; i < c.m_firstDerived + c.m_derivedCount; ++i) {
            if (kDerived[i].m_number == number) {
                next = kDerived[i].m_class;
            }
        }
        if (next < 0) {
            throw Error(std::string(c.m_pName) + " of unknown kind " + std::to_string(number));
        }
        if (next == classNumber) {
            break;
        }
        classNumber = next;
    }
    return classNumber;
}

// ── Links ────────────────────────────────────────────────────────────────────────────────────────

void Resource::Link(uint32_t address, uint32_t target) {
    At(address, 4);
    const uint32_t offset = address - m_base;
    if (offset % 4 != 0) {
        throw Error("a pointer is not at a multiple of 4");
    }
    std::memcpy(m_links.Data() + offset, &target, 4);
    m_isLink[offset / 4] = true;
}

bool Resource::GetLink(uint32_t address, uint32_t& target) const {
    const uint32_t offset = address - m_base;
    if (offset % 4 != 0 || offset >= m_size || !m_isLink[offset / 4]) {
        return false;
    }
    std::memcpy(&target, m_links.Data() + offset, 4);
    return true;
}

const VectorEnd* Resource::GetVectorEnd(uint32_t address) const {
    const auto found = m_ends.find(address);
    return found != m_ends.end() ? &found->second : nullptr;
}

// ── Walking ──────────────────────────────────────────────────────────────────────────────────────

void Resource::Add(uint32_t address, int32_t kind, int64_t count, User user) {
    if (address == 0 || count == 0 || !IsInside(address)) {
        return;     // addresses of the tool that wrote the files; the host gets null for them
    }
    if (count < 0 || count > m_size) {
        Fail(user, ": the number of its objects is wrong");
    }
    uint64_t size = 0;
    if (kKinds[kind].m_sort == kText) {
        size = GetTextSize(address);
    } else if (kKinds[kind].m_sort == kActions) {
        size = GetActionsSize(address);
    } else {
        int32_t classNumber = -1;
        if (kKinds[kind].m_sort == kClass) {
            classNumber = GetActualClass(address, kKinds[kind].m_element);
            kind = kClasses[classNumber].m_kind;
        }
        size = uint64_t{GetConsoleSize(kind)} * static_cast<uint64_t>(count);
        if (classNumber >= 0 && kClasses[classNumber].m_cutSize != 0) {
            size = kClasses[classNumber].m_cutSize;             // one object, never an array
        }
        if (classNumber >= 0 && kClasses[classNumber].m_tail != 0) {
            size = std::max<uint64_t>(size, GetTailEnd(address, classNumber));
        }
    }
    if (size > m_size - (address - m_base)) {
        Fail(user, ": its objects do not fit into the file");
    }
    const Region region = {address, kind, static_cast<uint32_t>(count), static_cast<uint32_t>(size), user};
    const auto [place, isNew] = m_regionOf.emplace(uint64_t{address} << 32 | static_cast<uint32_t>(kind),
                                                   static_cast<uint32_t>(m_regions.size()));
    uint32_t done = 0;
    if (isNew) {
        m_regions.push_back(region);
    } else {
        Region& old = m_regions[place->second];
        if (old.m_count >= count) {
            return;
        }
        done = old.m_count;
        old = region;
    }
    m_waiting.push_back({region, done});
}

void Resource::Inside(uint32_t address, int32_t kind, User user) {
    const Kind& k = kKinds[kind];
    if (k.m_sort == kPointer) {
        const uint32_t target = Word(address);
        Link(address, target);
        if (k.m_element == kNothing) {
            if (target != 0 && user.m_emptiesVoid) {
                Link(address, 0);
            } else if (target != 0) {
                Fail(user, " is a pointer to nothing known");
            }
            return;
        }
        if (k.m_element == kUnknownClass) {
            if (target != 0 && IsInside(target)) {
                Fail(user, " leads to a class that is not known");
            }
            return;
        }
        const Kind& to = kKinds[k.m_element];
        if (to.m_sort == kBase && to.m_size == 1 && (to.m_base == kSigned || to.m_base == kUnsigned)) {
            Add(target, Get().m_text, 1, user);
        } else if (to.m_sort == kClass || to.m_sort == kPointer) {
            Add(target, k.m_element, 1, user);
        } else if (to.m_sort != kFunction && target != 0) {
            Fail(user, " has no rule");
        }
    } else if (k.m_sort == kAddress) {
        const uint32_t target = Word(address);
        Link(address, target);
        Add(target, k.m_element, 1, user);
    } else if (k.m_sort == kArray) {
        if (kKinds[k.m_element].m_sort != kBase) {
            const uint32_t size = GetConsoleSize(k.m_element);
            for (int32_t i = 0; i < k.m_count; ++i) {
                Inside(address + static_cast<uint32_t>(i) * size, k.m_element, user);
            }
        }
    } else if (k.m_sort == kClass) {
        Object(address, k.m_element);
    }
}

void Resource::Object(uint32_t address, int32_t classNumber) {
    if (Special(address, classNumber)) {
        return;
    }
    const Class& c = kClasses[classNumber];
    const int32_t clothArray = Get().m_clothArray;
    const Context object = {address, classNumber, 0};
    for (int32_t i = c.m_firstField; i < c.m_firstField + c.m_fieldCount; ++i) {
        const Field& field = kFields[i];
        const Kind& kind = kKinds[field.m_kind];
        const uint32_t at = address + field.m_offset;
        const User user = {kUsers[field.m_user], (field.m_flags & kEmptiesVoid) != 0};
        if ((field.m_flags & kIsTable) != 0 || (c.m_cutSize != 0 && field.m_offset >= c.m_cutSize)) {
            continue;
        }
        if ((field.m_flags & kIsArrayData) != 0) {
            const uint32_t target = Word(at);
            Link(at, target);
            Add(target, kind.m_element, GetMember(address, classNumber, FIELD("m_count")), user);
        } else if ((field.m_flags & kHasRule) == 0) {
            if ((field.m_flags & kMayBeList) != 0 && Word(at) != 0 && Half(at + 4) > 1) {
                Fail(user, " is a list without a rule");
            }
            if ((field.m_flags & kIsAddress) != 0 && Word(at) != 0) {
                Fail(user, " is an address without a rule");
            }
            if ((field.m_flags & kIsBadUnion) != 0) {
                Fail(user, " is a union without a rule");
            }
            Inside(at, field.m_kind, user);
        } else if ((field.m_flags & kRuleIsNone) != 0) {
            if (kind.m_sort == kBase || field.m_kind == clothArray) {
                Link(at, 0);
            }
        } else if (field.m_kind == clothArray) {
            Link(at, Word(at));
            Follow(Word(at), field, {address, -1, Half(at + 4)}, user);
        } else if (kind.m_sort == kArray) {
            for (int32_t k = 0; k < kind.m_count; ++k) {
                const uint32_t place = at + 4 * static_cast<uint32_t>(k);
                Link(place, Word(place));
                Follow(Word(place), field, object, user);
            }
        } else {
            Link(at, Word(at));
            if (!Follow(Word(at), field, object, user)) {
                Link(at, 0);
            }
        }
    }
}

bool Resource::Follow(uint32_t target, const Field& field, const Context& context, User user) {
    if (target == 0) {
        return true;
    }
    const int64_t count = field.m_stepCount != 0 ? Evaluate(field.m_firstStep, field.m_stepCount, context) : 1;
    Add(target, field.m_ruleKind, count, user);
    return count != 0;
}

// ── Classes that the rules cannot describe ───────────────────────────────────────────────────────

bool Resource::Special(uint32_t address, int32_t classNumber) {
    const Names& names = Get();
    switch (names.m_special[static_cast<size_t>(classNumber)]) {
    case kVectorClass:
        return VectorObject(address, classNumber);
    case kVertexBuffer:
    case kIndexBuffer: {
        const bool isVertices = names.m_special[static_cast<size_t>(classNumber)] == kVertexBuffer;
        const auto buffer = static_cast<uint32_t>(GetMember(address, classNumber, FIELD("m_pBuffer")));
        if (buffer != 0) {
            auto place = static_cast<uint32_t>(GetMember(buffer, names.m_buffer, FIELD("m_address")));
            auto size = static_cast<uint32_t>(GetMember(buffer, names.m_buffer, FIELD("m_size")));
            const int64_t stride = GetMember(address, classNumber, isVertices ? FIELD("m_stride") : FIELD("m_indexSize"));
            if (isVertices) {
                place &= ~3u;
                size &= 0x3FFFFFC;
            }
            m_blobs.push_back({isVertices ? kVerticesBlob : kIndices, place, size, address, static_cast<uint32_t>(stride)});
        }
        return false;
    }
    case kTextureClass:
        m_blobs.push_back({kTexture, 0, 0, address, 0});
        return false;
    case kCell:
        return PolytreeCell(address);
    case kVariable:
        ShaderVar(address, classNumber);
        return true;
    case kNumbers:
        return true;
    case kFont:
        Font(address, classNumber);
        return false;
    default:
        return false;
    }
}

bool Resource::VectorObject(uint32_t address, int32_t classNumber) {
    // std::vector: begin, end, end of the storage (0x8222CCF8).
    const uint32_t begin = Word(address), end = Word(address + 4), storage = Word(address + 8);
    const Field* const pBegin = FindField(classNumber, FIELD("b"));
    if (pBegin == nullptr) {
        throw Error("a vector has no elements");
    }
    const int32_t kind = kKinds[pBegin->m_kind].m_element;
    if ((begin == 0 && end == 0) || !(m_base <= begin && begin <= end && end <= storage && storage <= m_base + m_size)) {
        for (uint32_t i = 0; i < 3; ++i) {
            Link(address + 4 * i, 0);
        }
        return true;
    }
    const uint32_t count = (end - begin) / GetConsoleSize(kind);
    Link(address, begin);
    // Without the room behind the last element: nothing is known about what is in it.
    m_ends[address + 4] = m_ends[address + 8] = {begin, count};
    Add(begin, kind, count, {kClasses[classNumber].m_pName, false});
    if (end == begin) {
        Link(address, 0);
    }
    return true;
}

void Resource::Font(uint32_t address, int32_t classNumber) {
    // The arrays of the sheets have an entry for each glyph, which the sheets do not know.
    const Names& names = Get();
    const uint32_t first = GetOffset(classNumber, FIELD("m_pSheets"));
    const int64_t glyphs = GetMember(address, classNumber, FIELD("m_glyphCount"));
    const int64_t sheets = GetMember(address, classNumber, FIELD("m_sheetCount"));
    for (int64_t i = 0; i < sheets; ++i) {
        const uint32_t sheet = Word(address + first + 4 * static_cast<uint32_t>(i));
        if (sheet != 0) {
            Add(static_cast<uint32_t>(GetMember(sheet, names.m_fontSheet, FIELD("m_pCells"))), names.m_fontCell, glyphs,
                {"rage::swfFONTSHEET.m_pCells", false});
            Add(static_cast<uint32_t>(GetMember(sheet, names.m_fontSheet, FIELD("m_pTextureIndices"))), names.m_byte, glyphs,
                {"rage::swfFONTSHEET.m_pTextureIndices", false});
        }
    }
}

bool Resource::PolytreeCell(uint32_t address) {
    // 0x8229B330: bit 0 tells a leaf from the address of the children; the word before them is their number.
    const uint32_t word = Word(address);
    if ((word & 1) == 0 && word != 0) {
        const uint32_t count = Word(word - 4);
        if (count != 4 && count != 8) {
            throw Error("a phPolytreeCell has a wrong number of children");
        }
        Link(address, word);
        Add(word - 4, Get().m_word, 1, {"phPolytreeCell.count", false});
        Add(word, Get().m_cell, count, {"phPolytreeCell.m_pChildren", false});
    }
    return true;
}

void Resource::ShaderVar(uint32_t address, int32_t classNumber) {
    const Names& names = Get();
    const int64_t type = GetMember(address, classNumber, FIELD("m_type"));
    const auto name = static_cast<uint32_t>(GetMember(address, classNumber, FIELD("m_pName")));
    const auto next = static_cast<uint32_t>(GetMember(address, classNumber, FIELD("m_pNext")));
    const uint32_t first = Word(address);
    Link(address + 0x10, name);
    Link(address + 0x18, next);
    if (type == 6 || type == 8 || type == 9) {
        Link(address, first);
    }
    Add(name, names.m_text, 1, {"grmShaderVar.m_pName", false});
    Add(next, names.m_shaderVar, 1, {"grmShaderVar.m_pNext", false});
    if (type == 6) {
        Add(first, names.m_texture, 1, {"grmShaderVar.m_pTexture", false});
    } else if (type == 8 || type == 9) {
        Add(first, names.m_float, 16, {"grmShaderVar.m_pRows", false});
    }
}

}  // namespace installer
