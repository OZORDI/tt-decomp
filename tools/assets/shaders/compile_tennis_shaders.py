#!/usr/bin/env python3
"""Translate extracted Table Tennis Xenos containers to Metal and Vulkan artifacts."""
import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import json
from pathlib import Path
import subprocess
import tempfile


def run(command):
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(f"{command[0]}: {result.stderr or result.stdout}")


def compile_shader(item, args):
    stage, source = item
    digest = source.stem
    root = args.output
    result = {"stage": stage, "sha256": digest}
    try:
        with tempfile.TemporaryDirectory(prefix="tt-shader-") as temporary:
            temp = Path(temporary)
            hybrid = temp / "shader.hlsl"
            run([str(args.recompiler), str(source), str(hybrid), str(args.common)])
            metal_dir = root / "metal" / stage
            spirv_dir = root / "spirv" / stage
            vulkan_dir = root / "vulkan_glsl" / stage
            for directory in (metal_dir, spirv_dir, vulkan_dir):
                directory.mkdir(parents=True, exist_ok=True)
            metal = metal_dir / (digest + ".metal")
            preprocessed = subprocess.run(
                ["xcrun", "metal", "-E", "-P", "-D__air__", str(hybrid)], capture_output=True
            )
            if preprocessed.returncode:
                raise RuntimeError(preprocessed.stderr.decode(errors="replace"))
            metal.write_bytes(preprocessed.stdout)
            air = temp / "shader.air"
            library = metal_dir / (digest + ".metallib")
            run(["xcrun", "metal", "-c", str(metal), "-o", str(air), "-Wno-unused-variable", "-fmetal-math-mode=relaxed",
                 "-fpreserve-invariance"])
            run(["xcrun", "metallib", str(air), "-o", str(library)])
            result["metal"] = str(library.relative_to(root))
            spirv = spirv_dir / (digest + ".spv")
            command = ["dxc", str(hybrid), "-spirv", "-T", "vs_6_0" if stage == "vertex" else "ps_6_0",
                       "-E", "shaderMain", "-HV", "2021", "-all-resources-bound", "-fvk-use-dx-layout",
                       "-D__spirv__", "-Fo", str(spirv)]
            if stage == "vertex":
                command.append("-fvk-invert-y")
            else:
                command.append("-DXENOS_RECOMP_PIXEL_SHADER")
            run(command)
            if not spirv.read_bytes().startswith(bytes.fromhex("03022307")):
                raise RuntimeError("Invalid SPIR-V magic")
            result["spirv"] = str(spirv.relative_to(root))
            glsl = vulkan_dir / (digest + (".vert" if stage == "vertex" else ".frag"))
            run(["spirv-cross", str(spirv), "--vulkan-semantics", "--version", "450", "--output", str(glsl)])
            result["vulkan_glsl"] = str(glsl.relative_to(root))
    except (OSError, RuntimeError) as error:
        result["error"] = str(error)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--recompiler", type=Path, required=True)
    parser.add_argument("--common", type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=4)
    args = parser.parse_args()
    items = [(stage, path) for stage in ("vertex", "pixel") for path in sorted((args.input / stage).glob("*.bin"))]
    if not items:
        parser.error("No shader containers found")
    args.output.mkdir(parents=True, exist_ok=True)
    results = []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futures = [pool.submit(compile_shader, item, args) for item in items]
        for future in as_completed(futures):
            result = future.result()
            results.append(result)
            if "error" in result:
                print(result["sha256"], result["error"], flush=True)
    (args.output / "manifest.json").write_text(json.dumps(sorted(results, key=lambda item: item["sha256"]), indent=2) + "\n")
    failures = sum("error" in item for item in results)
    print(f"{len(results)} shaders, {failures} failures", flush=True)
    if failures:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
