#!/usr/bin/env python3
"""test_rounded_product.py: looks at the instructions made for rage::RoundedProduct.

A sum with such a product must stay two operations, for macOS, for iOS and for PowerPC (the tester of the decompilation).
The same sum without it must be joined; otherwise the test would prove nothing. PowerPC needs Homebrew's LLVM and is left
out, with a message, where that is missing.
"""

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LLVM = Path("/opt/homebrew/opt/llvm/bin/clang++")
SOURCE = """
#include "rage/math/rounded_product.hpp"
extern "C" {
float RoundedPlus(float a, float b, float c) { return rage::RoundedProduct(a, b) + c; }
float RoundedMinus(float a, float b, float c) { return rage::RoundedProduct(a, b) - c; }
float RoundedFrom(float a, float b, float c) { return c - rage::RoundedProduct(a, b); }
float PlainPlus(float a, float b, float c) { return a * b + c; }
}
"""
JOINED = re.compile(r"^\s+(fn?m(?:add|sub|la|ls)s?)\b", re.M)
SINGLE = re.compile(r"^\s+(fmuls?|fadds?|fsubs?)\b", re.M)


def sdk(name):
    return subprocess.run(["xcrun", "--sdk", name, "--show-sdk-path"], check=True, capture_output=True, text=True).stdout.strip()


def functions(command):
    command = [*command, "-std=gnu++17", "-O3", "-ffp-contract=fast", "-I", ROOT / "include", "-I", ROOT / "src",
               "-x", "c++", "-S", "-o", "-", "-"]
    text = subprocess.run(command, input=SOURCE, check=True, capture_output=True, text=True).stdout
    parts = re.split(r"^_?(Rounded\w+|PlainPlus):.*$", text, flags=re.M)
    return dict(zip(parts[1::2], parts[2::2]))


def check(name, command):
    code = functions(command)
    errors = [] if len(code) == 4 else [f"found only {sorted(code)}"]
    for function, text in code.items():
        joined, single = JOINED.findall(text), SINGLE.findall(text)
        if function == "PlainPlus":
            if not joined:
                errors.append("PlainPlus is not joined, so this test shows nothing")
        elif joined or len(single) != 2:
            errors.append(f"{function}: {joined + single}")
    print(f"{name}: " + ("; ".join(errors) if errors else "rounded separately"))
    return not errors


def main():
    good = check("macOS", ["xcrun", "clang++", "-target", "arm64-apple-macos13", "-isysroot", sdk("macosx")])
    good &= check("iOS", ["xcrun", "clang++", "-target", "arm64-apple-ios16", "-isysroot", sdk("iphoneos")])
    if LLVM.exists():
        good &= check("PowerPC", [LLVM, "--target=powerpc-none-eabi", "-mcpu=750"])
    else:
        print("PowerPC: not tested, Homebrew's LLVM is not installed")
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
