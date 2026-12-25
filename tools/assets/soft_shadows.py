"""soft_shadows.py: gives the game's shaders with shadow maps of the players a second way to read them.

Part of shader_library.py. The shaders compare 8 taps of a map with the depth of the surface, for two lamps. The setting for soft
shadows replaces the taps by one result of liberty_shadows.metal while the program runs; without it they stay as they are.
"""

import re
from pathlib import Path

SNIPPET = Path(__file__).with_name("liberty_shadows.metal")
CONSTANTS = 528    # of m_softShadows in SharedConstants, src/platform/apple/metal_renderer.mm
# The shadows on the table and the floor: the colour of what casts them, the blur, and the same without a blur.
CASTER, BLUR, NO_BLUR = "ps_c6692ec78084d7ef", "ps_4b9e97e821f78af6", "ps_db0c0c92ff0b87d8"
MAPS = ("ShadowDepthTextureSampler", "ShadowDepth2TextureSampler")
TAPS = 8

REGISTER = re.compile(r"\b(r\d+)\.([xyzw]+)")
ASSIGNMENT = re.compile(r"^\s*(?:(r\d+)\.([xyzw]+)|(ps)) = (.*)$")
COMPARISON = re.compile(r"\(float([234])\)\(\((r\d+\.[xyzw]+) >= (r\d+\.[xyzw]+)\)\)")


def fetch(sampler):
    """A tap of a map: the coordinates, and what follows the call."""
    return re.compile(rf"tfetch2D\(\n#ifdef __air__\n\s*g_Texture2DDescriptorHeap,\n\s*g_SamplerDescriptorHeap,\n#endif\n"
                      rf"\s*{sampler}_Texture2DDescriptorIndex, {sampler}_SamplerDescriptorIndex, "
                      rf"(r\d+\.[xyzw]{{2}}), float2\(0, 0\)\)\.x;")


def inputs_of(body, end, wanted):
    """The interpolated values from which the registers get their contents, up to a place in the text."""
    sources = {}
    for register, number in re.findall(r"float4 (r\d+) = input\.iTexCoord(\d+);", body[:end]):
        for part in "xyzw":
            sources[register, part] = {int(number)}
    for line in body[:end].split("\n"):
        assignment = ASSIGNMENT.match(line)
        if assignment is None:
            continue
        register, parts, scalar, value = assignment.groups()
        parts = parts or "x"
        mixes = re.search(r"Dot\(|tfetch", value) is not None    # then each part comes from all parts of the operands
        found = [set() for _ in parts]
        for i in range(len(parts)):
            for other, used in REGISTER.findall(value):
                for part in used if mixes or len(used) not in (1, len(parts)) else used[i if len(used) > 1 else 0]:
                    found[i] |= sources.get((other, part), set())
            if re.search(r"\bps\b", value):
                found[i] |= sources.get(("ps", "x"), set())
        for part, origin in zip(parts, found):
            sources[register or scalar, part] = origin
    register, parts = wanted.split(".")
    return set().union(*(sources.get((register, part), set()) for part in parts))


def add_start(text, statements):
    """Puts the constants and these statements at the start of the shader."""
    start = text.index("{", text.index("[[stage_in]]")) + 1
    constants = (f"\n\tconst device SoftShadowConstants& softShadows = "
                 f"*(reinterpret_cast<const device SoftShadowConstants*>(g_PushConstants.SharedConstants + {CONSTANTS}));\n")
    return text[:start] + constants + statements.rstrip("\n") + text[start:]


def patch_plane(name, text):
    if name == CASTER:
        color = re.compile(r"^(\toutput\.oC0\.xyz = )(.*Shadowmap_ShadowColor\.wwww.*);$", re.M)
        text, count = color.subn(r"\1GetCasterColor(\2, input.iPos, softShadows.m_targetSize, softShadows);", text)
        wanted = 1
        statements = ""
    else:
        tap = re.compile(fetch("ShadowTextureSampler").pattern.replace(r"\)\.x;", r"\)\.xyz;"))
        value = "planeShadows" if name == BLUR else "min({}, 1.0f)"
        text, count = tap.subn(lambda found: f"(softShadows.m_planeMode == kPlaneBlur ? {value.format(found[0][:-1])} : {found[0][:-1]});",
                               text)
        wanted = TAPS if name == BLUR else 1
        statements = ("\tfloat3 planeShadows = 0.0f;\n\tif (softShadows.m_planeMode == kPlaneBlur)\n\t{\n"
                      "\t\tplaneShadows = GetPlaneShadows(g_Texture2DDescriptorHeap[ShadowTextureSampler_Texture2DDescriptorIndex].tex, "
                      "input.iPos.xy, softShadows);\n\t}\n") if name == BLUR else ""
    if count != wanted:
        raise RuntimeError(f"{name}: {count} places to change instead of {wanted}")
    return add_start(text, statements)


def patch(name, text):
    """The text with both ways, or as it is if the shader has nothing to do with these shadows."""
    if name in (CASTER, BLUR, NO_BLUR):
        return patch_plane(name, text)
    taps = [list(fetch(sampler).finditer(text)) for sampler in MAPS]
    if not any(taps):
        return text
    if any(len(found) != TAPS for found in taps):
        raise RuntimeError(f"{name}: {[len(found) for found in taps]} taps of the shadow maps instead of {TAPS} each")
    start = text.index("{", text.index("[[stage_in]]"))
    coordinates = []
    for found in taps:
        inputs = set().union(*(inputs_of(text[start:], tap.start() - start, tap.group(1)) for tap in found))
        if len(inputs) != 1:
            raise RuntimeError(f"{name}: the place in the shadow map comes from the inputs {sorted(inputs)}")
        coordinates.append(inputs.pop())

    first = min(taps[0][0].start(), taps[1][0].start())
    head, tail = text[:first], text[first:]
    compared = sum(int(found.group(1)) for found in COMPARISON.finditer(tail))
    if compared != 2 * TAPS:
        raise RuntimeError(f"{name}: {compared} comparisons with taps instead of {2 * TAPS}")
    tail = COMPARISON.sub(lambda found: f"CompareShadowTaps<float{found[1]}>({found[2]}, {found[3]})", tail)

    text = head + tail
    for light, sampler in enumerate(MAPS):
        text = fetch(sampler).sub(lambda found: f"GetShadowTap({found[0][:-1]}, softShadow{light});", text)
        # The result is made where the first tap is, since most of the picture has no light from the lamp.
        at = re.search(rf"^\s*r\d+\.[xyzw] = GetShadowTap\((?:(?!GetShadowTap).)*?softShadow{light}\);", text, re.M | re.S)
        made = (f"\t\tif (softShadows.m_lampRadius > 0.0f)\n\t\t{{\n"
                f"\t\t\tsoftShadow{light} = GetSoftShadow(g_Texture2DDescriptorHeap[{sampler}_Texture2DDescriptorIndex].tex, "
                f"softShadowPlace{light},\n\t\t\t\tShadowmap_Misc.z, softShadows.m_lamps[{light}], softShadows, input.iPos.xy);\n"
                f"\t\t}}\n")
        text = text[:at.start()] + made + text[at.start():]
    values = "".join(f"\tfloat softShadow{light} = -1.0f;\n\tconst SoftShadowPlace softShadowPlace{light} = "
                     f"GetSoftShadowPlace(input.iTexCoord{number});\n" for light, number in enumerate(coordinates))
    return add_start(text, values)


def snippet():
    return SNIPPET.read_text()
