/**
 * glsl_translator.cpp — turns the shaders of the console into GLSL
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/opengl/glsl_translator.hpp"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>

#include "shader_recompiler.h"

namespace opengl {

namespace {

/** What stands in shader_common.h of XenosRecomp, as far as the game's shaders use it. */
const char kCommonText[] = R"(#version 450 core
#define FLT_MAX 3.402823466e+38
layout(std140, binding = 2) uniform SharedConstants {
    uint g_AlphaTest;
    uint g_Booleans;
    uint g_SwappedTexcoords, g_SwappedNormals;
    uint g_SwappedBinormals, g_SwappedTangents, g_SwappedBlendWeights;
    uint g_ClipPlaneEnabled;
    vec2 g_HalfPixelOffset;
    vec2 g_PositionScale;
    vec4 g_ClipPlane;
    float g_AlphaThreshold;
    uvec4 g_IndexedVertices[8];
};
#define SELECT(TYPE, BOOLS) \
TYPE selectWrapper(BOOLS which, TYPE a, TYPE b) { return mix(b, a, which); }
SELECT(float, bool)
SELECT(vec2, bvec2)
SELECT(vec3, bvec3)
SELECT(vec4, bvec4)
#define MULTIPLY(TYPE, BITS, EQUAL) \
TYPE xenosMul(TYPE a, TYPE b) { \
    return mix(a * b, TYPE(0.0), EQUAL(min(floatBitsToUint(a) & 0x7F800000u, floatBitsToUint(b) & 0x7F800000u), BITS(0u))); \
}
bool isSame(uint a, uint b) { return a == b; }
MULTIPLY(float, uint, isSame)
MULTIPLY(vec2, uvec2, equal)
MULTIPLY(vec3, uvec3, equal)
MULTIPLY(vec4, uvec4, equal)
float xenosDot(vec2 a, vec2 b) { vec2 p = xenosMul(a, b); return p.x + p.y; }
float xenosDot(vec3 a, vec3 b) { vec3 p = xenosMul(a, b); return (p.x + p.y) + p.z; }
float xenosDot(vec4 a, vec4 b) { vec4 p = xenosMul(a, b); return ((p.x + p.y) + p.z) + p.w; }
vec4 swapFloats(uint integers, vec4 value, int usageIndex) {
    return (integers >> uint(usageIndex) & 1u) != 0u ? value * vec4(511.0, 511.0, 511.0, 1.0) : value;
}
vec4 max4(vec4 a) { return vec4(max(max(a.x, a.y), max(a.z, a.w))); }
vec4 cube(vec4 value) {
    vec3 src = value.zwx, size = abs(src);
    if (size.z >= size.x && size.z >= size.y)
        return vec4(-src.y, src.z < 0.0 ? -src.x : src.x, 2.0 * src.z, src.z < 0.0 ? 5.0 : 4.0);
    if (size.y >= size.x)
        return vec4(src.y < 0.0 ? -src.z : src.z, src.x, 2.0 * src.y, src.y < 0.0 ? 3.0 : 2.0);
    return vec4(-src.y, src.x < 0.0 ? src.z : -src.z, 2.0 * src.x, src.x < 0.0 ? 1.0 : 0.0);
}
vec3 cubeDir(vec3 place) {
    float sc = place.x * 2.0 - 3.0, tc = place.y * 2.0 - 3.0;
    uint face = uint(clamp(place.z, 0.0, 5.0));
    bool isNegative = (face & 1u) != 0u;
    switch (face >> 1u) {
    case 0u: return vec3(isNegative ? -1.0 : 1.0, -tc, isNegative ? sc : -sc);
    case 1u: return vec3(sc, isNegative ? -1.0 : 1.0, isNegative ? -tc : tc);
    default: return vec3(isNegative ? -sc : sc, -tc, isNegative ? -1.0 : 1.0);
    }
}
)";

const char kVertexText[] = R"(layout(std140, binding = 0) uniform VertexConstants { vec4 g_VertexConstants[256]; };
#define g_Constants g_VertexConstants
out gl_PerVertex { vec4 gl_Position; float gl_ClipDistance[1]; };
invariant gl_Position;
#define SAMPLE(SOURCE, PLACE) textureLod(SOURCE, PLACE, 0.0)
)";

/**
 * For each usage index N that a shader reads. As a storage buffer it would be easier to read, but the PS5's library waits for
 * the graphics chip at each drawing call of a shader that has one.
 */
std::string GetIndexedText(const std::string& number) {
    return "layout(binding = " + std::to_string(kIndexedVerticesUnit + std::stoi(number)) + ") uniform samplerBuffer s_Vertices" +
           number + ";\nvec4 fetchIndexed" + number + "(float index) {\n    uvec4 vertices = g_IndexedVertices[" + number +
           R"(];
    if (vertices.y == 0u)
        return vec4(0.0, 0.0, 0.0, 1.0);
    int word = int(vertices.x + uint(max(floor(index), 0.0)) * vertices.y);
#define WORD(I) texelFetch(s_Vertices)" + number + R"(, word + I).x
    return vec4(WORD(0), WORD(1), WORD(2), WORD(3));
#undef WORD
}
)";
}

const char kPixelText[] = R"(layout(std140, binding = 1) uniform PixelConstants { vec4 g_PixelConstants[256]; };
#define g_Constants g_PixelConstants
#define SAMPLE(SOURCE, PLACE) texture(SOURCE, PLACE)
)";

const char kSecondCommonText[] = R"(vec4 constantAt(int first, int index, int count) {
    return index >= 0 && index < count ? g_Constants[first + index] : vec4(0.0);
}
)";

/** An expression. m_base: 'f', 'i', 'u' or 'b'; m_count 0: void. */
struct Value {
    std::string m_text;
    char        m_base;
    int         m_count;
};

struct Token {
    enum Sort { kEnd, kName, kNumber, kSign } m_sort;
    std::string m_text;
};

std::string TypeName(char base, int count) {
    if (count == 1) {
        return base == 'f' ? "float" : base == 'i' ? "int" : base == 'u' ? "uint" : "bool";
    }
    return (base == 'f' ? "vec" : base == 'i' ? "ivec" : base == 'u' ? "uvec" : "bvec") + std::to_string(count);
}

/** HLSL's names: float3, uint. */
bool ReadType(const std::string& name, char& base, int& count) {
    for (const char* const pName : {"float", "int", "uint", "bool"}) {
        const std::string start = pName;
        if (name.compare(0, start.size(), start) == 0 &&
            (name.size() == start.size() || (name.size() == start.size() + 1 && name.back() >= '2' && name.back() <= '4'))) {
            base = pName[0];
            count = name.size() == start.size() ? 1 : name.back() - '0';
            return true;
        }
    }
    return false;
}

/** Only what __spirv__ gets, and no lines for the preprocessor but those with #define. */
std::string Preprocess(const std::string& text, std::vector<std::string>& defines) {
    struct Level {
        bool m_isOuterActive, m_isActive, m_wasActive;
    };
    std::vector<Level> levels;
    bool isActive = true;
    std::string out;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        std::string line = text.substr(at, end - at);
        at = end + 1;
        const auto starts = [&line](const char* pStart) { return line.rfind(pStart, 0) == 0; };
        if (starts("#if")) {
            const bool isTrue = line == "#ifdef __spirv__";
            if (!isTrue && line != "#ifdef __air__" && line != "#if !defined(__spirv__)" && !starts("#if defined(__air__) &&")) {
                throw std::runtime_error("unknown condition: " + line);
            }
            levels.push_back({isActive, isTrue, isTrue});
            isActive = isActive && isTrue;
        } else if (starts("#elif") || starts("#else")) {
            Level& level = levels.at(levels.size() - 1);
            level.m_isActive = starts("#else") && !level.m_wasActive;
            isActive = level.m_isOuterActive && level.m_isActive;
        } else if (starts("#endif")) {
            isActive = levels.at(levels.size() - 1).m_isOuterActive;
            levels.pop_back();
        } else if (!isActive) {
            continue;
        } else if (starts("#")) {
            defines.push_back(line);
        } else {
            out += line.substr(0, line.find("//")) + '\n';
        }
    }
    return out;
}

class Translator {
public:
    explicit Translator(bool isPixelShader) : m_isPixelShader(isPixelShader) {}

    GlslShader Run(const std::string& source) {
        std::vector<std::string> defines;
        const std::string text = Preprocess(source, defines);
        for (const std::string& define : defines) {
            ReadDefine(define);
        }
        ReadInputs(text);
        const size_t start = text.find("shaderMain(");
        const size_t body = text.find("\n{", start);
        if (start == std::string::npos || body == std::string::npos) {
            throw std::runtime_error("the translator writes another text than expected");
        }
        Split(text.substr(body));
        Statement();
        std::string head = kCommonText;
        head += m_isPixelShader ? kPixelText : kVertexText;
        uint32_t indexedVertices = 0;
        for (uint32_t i = 0; i < 8; ++i) {
            if (m_out.find("fetchIndexed" + std::to_string(i) + "(") != std::string::npos) {
                head += GetIndexedText(std::to_string(i));
                indexedVertices |= 1u << i;
            }
        }
        head += kSecondCommonText + m_declarations;
        std::vector<GlslShader::Sampler> samplers;
        for (const auto& [slot, kind] : m_samplers) {
            head += "layout(binding = " + std::to_string(slot) + ") uniform sampler" + kind + " s" + kind + "_" +
                    std::to_string(slot) + ";\n";
            samplers.push_back({static_cast<uint8_t>(slot), kind == "2D"   ? SamplerKind::k2D
                                                            : kind == "3D" ? SamplerKind::k3D : SamplerKind::kCube});
        }
        return {head + "void main()\n" + m_out, samplers, indexedVertices, m_inputs};
    }

private:
    struct ConstantName {
        int m_first, m_count;       // count 0: not an array
    };

    static int NumberBehind(const std::string& text, const char* pMark, size_t* pAt = nullptr) {
        const size_t at = text.find(pMark, pAt != nullptr ? *pAt : 0);
        if (at == std::string::npos) {
            throw std::runtime_error("unknown definition: " + text);
        }
        return std::atoi(text.c_str() + at + std::string(pMark).size());
    }

    void ReadDefine(const std::string& line) {
        const size_t start = std::string("#define ").size();
        const size_t end = std::min(line.find_first_of(" (", start), line.size());
        const std::string name = line.substr(start, end - start);
        if (name == "XENOS_RAW_CONST" || name == "XENOS_RECOMP_PIXEL_SHADER") {
            return;
        }
        if (line.find("DescriptorIndex vk::") != std::string::npos) {
            m_slots[name] = NumberBehind(line, "SharedConstants + ") / 4;
        } else if (line.compare(end, 7, "(INDEX)") == 0) {
            m_constants[name] = {NumberBehind(line, "ShaderConstants + ("), NumberBehind(line, "(INDEX) < ")};
        } else if (line.find("ShaderConstants + ") != std::string::npos) {
            m_constants[name] = {NumberBehind(line, "ShaderConstants + ") / 16, 0};
        } else {
            m_booleans[name] = NumberBehind(line, "(1 << ");
        }
    }

    void ReadInputs(const std::string& text) {
        static const std::string kLocation = "[[vk::location(";
        for (size_t at = text.find(kLocation); at != std::string::npos; at = text.find(kLocation, at + 1)) {
            const size_t name = text.find("float4 ", at) + 7;
            m_declarations += "layout(location = " + std::to_string(m_inputs.size()) + ") in vec4 " +
                              text.substr(name, text.find(' ', name) - name) + ";\n";
            m_inputs.push_back(static_cast<uint8_t>(std::atoi(text.c_str() + at + kLocation.size())));
        }
        constexpr int kTexCoords = 16;
        for (int i = 0; i < kTexCoords + 2; ++i) {
            m_declarations += "layout(location = " + std::to_string(i) + (m_isPixelShader ? ") in vec4 i" : ") out vec4 o") +
                              (i < kTexCoords ? "TexCoord" + std::to_string(i) : "Color" + std::to_string(i - kTexCoords)) + ";\n";
        }
        for (int i = 0; m_isPixelShader && i < 4; ++i) {
            const std::string name = "oC" + std::to_string(i);
            if (text.find("float4 " + name + " :") != std::string::npos) {
                m_declarations += "layout(location = " + std::to_string(i) + ") out vec4 " + name + ";\n";
                m_start += name + " = vec4(0.0);\n";
            }
        }
        if (!m_isPixelShader) {
            m_start += "vec4 oPos = vec4(0.0);\nfloat clipDistance = 0.0;\n";
        }
    }

    // ── Reading ──────────────────────────────────────────────────────────────────────────────────

    void Split(const std::string& text) {
        const auto isWord = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; };
        for (size_t at = 0; at < text.size();) {
            const char c = text[at];
            size_t end = at + 1;
            if (std::isspace(static_cast<unsigned char>(c)) != 0) {
                at = end;
                continue;
            }
            Token::Sort sort = Token::kSign;
            if (std::isdigit(static_cast<unsigned char>(c)) != 0) {
                sort = Token::kNumber;
                while (end < text.size() && (isWord(text[end]) || text[end] == '.' ||
                       ((text[end] == '-' || text[end] == '+') && text[end - 1] == 'e' && text.compare(at, 2, "0x") != 0))) {
                    ++end;
                }
            } else if (isWord(c)) {
                sort = Token::kName;
                while (end < text.size() && isWord(text[end])) {
                    ++end;
                }
            } else {
                for (const char* const pSign : {"==", "!=", "<=", ">=", "&&", "||", "++", ">>", "<<"}) {
                    if (text.compare(at, 2, pSign) == 0) {
                        end = at + 2;
                    }
                }
            }
            m_tokens.push_back({sort, text.substr(at, end - at)});
            at = end;
        }
        m_tokens.insert(m_tokens.end(), 4, {Token::kEnd, ""});
    }

    const std::string& Next(size_t distance = 0) const { return m_tokens[m_at + distance].m_text; }
    std::string Take() {
        if (m_tokens[m_at].m_sort == Token::kEnd) {
            Fail("the end of the shader");
        }
        return m_tokens[m_at++].m_text;
    }
    bool Accept(const char* pText) {
        if (Next() != pText) {
            return false;
        }
        ++m_at;
        return true;
    }
    void Expect(const char* pText) {
        if (!Accept(pText)) {
            Fail(Next() + " in place of " + pText);
        }
    }
    [[noreturn]] void Fail(const std::string& what) const {
        std::string place;
        for (size_t i = m_at > 12 ? m_at - 12 : 0; i < std::min(m_at + 4, m_tokens.size()); ++i) {
            place += m_tokens[i].m_text + ' ';
        }
        throw std::runtime_error("unexpected: " + what + " at: " + place);
    }

    // ── Expressions ──────────────────────────────────────────────────────────────────────────────

    Value Convert(const Value& value, char base, int count) const {
        if (value.m_base == base && value.m_count == count) {
            return value;
        }
        if (value.m_count < count && value.m_count != 1) {
            Fail("too few parts in " + value.m_text);
        }
        return {TypeName(base, count) + "(" + value.m_text + ")", base, count};
    }

    /** Both get the same type. A single number goes with every size. */
    void Unify(Value& a, Value& b) const {
        static const std::string kOrder = "biuf";
        const char base = kOrder[std::max(kOrder.find(a.m_base), kOrder.find(b.m_base))];
        const int count = a.m_count == 1 ? b.m_count : b.m_count == 1 ? a.m_count : std::min(a.m_count, b.m_count);
        a = Convert(a, base, count);
        b = Convert(b, base, count);
    }

    Value Expression() {
        const Value condition = Binary(0);
        if (!Accept("?")) {
            return condition;
        }
        Value a = Expression();
        Expect(":");
        Value b = Expression();
        Unify(a, b);
        return {"(" + Convert(condition, 'b', 1).m_text + " ? " + a.m_text + " : " + b.m_text + ")", a.m_base, a.m_count};
    }

    Value Binary(size_t level) {
        static const std::vector<std::vector<std::string>> kLevels = {
            {"||"}, {"&&"}, {"|"}, {"&"}, {"==", "!="}, {"<", ">", "<=", ">="}, {"<<", ">>"}, {"+", "-"}, {"*", "/"}};
        if (level == kLevels.size()) {
            return Unary();
        }
        Value left = Binary(level + 1);
        while (std::find(kLevels[level].begin(), kLevels[level].end(), Next()) != kLevels[level].end()) {
            const std::string sign = Take();
            Value right = Binary(level + 1);
            if (level < 2) {
                left = {"(" + Convert(left, 'b', 1).m_text + " " + sign + " " + Convert(right, 'b', 1).m_text + ")", 'b', 1};
                continue;
            }
            Unify(left, right);
            const bool isComparison = level == 4 || level == 5;
            if (isComparison && left.m_count > 1) {
                static const std::map<std::string, std::string> kFunctions = {
                    {"==", "equal"}, {"!=", "notEqual"}, {"<", "lessThan"}, {">", "greaterThan"}, {"<=", "lessThanEqual"},
                    {">=", "greaterThanEqual"}};
                left = {kFunctions.at(sign) + "(" + left.m_text + ", " + right.m_text + ")", 'b', left.m_count};
            } else {
                left = {"(" + left.m_text + " " + sign + " " + right.m_text + ")", isComparison ? 'b' : left.m_base, left.m_count};
            }
        }
        return left;
    }

    Value Unary() {
        if (Accept("-")) {
            const Value value = Unary();
            return {"(-" + value.m_text + ")", value.m_base, value.m_count};
        }
        if (Accept("!")) {
            return {"(!" + Convert(Unary(), 'b', 1).m_text + ")", 'b', 1};
        }
        char base;
        int count;
        if (Next() == "(" && ReadType(Next(1), base, count) && Next(2) == ")") {
            m_at += 3;
            return Convert(Unary(), base, count);
        }
        return Postfix();
    }

    Value Postfix() {
        Value value = Primary();
        while (Accept(".")) {
            const std::string parts = Take();
            const int count = static_cast<int>(parts.size());
            if (parts.find_first_not_of("xyzw") != std::string::npos || count > 4) {
                Fail(parts);
            }
            value = value.m_count == 1 ? Convert(value, value.m_base, count)
                                       : Value{value.m_text + "." + parts, value.m_base, count};
        }
        return value;
    }

    Value Primary() {
        if (Accept("(")) {
            const Value value = Expression();
            Expect(")");
            return {"(" + value.m_text + ")", value.m_base, value.m_count};
        }
        const Token::Sort sort = m_tokens[m_at].m_sort;
        std::string name = Take();
        if (sort == Token::kNumber) {
            if (name.compare(0, 2, "0x") == 0 || name.back() == 'u') {
                return {name.back() == 'u' ? name : name + 'u', 'u', 1};
            }
            return {name, name.find_first_of(".e") != std::string::npos ? 'f' : 'i', 1};
        }
        if (sort != Token::kName) {
            Fail(name);
        }
        if (name == "input" || name == "output") {
            Expect(".");
            name = Take();
            if (name == "iPos") {
                return {"gl_FragCoord", 'f', 4};
            }
            if (name == "oDepth") {
                return {"gl_FragDepth", 'f', 1};
            }
            return {name, 'f', name == "clipDistance" ? 1 : 4};
        }
        if (const auto found = m_constants.find(name); found != m_constants.end()) {
            return found->second.m_count == 0 ? Value{"g_Constants[" + std::to_string(found->second.m_first) + "]", 'f', 4}
                                              : ReadConstant(found->second);
        }
        if (const auto found = m_booleans.find(name); found != m_booleans.end()) {
            return {"(1u << " + std::to_string(found->second) + ")", 'u', 1};
        }
        if (Next() == "(") {
            return Call(name);
        }
        if (const auto found = m_variables.find(name); found != m_variables.end()) {
            return {name, found->second.first, found->second.second};
        }
        static const std::map<std::string, Value> kNames = {
            {"iFace", {"gl_FrontFacing", 'b', 1}}, {"FLT_MAX", {"FLT_MAX", 'f', 1}},
            {"true", {"true", 'b', 1}}, {"false", {"false", 'b', 1}},
            {"g_Booleans", {"g_Booleans", 'u', 1}}, {"g_ClipPlaneEnabled", {"g_ClipPlaneEnabled", 'u', 1}},
            {"g_AlphaThreshold", {"g_AlphaThreshold", 'f', 1}}, {"g_ClipPlane", {"g_ClipPlane", 'f', 4}},
            {"g_PositionScale", {"g_PositionScale", 'f', 2}}, {"g_HalfPixelOffset", {"g_HalfPixelOffset", 'f', 2}},
            {"g_SwappedTexcoords", {"g_SwappedTexcoords", 'u', 1}}, {"g_SwappedNormals", {"g_SwappedNormals", 'u', 1}},
            {"g_SwappedBinormals", {"g_SwappedBinormals", 'u', 1}}, {"g_SwappedTangents", {"g_SwappedTangents", 'u', 1}},
            {"g_SwappedBlendWeights", {"g_SwappedBlendWeights", 'u', 1}}};
        const auto found = kNames.find(name);
        if (found == kNames.end()) {
            Fail(name);
        }
        return found->second;
    }

    Value ReadConstant(const ConstantName& constant) {
        Expect("(");
        const Value index = Convert(Expression(), 'i', 1);
        Expect(")");
        const std::string first = std::to_string(constant.m_first);
        if (index.m_text.find_first_not_of("0123456789") == std::string::npos) {
            return {"g_Constants[" + first + " + " + index.m_text + "]", 'f', 4};
        }
        return {"constantAt(" + first + ", " + index.m_text + ", " + std::to_string(constant.m_count) + ")", 'f', 4};
    }

    /** The places of the texture's parts from (0, 0) on are in m_slots, by kind: 16 for each. */
    Value Fetch(const std::string& name) {
        const std::string kind = name.substr(6);                  // behind "tfetch"
        const int size = kind == "2D" ? 2 : 3;
        if (kind != "2D" && kind != "3D" && kind != "Cube") {
            Fail(name);
        }
        const auto slot = m_slots.find(Take());
        if (slot == m_slots.end()) {
            Fail("an unknown texture");
        }
        const int number = slot->second % 16;
        const std::string sampler = "s" + kind + "_" + std::to_string(number);
        m_samplers.insert({number, kind});
        Expect(",");
        Take();                                                   // the sampler has the same number
        Expect(",");
        std::string place = Convert(Expression(), 'f', size).m_text;
        if (kind == "Cube") {
            place = "cubeDir(" + place + ")";
        } else {
            Expect(",");
            const Value offset = Convert(Expression(), 'f', size);
            if (offset.m_text.find_first_of("123456789", offset.m_text.find('(')) != std::string::npos) {
                place += " + " + offset.m_text + " / vec" + std::to_string(size) + "(textureSize(" + sampler + ", 0))";
            }
        }
        Expect(")");
        return {"SAMPLE(" + sampler + ", " + place + ")", 'f', 4};
    }

    Value Call(const std::string& name) {
        Expect("(");
        if (name.compare(0, 6, "tfetch") == 0) {
            return Fetch(name);
        }
        if (name == "fetchIndexed") {       // the first argument is the address of the block that has the places
            Take();
            Expect(".");
            Take();
            Expect(",");
        }
        std::vector<Value> arguments;
        while (!Accept(")")) {
            arguments.push_back(Expression());
            if (Next() != ")") {
                Expect(",");
            }
        }
        const auto need = [&](size_t count) {
            if (arguments.size() != count) {
                Fail(name + " with " + std::to_string(arguments.size()) + " arguments");
            }
        };
        const auto call = [&](const std::string& function, char base, int count) {
            std::string text = function + "(";
            for (const Value& argument : arguments) {
                text += (text.back() == '(' ? "" : ", ") + argument.m_text;
            }
            return Value{text + ")", base, count};
        };
        if (name == "g_SpecConstants") {
            Fail(name);                     // the test of alpha is written in Statement
        }
        if (name == "XENOS_RAW_CONST") {
            need(1);
            return {"g_Constants[" + arguments[0].m_text + "]", 'f', 4};
        }
        char base;
        int count;
        if (ReadType(name, base, count)) {
            for (Value& argument : arguments) {
                argument = Convert(argument, base, argument.m_count);
            }
            return call(TypeName(base, count), base, count);
        }
        if (name == "asfloat") {
            need(1);
            return call("uintBitsToFloat", 'f', arguments[0].m_count);
        }
        if (name == "fetchIndexed") {
            need(2);
            const std::string number = std::to_string(std::stoi(arguments[0].m_text));
            return {name + number + "(" + Convert(arguments[1], 'f', 1).m_text + ")", 'f', 4};
        }
        if (name == "swapFloats") {
            need(3);
            return call(name, 'f', 4);
        }
        if (name == "cube" || name == "max4") {
            need(1);
            arguments[0] = Convert(arguments[0], 'f', 4);
            return call(name, 'f', 4);
        }
        if (name == "any") {
            need(1);
            return arguments[0].m_count == 1 ? Convert(arguments[0], 'b', 1) : call("any", 'b', 1);
        }
        if (name == "isnan") {
            need(1);
            return call(name, 'b', arguments[0].m_count);
        }
        if (name == "selectWrapper") {
            need(3);
            Unify(arguments[1], arguments[2]);
            const int size = std::max(arguments[0].m_count, arguments[1].m_count);
            arguments[0] = Convert(arguments[0], 'b', size);
            arguments[1] = Convert(arguments[1], 'f', size);
            arguments[2] = Convert(arguments[2], 'f', size);
            return call(name, 'f', size);
        }
        static const std::map<std::string, std::pair<const char*, size_t>> kFunctions = {
            {"abs", {"abs", 1}}, {"max", {"max", 2}}, {"min", {"min", 2}}, {"clamp", {"clamp", 3}}, {"frac", {"fract", 1}},
            {"trunc", {"trunc", 1}}, {"floor", {"floor", 1}}, {"exp2", {"exp2", 1}}, {"log2", {"log2", 1}},
            {"sqrt", {"sqrt", 1}}, {"rsqrt", {"inversesqrt", 1}}, {"rcp", {"1.0 / ", 1}}, {"sin", {"sin", 1}},
            {"cos", {"cos", 1}}, {"saturate", {"clamp", 1}}, {"dot", {"dot", 2}}, {"xenosMul", {"xenosMul", 2}},
            {"xenosDot", {"xenosDot", 2}}};
        const auto found = kFunctions.find(name);
        if (found == kFunctions.end()) {
            Fail(name);
        }
        need(found->second.second);
        int size = 1;
        for (const Value& argument : arguments) {
            size = std::max(size, argument.m_count);
        }
        for (Value& argument : arguments) {
            argument = Convert(argument, 'f', size);
        }
        if (name == "saturate") {
            arguments.push_back({"0.0", 'f', 1});
            arguments.push_back({"1.0", 'f', 1});
        }
        const Value result = call(found->second.first, 'f', name == "dot" || name == "xenosDot" ? 1 : size);
        return name == "rcp" ? Value{"(" + result.m_text + ")", 'f', size} : result;
    }

    // ── Statements ───────────────────────────────────────────────────────────────────────────────

    /** Instead of the 8 comparisons that XenosRecomp writes for each kind of test. */
    void AlphaTest() {
        for (int depth = 0; depth != 0 || Next() != "{"; ++m_at) {
            depth += Next() == "(" ? 1 : Next() == ")" ? -1 : 0;
        }
        for (int depth = 0;;) {
            const std::string token = Take();
            depth += token == "{" ? 1 : token == "}" ? -1 : 0;
            if (depth == 0) {
                break;
            }
        }
        m_out += "if (g_AlphaTest != 0u) {\n"
                 "    bvec3 is = bvec3(oC0.w < g_AlphaThreshold, oC0.w == g_AlphaThreshold, oC0.w > g_AlphaThreshold);\n"
                 "    if (!(((g_AlphaTest & 1u) != 0u && is.x) || ((g_AlphaTest & 2u) != 0u && is.y) || "
                 "((g_AlphaTest & 4u) != 0u && is.z))) discard;\n}\n";
    }

    void Assignment(const char* pEnd) {
        const Value to = Postfix();
        if (Accept("++")) {
            m_out += to.m_text + "++";
        } else {
            Expect("=");
            m_out += to.m_text + " = " + Convert(Expression(), to.m_base, to.m_count).m_text;
        }
        Expect(pEnd);
    }

    void Declaration(char base, int count, const char* pEnd = ";") {
        const std::string name = Take();
        Expect("=");
        m_out += TypeName(base, count) + " " + name + " = " + Convert(Expression(), base, count).m_text + ";\n";
        m_variables[name] = {base, count};
        Expect(pEnd);
    }

    void Statement() {
        char base;
        int count;
        if (Accept("{")) {
            m_out += "{\n" + std::exchange(m_start, "");
            while (!Accept("}")) {
                Statement();
            }
            m_out += "}\n";
        } else if (Accept("++")) {
            m_out += "++" + Take() + ";\n";
            Expect(";");
        } else if (Accept("BRANCH")) {
            if (Next(2) == "g_SpecConstants") {
                AlphaTest();
            } else {
                Statement();
            }
        } else if (Accept("if") || (Next() == "while" && Accept("while"))) {
            const std::string word = m_tokens[m_at - 1].m_text;
            Expect("(");
            m_out += word + " (" + Convert(Expression(), 'b', 1).m_text + ")\n";
            Expect(")");
            Statement();
        } else if (Accept("else")) {
            m_out += "else\n";
            Statement();
        } else if (Accept("switch")) {
            Expect("(");
            m_out += "switch (" + Expression().m_text + ")\n";
            Expect(")");
            Statement();
        } else if (Accept("case")) {
            m_out += "case " + Take() + "u:\n";
            Expect(":");
        } else if (Accept("for")) {
            Expect("(");
            m_out += "for (";
            Assignment(";");
            m_out += "; " + Expression().m_text + "; ";
            Expect(";");
            Assignment(")");
            m_out += ")\n";
            Statement();
        } else if (Accept("clip")) {
            const Value value = Expression();
            m_out += "if (" + value.m_text + " < " + (value.m_base == 'f' ? "0.0" : "0") + ") discard;\n";
            Expect(";");
        } else if (Accept("return")) {
            Take();
            Expect(";");
            m_out += m_isPixelShader ? "return;\n" : "{ gl_Position = oPos; gl_ClipDistance[0] = clipDistance; return; }\n";
        } else if (Next() == "break" || Next() == "continue") {
            m_out += Take() + ";\n";
            Expect(";");
        } else if (Next() == "PixelShaderOutput" || Next() == "Interpolators") {
            while (Take() != ";") {}                              // m_start does it
        } else if (Accept("const") || (ReadType(Next(), base, count) && Next(1) != "(")) {
            ReadType(Take(), base, count);
            Declaration(base, count);
        } else {
            Assignment(";");
            m_out += ";\n";
        }
    }

    bool                                         m_isPixelShader;
    std::map<std::string, int>                   m_slots, m_booleans;
    std::map<std::string, ConstantName>          m_constants;
    std::map<std::string, std::pair<char, int>>  m_variables;
    std::set<std::pair<int, std::string>>        m_samplers;      // slot and kind
    std::vector<uint8_t>                         m_inputs;
    std::vector<Token>                           m_tokens;
    size_t                                       m_at = 0;
    std::string                                  m_declarations, m_start, m_out;
};

}  // namespace

GlslShader TranslateShader(const void* pContainer, size_t /*size*/) {
    const uint8_t* const pData = static_cast<const uint8_t*>(pContainer);
    ShaderRecompiler recompiler;
    recompiler.recompile(pData, std::string_view());
    return Translator((pData[3] & 1) == 0).Run(recompiler.out);
}

}  // namespace opengl
