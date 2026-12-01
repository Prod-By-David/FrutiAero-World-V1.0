#!/usr/bin/env python3
"""Static consistency checks for the repository (run in CI, no dependencies).

* every GLSL material has an HLSL twin (and vice versa) and every shader the renderers load exists
* each GLSL/HLSL file has the stage entry points the renderers expect
* scripts/main.lua returns a table with the documented hooks
* every source file listed in CMakeLists.txt exists
* HLSL constant-buffer layout agrees with the C++ structs in renderer_d3d11.cpp (sizes in float4 registers)
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
errors = []


def fail(msg):
    errors.append(msg)


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


# 1. shaders --------------------------------------------------------------------------------------
glsl = {p.stem for p in (ROOT / "shaders/glsl").glob("*.glsl")} - {"common"}
hlsl = {p.stem for p in (ROOT / "shaders/hlsl").glob("*.hlsl")}
for name in sorted(glsl ^ hlsl):
    fail(f"shader '{name}' exists for only one of GLSL / HLSL")
for renderer, names in (("renderer_gl.cpp", glsl), ("renderer_d3d11.cpp", hlsl)):
    src = read(f"src/render/{renderer}")
    for name in ("sky", "lit", "water", "bubble", "ui", "post"):
        if f'"{name}"' not in src:
            fail(f"{renderer} does not load shader '{name}'")
        if name not in names:
            fail(f"missing shader file for '{name}' ({renderer})")

for name in sorted(glsl):
    text = read(f"shaders/glsl/{name}.glsl")
    for token in ("#ifdef VERTEX", "#ifdef FRAGMENT", "void main()"):
        if token not in text:
            fail(f"shaders/glsl/{name}.glsl: missing '{token}'")
for name in sorted(hlsl):
    text = read(f"shaders/hlsl/{name}.hlsl")
    for token in ("VSMain", "PSMain"):
        if token not in text:
            fail(f"shaders/hlsl/{name}.hlsl: missing {token}")

# 2. constant buffers: count float4 registers in HLSL and floats in the C++ structs ------------------
def hlsl_registers(cbuffer):
    m = re.search(r"cbuffer\s+%s[^{]*\{(.*?)\};" % cbuffer, read("shaders/hlsl/common.hlsli"), re.S)
    if not m:
        return None
    regs = 0
    for line in m.group(1).splitlines():
        line = line.split("//")[0].strip()
        if line.startswith("float4x4"):
            regs += 4
        elif line.startswith("float4"):
            regs += 1
    return regs


def cpp_registers(struct):
    m = re.search(r"struct\s+%s\s*\{(.*?)\};" % struct, read("src/render/renderer_d3d11.cpp"), re.S)
    if not m:
        return None
    floats = 0
    for decl in re.findall(r"float\s+([^;]+);", m.group(1)):
        for part in decl.split(","):
            n = re.search(r"\[(\d+)\]", part)
            floats += int(n.group(1)) if n else 1
    return floats // 4


for cb, st in (("FrameCB", "FrameCB"), ("DrawCB", "DrawCB"), ("PostCB", "PostCB")):
    a, b = hlsl_registers(cb), cpp_registers(st)
    if a is None or b is None or a != b:
        fail(f"{cb}: HLSL has {a} float4 registers but the C++ struct has {b}")

# 3. Lua script -----------------------------------------------------------------------------------
lua = read("scripts/main.lua")
if not re.search(r"^return\s+M\s*$", lua, re.M):
    fail("scripts/main.lua must end with 'return M'")
for hook in ("on_start", "on_fruit", "on_bubble", "on_all_fruits", "on_update"):
    if not re.search(r"function\s+M\.%s\s*\(" % hook, lua):
        fail(f"scripts/main.lua: hook '{hook}' is missing")
if "M.config" not in lua:
    fail("scripts/main.lua: M.config is missing")

# 4. CMake sources --------------------------------------------------------------------------------
cmake = read("CMakeLists.txt")
for src in re.findall(r"\b((?:src|tests)/[\w/]+\.(?:c|cpp))\b", cmake):
    if not (ROOT / src).exists():
        fail(f"CMakeLists.txt references a missing file: {src}")

if errors:
    print("check_project: FAILED")
    for e in errors:
        print("  -", e)
    sys.exit(1)
print(f"check_project: OK ({len(glsl)} GLSL + {len(hlsl)} HLSL shaders, Lua hooks, CMake sources, constant buffers)")
