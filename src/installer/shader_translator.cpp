/**
 * shader_translator.cpp — turns the shaders of the console into the language of Metal
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. FindShaders and TranslateShader are shader_library.py, the rest is soft_shadows.py: it gives
 * the shaders with shadow maps of the players a second way to read them. What the texts mean is explained there.
 */
#include "installer/shader_translator.hpp"

#include <algorithm>
#include <cstring>
#include <map>
#include <set>

#include "installer/sha256.hpp"
#include "shader_recompiler.h"

namespace installer {

namespace {

// The text files of the tools, as the build found them.
const unsigned char kCommonText[] = {
#include "shader_common.inc"
};
const unsigned char kShadowText[] = {
#include "liberty_shadows.inc"
};

constexpr uint32_t kPixel = 0x102A0E00, kVertex = 0x102A0E01;
constexpr int kConstants = 528;         // of m_softShadows in SharedConstants, src/platform/apple/metal_renderer.mm
// The shadows on the table and the floor: the colour of what casts them, the blur, and the same without a blur.
constexpr char kCaster[] = "ps_c6692ec78084d7ef", kBlur[] = "ps_4b9e97e821f78af6", kNoBlur[] = "ps_db0c0c92ff0b87d8";
constexpr const char* kMaps[2] = {"ShadowDepthTextureSampler", "ShadowDepth2TextureSampler"};
constexpr size_t kTaps = 8;

bool IsWord(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
bool IsDigit(char c) {
    return c >= '0' && c <= '9';
}
bool IsSpace(char c) {
    return c == ' ' || (c >= '\t' && c <= '\r');
}
bool IsPart(char c) {
    return c >= 'w' && c <= 'z';
}

/** Reads a text from left to right. */
struct Reader {
    const std::string& m_text;
    size_t             m_at;

    char Next() const { return m_at < m_text.size() ? m_text[m_at] : '\0'; }
    bool Literal(const std::string& wanted) {
        if (m_text.compare(m_at, wanted.size(), wanted) != 0) {
            return false;
        }
        m_at += wanted.size();
        return true;
    }
    void Space() {
        while (IsSpace(Next())) {
            ++m_at;
        }
    }
    /** "r12.xy": the register and its parts. */
    bool Register(std::string& name, std::string& parts) {
        const size_t first = m_at;
        if (Next() != 'r') {
            return false;
        }
        for (++m_at; IsDigit(Next()); ++m_at) {
        }
        name = m_text.substr(first, m_at - first);
        if (name.size() < 2 || Next() != '.') {
            return false;
        }
        const size_t second = ++m_at;
        while (IsPart(Next())) {
            ++m_at;
        }
        parts = m_text.substr(second, m_at - second);
        return !parts.empty();
    }
};

struct Tap {
    size_t      m_start, m_end;
    std::string m_register, m_parts;        // the coordinates
};

/** The places where a map is read. `ending` is what follows the call. */
std::vector<Tap> FindTaps(const std::string& text, const std::string& sampler, const char* ending) {
    std::vector<Tap> taps;
    static const std::string kCall = "tfetch2D(\n#ifdef __air__\n";
    for (size_t at = text.find(kCall); at != std::string::npos; at = text.find(kCall, at + 1)) {
        Reader r = {text, at + kCall.size()};
        Tap tap = {at, 0, "", ""};
        r.Space();
        if (!r.Literal("g_Texture2DDescriptorHeap,\n")) {
            continue;
        }
        r.Space();
        if (!r.Literal("g_SamplerDescriptorHeap,\n#endif\n")) {
            continue;
        }
        r.Space();
        if (r.Literal(sampler + "_Texture2DDescriptorIndex, " + sampler + "_SamplerDescriptorIndex, ")
            && r.Register(tap.m_register, tap.m_parts) && tap.m_parts.size() == 2 && r.Literal(std::string(", float2(0, 0))") + ending)) {
            tap.m_end = r.m_at;
            taps.push_back(tap);
        }
    }
    return taps;
}

/** Puts other texts in the places of the taps. `make` gets the call without the semicolon. */
template <typename Make>
std::string ReplaceTaps(const std::string& text, const std::vector<Tap>& taps, const Make& make) {
    std::string out;
    size_t at = 0;
    for (const Tap& tap : taps) {
        out += text.substr(at, tap.m_start - at) + make(text.substr(tap.m_start, tap.m_end - tap.m_start - 1));
        at = tap.m_end;
    }
    return out + text.substr(at);
}

using Inputs = std::set<int>;
using Sources = std::map<std::pair<std::string, char>, Inputs>;

/** What one statement does to the registers. */
void FollowLine(const std::string& line, Sources& sources) {
    Reader r = {line, 0};
    std::string name, parts;
    r.Space();
    const size_t first = r.m_at;
    if (r.Literal("ps")) {
        name = "ps";
        parts = "x";
    } else {
        r.m_at = first;
        if (!r.Register(name, parts)) {
            return;
        }
    }
    if (!r.Literal(" = ")) {
        return;
    }
    const std::string value = line.substr(r.m_at);
    const bool isMixed = value.find("Dot(") != std::string::npos || value.find("tfetch") != std::string::npos;
    std::vector<Inputs> found(parts.size());
    const auto add = [&](size_t i, const std::string& other, char part) {
        const auto source = sources.find({other, part});
        if (source != sources.end()) {
            found[i].insert(source->second.begin(), source->second.end());
        }
    };
    for (size_t at = 0; at < value.size(); ++at) {
        if (at != 0 && IsWord(value[at - 1])) {
            continue;
        }
        if (value.compare(at, 2, "ps") == 0 && (at + 2 == value.size() || !IsWord(value[at + 2]))) {
            for (size_t i = 0; i < parts.size(); ++i) {
                add(i, "ps", 'x');
            }
        }
        Reader operand = {value, at};
        std::string other, used;
        if (!operand.Register(other, used)) {
            continue;
        }
        for (size_t i = 0; i < parts.size(); ++i) {
            if (isMixed || (used.size() != 1 && used.size() != parts.size())) {     // each part comes from all of them
                for (const char part : used) {
                    add(i, other, part);
                }
            } else {
                add(i, other, used[used.size() > 1 ? i : 0]);
            }
        }
        at = operand.m_at - 1;
    }
    for (size_t i = 0; i < parts.size(); ++i) {
        sources[{name, parts[i]}] = found[i];
    }
}

/** The interpolated values from which a register gets its contents, up to a place in the text. */
Inputs FindInputs(const std::string& body, const Tap& wanted, size_t end) {
    Sources sources;
    static const std::string kDeclaration = "float4 r", kInput = " = input.iTexCoord";
    for (size_t at = body.find(kDeclaration); at < end; at = body.find(kDeclaration, at + 1)) {
        Reader r = {body, at + kDeclaration.size()};
        const size_t first = r.m_at - 1;
        while (IsDigit(r.Next())) {
            ++r.m_at;
        }
        const std::string name = body.substr(first, r.m_at - first);
        if (name.size() < 2 || !r.Literal(kInput) || !IsDigit(r.Next())) {
            continue;
        }
        const int number = std::atoi(body.c_str() + r.m_at);
        for (const char part : {'x', 'y', 'z', 'w'}) {
            sources[{name, part}] = {number};
        }
    }
    for (size_t at = 0; at < end;) {
        const size_t next = std::min(std::min(body.find('\n', at), body.size()), end);
        FollowLine(body.substr(at, next - at), sources);
        at = next + 1;
    }
    Inputs found;
    for (const char part : wanted.m_parts) {
        const Inputs& source = sources[{wanted.m_register, part}];
        found.insert(source.begin(), source.end());
    }
    return found;
}

size_t Find(const std::string& text, const std::string& wanted, size_t from = 0) {
    const size_t at = text.find(wanted, from);
    return at != std::string::npos ? at : throw Error("the translated shader has no " + wanted);
}

/** Puts the constants and these statements at the start of the shader. */
std::string AddStart(const std::string& text, std::string statements) {
    const size_t start = Find(text, "{", Find(text, "[[stage_in]]")) + 1;
    while (!statements.empty() && statements.back() == '\n') {
        statements.pop_back();
    }
    return text.substr(0, start) + "\n\tconst device SoftShadowConstants& softShadows = "
           "*(reinterpret_cast<const device SoftShadowConstants*>(g_PushConstants.SharedConstants + " + std::to_string(kConstants)
           + "));\n" + statements + text.substr(start);
}

[[noreturn]] void FailCount(const std::string& name) {
    throw Error(name + ": the number of places to change is not the one that is expected");
}

std::string PatchPlane(const std::string& name, const std::string& text) {
    if (name == kCaster) {
        static const std::string kHead = "\toutput.oC0.xyz = ";
        std::string out;
        int count = 0;
        for (size_t at = 0; at < text.size();) {
            const size_t next = std::min(text.find('\n', at), text.size());
            const std::string line = text.substr(at, next - at);
            if (line.compare(0, kHead.size(), kHead) == 0 && line.back() == ';'
                && line.find("Shadowmap_ShadowColor.wwww", kHead.size()) != std::string::npos) {
                out += kHead + "GetCasterColor(" + line.substr(kHead.size(), line.size() - kHead.size() - 1)
                     + ", input.iPos, softShadows.m_targetSize, softShadows);";
                ++count;
            } else {
                out += line;
            }
            out += next < text.size() ? "\n" : "";
            at = next + 1;
        }
        return count == 1 ? AddStart(out, "") : (FailCount(name), "");
    }
    const bool isBlur = name == kBlur;
    const std::vector<Tap> taps = FindTaps(text, "ShadowTextureSampler", ".xyz;");
    if (taps.size() != (isBlur ? kTaps : 1)) {
        FailCount(name);
    }
    const std::string out = ReplaceTaps(text, taps, [isBlur](const std::string& call) {
        return "(softShadows.m_planeMode == kPlaneBlur ? " + (isBlur ? std::string("planeShadows") : "min(" + call + ", 1.0f)") + " : " + call
             + ");";
    });
    return AddStart(out, !isBlur ? "" :
        "\tfloat3 planeShadows = 0.0f;\n\tif (softShadows.m_planeMode == kPlaneBlur)\n\t{\n"
        "\t\tplaneShadows = GetPlaneShadows(g_Texture2DDescriptorHeap[ShadowTextureSampler_Texture2DDescriptorIndex].tex, "
        "input.iPos.xy, softShadows);\n\t}\n");
}

/** "(float2)((r1.xy >= r2.zw))" becomes a call. Returns the number of parts that are compared. */
size_t ReplaceComparisons(std::string& text) {
    std::string out;
    size_t compared = 0, done = 0;
    for (size_t at = text.find("(float"); at != std::string::npos; at = text.find("(float", at + 1)) {
        Reader r = {text, at + 6};
        const char count = r.Next();
        std::string first, second, parts, otherParts;
        if (count < '2' || count > '4') {
            continue;
        }
        ++r.m_at;
        if (!r.Literal(")((") || !r.Register(first, parts) || !r.Literal(" >= ") || !r.Register(second, otherParts) || !r.Literal("))")) {
            continue;
        }
        out += text.substr(done, at - done) + "CompareShadowTaps<float" + count + ">(" + first + "." + parts + ", " + second + "."
             + otherParts + ")";
        compared += static_cast<size_t>(count - '0');
        done = r.m_at;
        at = done - 1;
    }
    text = out + text.substr(done);
    return compared;
}

/** The start of the line with the first tap of a map. */
size_t FindFirstTap(const std::string& text, const std::string& result) {
    static const std::string kCall = "GetShadowTap(";
    for (size_t at = text.find(kCall); at != std::string::npos; at = text.find(kCall, at + 1)) {
        const size_t next = std::min(text.find("GetShadowTap", at + kCall.size()), text.size());
        size_t first = text.rfind('\n', at) + 1;
        Reader r = {text, first};
        std::string name, parts;
        r.Space();
        const size_t end = text.find(result + ");", at);
        if (r.Register(name, parts) && parts.size() == 1 && r.Literal(" = ") && r.m_at == at && end < next) {
            while (first > 0 && IsSpace(text[first - 1])) {         // empty lines before it
                --first;
            }
            return text.find('\n', first) + 1;
        }
    }
    throw Error("the translated shader does not read a shadow map as expected");
}

/** The text with both ways, or as it is if the shader has nothing to do with these shadows. */
std::string PatchShadows(const std::string& name, const std::string& text) {
    if (name == kCaster || name == kBlur || name == kNoBlur) {
        return PatchPlane(name, text);
    }
    const std::vector<Tap> taps[2] = {FindTaps(text, kMaps[0], ".x;"), FindTaps(text, kMaps[1], ".x;")};
    if (taps[0].empty() && taps[1].empty()) {
        return text;
    }
    if (taps[0].size() != kTaps || taps[1].size() != kTaps) {
        FailCount(name);
    }
    const size_t start = Find(text, "{", Find(text, "[[stage_in]]"));
    const std::string body = text.substr(start);
    int coordinates[2];
    for (int light = 0; light < 2; ++light) {
        Inputs inputs;
        for (const Tap& tap : taps[light]) {
            const Inputs found = FindInputs(body, tap, tap.m_start - start);
            inputs.insert(found.begin(), found.end());
        }
        if (inputs.size() != 1) {
            throw Error(name + ": the place in the shadow map comes from several inputs");
        }
        coordinates[light] = *inputs.begin();
    }
    const size_t first = std::min(taps[0][0].m_start, taps[1][0].m_start);
    std::string tail = text.substr(first);
    if (ReplaceComparisons(tail) != 2 * kTaps) {
        FailCount(name);
    }
    std::string out = text.substr(0, first) + tail;
    std::string values;
    for (int light = 0; light < 2; ++light) {
        const std::string number = std::to_string(light), result = "softShadow" + number;
        out = ReplaceTaps(out, FindTaps(out, kMaps[light], ".x;"),
                          [&result](const std::string& call) { return "GetShadowTap(" + call + ", " + result + ");"; });
        // The result is made where the first tap is, since most of the picture has no light from the lamp.
        out.insert(FindFirstTap(out, result),
                   "\t\tif (softShadows.m_lampRadius > 0.0f)\n\t\t{\n\t\t\t" + result + " = GetSoftShadow(g_Texture2DDescriptorHeap["
                       + kMaps[light] + "_Texture2DDescriptorIndex].tex, softShadowPlace" + number
                       + ",\n\t\t\t\tShadowmap_Misc.z, softShadows.m_lamps[" + number + "], softShadows, input.iPos.xy);\n\t\t}\n");
        values += "\tfloat " + result + " = -1.0f;\n\tconst SoftShadowPlace softShadowPlace" + number
                + " = GetSoftShadowPlace(input.iTexCoord" + std::to_string(coordinates[light]) + ");\n";
    }
    return AddStart(out, values);
}

/** The place of the line "[[vertex]]" or "[[fragment]]". */
size_t FindEntry(const std::string& text) {
    for (const char* const pLine : {"\n[[vertex]]\n", "\n[[fragment]]\n"}) {
        const size_t at = text.find(pLine);
        if (at != std::string::npos) {
            return at + 1;
        }
    }
    throw Error("the translated shader has no entry");
}

}  // namespace

std::vector<ConsoleShader> FindShaders(const Buffer& effect) {
    // 9 words, then the description and the instructions, whose sizes are the words 1 and 2
    std::vector<ConsoleShader> shaders;
    for (size_t at = 0; at + 36 <= effect.Size(); ++at) {
        const uint8_t* const p = effect.Data() + at;
        const uint32_t mark = ReadBig32(p);
        if (mark != kPixel && mark != kVertex) {
            continue;
        }
        const uint64_t described = ReadBig32(p + 4), instructions = ReadBig32(p + 8);
        if (described < 36 || instructions == 0 || at + described + instructions > effect.Size()) {
            continue;
        }
        ConsoleShader shader = {"", Buffer(static_cast<size_t>(described + instructions))};
        std::memcpy(shader.m_data.Data(), p, shader.m_data.Size());
        shader.m_name = (mark == kVertex ? "vs_" : "ps_") + ToHex(GetDigest(p, shader.m_data.Size()), 8);
        at += shader.m_data.Size() - 1;
        shaders.push_back(std::move(shader));
    }
    return shaders;
}

std::string TranslateShader(const ConsoleShader& shader) {
    const std::string& name = shader.m_name;
    ShaderRecompiler recompiler;
    recompiler.recompile(shader.m_data.Data(), std::string_view(reinterpret_cast<const char*>(kCommonText), sizeof(kCommonText)));
    // Every shader has its own copy of the common functions, which must not meet in a library.
    const std::string head = "using namespace metal;\n";
    const size_t first = Find(recompiler.out, head);
    if (recompiler.out.find(head, first + 1) != std::string::npos) {
        throw Error(name + ": the translator writes another text than expected");
    }
    std::string text = PatchShadows(name, recompiler.out);
    std::string added = "}  // namespace common_" + name + "\nusing namespace common_" + name + ";\n";
    if (text != recompiler.out) {
        added = "#ifdef __air__\n" + std::string(reinterpret_cast<const char*>(kShadowText), sizeof(kShadowText)) + "#endif\n" + added;
    }
    text.insert(FindEntry(text), added);
    text.insert(Find(text, head) + head.size(), "namespace common_" + name + " {\n");
    static const std::string kMain = "shaderMain";
    for (size_t at = text.find(kMain); at != std::string::npos; at = text.find(kMain, at + 1)) {
        const size_t end = at + kMain.size();
        if ((at == 0 || !IsWord(text[at - 1])) && (end == text.size() || !IsWord(text[end]))) {
            text.replace(at, kMain.size(), name);
        }
    }
    return text;
}

}  // namespace installer
